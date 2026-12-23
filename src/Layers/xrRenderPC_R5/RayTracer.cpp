#include "stdafx.h"
#include "RayTracer.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"
#include "../xrRender/FTreeVisual.h"

#include <DirectXTex.h>
#include <dxgi1_2.h>

// built from the .hlsl files beside this one
#include "copy_depth.h"
#include "sun_rays.h"
#include "sun_filter_1.h"
#include "sun_filter_2.h"

#pragma comment(lib, "d3d12.lib")

#define r5_RT_ray_shadow	"$user$ray_shadow"

// Logs what failed and leaves the calling function with false.
#define CHECK_RAYS(expression)																\
	do {																					\
		const HRESULT	result	= (expression);												\
		if (FAILED(result)) {																\
			Msg			("! rays: 0x%08x at %s(%d): %s", result, __FUNCTION__, __LINE__, #expression);	\
			return		false;																\
		}																					\
	} while (0)

float					ps_r5_sun_size	= 0.27f;	// the real sun

// params in rays.hlsli
struct SSunRays
{
	Fmatrix				unproject;
	Fvector				to_sun;
	float				ray_length;
	Fvector				eye;
	float				sun_size;
	float				pixel_size;
	Fvector				unused;
};

static D3D12_RESOURCE_BARRIER GetTransition(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
{
	D3D12_RESOURCE_BARRIER	barrier = {};
	barrier.Type		= D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource	= resource;
	barrier.Transition.Subresource	= D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore	= before;
	barrier.Transition.StateAfter	= after;
	return				barrier;
}

CRayTracer::CRayTracer()
{
	ZeroMemory			(m_allocators_used, sizeof(m_allocators_used));
	m_fence_value		= 0;
	m_width				= 0;
	m_height			= 0;
	m_frame				= 0;
	m_time				= 0.f;
}

void CRayTracer::Create()
{
	// the shaders ask for the texture even when there are no rays: empty means no shadow
	m_shadow_texture.create	(r5_RT_ray_shadow);

	if (RImplementation.o.dx10_msaa) {
		Msg				("! rays: not with MSAA, the sun keeps its shadow map");
		return;
	}
	if (!CreateDevice())
		Destroy			();
}

void CRayTracer::Destroy()
{
	if (m_queue && m_fence)
		WaitIdle		();
	Unload				();

	if (m_shadow_texture)
		m_shadow_texture->surface_set	(NULL);
	m_shadow_texture.destroy	();
	m_copy_depth.Reset	();
	m_shadow11.Reset	();
	m_depth11.Reset		();
	m_shadow.Reset		();
	m_depth.Reset		();
	m_raw.Reset			();
	m_smooth.Reset		();
	m_context11.Reset	();
	m_fence11.Reset		();
	m_fence.Reset		();
	m_width				= 0;
	m_height			= 0;

	m_times_read.Reset	();
	m_times.Reset		();
	for (u32 i = 0; i < PASSES; ++i)
		m_passes[i].Reset	();
	m_root.Reset		();
	m_descriptors.Reset	();
	m_list.Reset		();
	for (u32 i = 0; i < FRAMES; ++i) {
		m_allocators[i].Reset	();
		m_allocators_used[i]	= 0;
	}
	m_queue.Reset		();
	m_device.Reset		();
}

bool CRayTracer::CreateDevice()
{
	CHECK_RAYS			(D3D12CreateDevice(HW.m_pAdapter, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&m_device)));

	D3D12_FEATURE_DATA_D3D12_OPTIONS5	options = {};
	CHECK_RAYS			(m_device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &options, sizeof(options)));
	if (options.RaytracingTier < D3D12_RAYTRACING_TIER_1_1) {
		Msg				("! rays: this GPU has no DXR 1.1");
		return			false;
	}

	D3D12_COMMAND_QUEUE_DESC	queue = {};
	CHECK_RAYS			(m_device->CreateCommandQueue(&queue, IID_PPV_ARGS(&m_queue)));
	for (u32 i = 0; i < FRAMES; ++i)
		CHECK_RAYS		(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_allocators[i])));
	CHECK_RAYS			(m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_allocators[0].Get(), NULL, IID_PPV_ARGS(&m_list)));
	CHECK_RAYS			(m_list->Close());

	D3D12_DESCRIPTOR_HEAP_DESC	heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS + MAX_TEXTURES, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
	CHECK_RAYS			(m_device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
	CHECK_RAYS			(m_device->CreateRootSignature(0, g_sun_rays, sizeof(g_sun_rays), IID_PPV_ARGS(&m_root)));
	const D3D12_SHADER_BYTECODE	shaders[PASSES] = {
		{ g_sun_rays,		sizeof(g_sun_rays) },
		{ g_sun_filter_1,	sizeof(g_sun_filter_1) },
		{ g_sun_filter_2,	sizeof(g_sun_filter_2) },
	};
	for (u32 i = 0; i < PASSES; ++i) {
		D3D12_COMPUTE_PIPELINE_STATE_DESC	pipeline = {};
		pipeline.pRootSignature	= m_root.Get();
		pipeline.CS		= shaders[i];
		CHECK_RAYS		(m_device->CreateComputePipelineState(&pipeline, IID_PPV_ARGS(&m_passes[i])));
	}

	// two moments of every frame, the start and the end
	D3D12_QUERY_HEAP_DESC	times = { D3D12_QUERY_HEAP_TYPE_TIMESTAMP, FRAMES * 2 };
	CHECK_RAYS			(m_device->CreateQueryHeap(&times, IID_PPV_ARGS(&m_times)));
	if (!CreateBuffer(FRAMES * 2 * sizeof(u64), D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, m_times_read))
		return			false;

	// the fence both devices wait on
	ComPtr<ID3D11Device5>	device11;
	HANDLE				handle	= NULL;
	CHECK_RAYS			(HW.pDevice->QueryInterface(IID_PPV_ARGS(&device11)));
	CHECK_RAYS			(HW.pContext->QueryInterface(IID_PPV_ARGS(&m_context11)));
	m_fence_value		= 0;
	CHECK_RAYS			(m_device->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(&m_fence)));
	CHECK_RAYS			(m_device->CreateSharedHandle(m_fence.Get(), NULL, GENERIC_ALL, NULL, &handle));
	const HRESULT		opened	= device11->OpenSharedFence(handle, IID_PPV_ARGS(&m_fence11));
	CloseHandle			(handle);
	CHECK_RAYS			(opened);
	CHECK_RAYS			(HW.pDevice->CreateComputeShader(g_copy_depth, sizeof(g_copy_depth), NULL, &m_copy_depth));

	Msg					("* rays: DXR tier %d.%d", options.RaytracingTier / 10, options.RaytracingTier % 10);
	return				true;
}

// Of the size of the frame: the two textures that both devices see, and the two the passes hand on to each other.
bool CRayTracer::CreateTargets()
{
	if (m_width == Device.dwWidth && m_height == Device.dwHeight)
		return			true;
	WaitIdle			();

	D3D11_TEXTURE2D_DESC	desc = {};
	desc.Width			= Device.dwWidth;
	desc.Height			= Device.dwHeight;
	desc.MipLevels		= 1;
	desc.ArraySize		= 1;
	desc.SampleDesc.Count	= 1;
	desc.BindFlags		= D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_RENDER_TARGET;
	desc.MiscFlags		= D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED;

	ComPtr<ID3D11Texture2D>	textures[2];
	ComPtr<ID3D12Resource>*	shared[2]	= { &m_depth, &m_shadow };
	const DXGI_FORMAT		formats[2]	= { DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R8_UNORM };
	for (u32 i = 0; i < 2; ++i) {
		desc.Format		= formats[i];
		CHECK_RAYS		(HW.pDevice->CreateTexture2D(&desc, NULL, &textures[i]));
		ComPtr<IDXGIResource1>	resource;
		HANDLE			handle	= NULL;
		CHECK_RAYS		(textures[i].As(&resource));
		CHECK_RAYS		(resource->CreateSharedHandle(NULL, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, NULL, &handle));
		const HRESULT	opened	= m_device->OpenSharedHandle(handle, IID_PPV_ARGS(shared[i]->ReleaseAndGetAddressOf()));
		CloseHandle		(handle);
		CHECK_RAYS		(opened);
	}
	CHECK_RAYS			(HW.pDevice->CreateUnorderedAccessView(textures[0].Get(), NULL, m_depth11.ReleaseAndGetAddressOf()));
	CHECK_RAYS			(HW.pDevice->CreateRenderTargetView(textures[1].Get(), NULL, m_shadow11.ReleaseAndGetAddressOf()));
	m_shadow_texture->surface_set	(textures[1].Get());

	D3D12_HEAP_PROPERTIES	heap = {};
	heap.Type			= D3D12_HEAP_TYPE_DEFAULT;
	D3D12_RESOURCE_DESC	between = {};
	between.Dimension	= D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	between.Width		= Device.dwWidth;
	between.Height		= Device.dwHeight;
	between.DepthOrArraySize	= 1;
	between.MipLevels	= 1;
	between.Format		= DXGI_FORMAT_R16G16_FLOAT;
	between.SampleDesc.Count	= 1;
	between.Flags		= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
	CHECK_RAYS			(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &between, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, NULL, IID_PPV_ARGS(m_raw.ReleaseAndGetAddressOf())));
	CHECK_RAYS			(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &between, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, NULL, IID_PPV_ARGS(m_smooth.ReleaseAndGetAddressOf())));

	// in the order of ROOT in rays.hlsli
	D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
	const u32			step		= m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	ID3D12Resource*		read[3]		= { m_depth.Get(), m_raw.Get(), m_smooth.Get() };
	ID3D12Resource*		written[3]	= { m_raw.Get(), m_smooth.Get(), m_shadow.Get() };
	for (u32 i = 0; i < 3; ++i, descriptor.ptr += step)
		m_device->CreateShaderResourceView	(read[i], NULL, descriptor);
	for (u32 i = 0; i < 3; ++i, descriptor.ptr += step)
		m_device->CreateUnorderedAccessView	(written[i], NULL, NULL, descriptor);

	m_width				= Device.dwWidth;
	m_height			= Device.dwHeight;
	return				true;
}

bool CRayTracer::CreateBuffer(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ComPtr<ID3D12Resource>& buffer)
{
	D3D12_HEAP_PROPERTIES	properties = {};
	properties.Type		= heap;
	D3D12_RESOURCE_DESC	desc = {};
	desc.Dimension		= D3D12_RESOURCE_DIMENSION_BUFFER;
	desc.Width			= size;
	desc.Height			= 1;
	desc.DepthOrArraySize	= 1;
	desc.MipLevels		= 1;
	desc.SampleDesc.Count	= 1;
	desc.Layout			= D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	desc.Flags			= flags;
	CHECK_RAYS			(m_device->CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &desc, state, NULL, IID_PPV_ARGS(buffer.ReleaseAndGetAddressOf())));
	return				true;
}

//////////////////////////////////////////////////////////////////////////
// The scene

struct CRayTracer::SLoading
{
	xr_vector<u32>								uvs;		// three for every triangle of a mesh with holes
	xr_vector<shared_str>						textures;
	xr_vector<ComPtr<ID3D12Resource> >			temporary;	// until the GPU is done with the building
	u32											triangles;
	u32											memory;
};

bool CRayTracer::CreateUpload(const void* data, u64 size, ComPtr<ID3D12Resource>& buffer)
{
	if (!CreateBuffer(size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ, buffer))
		return			false;
	void*				mapped	= NULL;
	CHECK_RAYS			(buffer->Map(0, NULL, &mapped));
	CopyMemory			(mapped, data, (size_t)size);
	buffer->Unmap		(0, NULL);
	return				true;
}

bool CRayTracer::AddBuffer(xr_vector<SBuffer>& buffers, const void* data, u32 size)
{
	buffers.push_back	(SBuffer());
	SBuffer&			buffer	= buffers.back();
	buffer.copy.assign	((const u8*)data, (const u8*)data + size);
	return				CreateUpload(data, size, buffer.resource);
}

void CRayTracer::AddVertices(const void* data, u32 size, BOOL alternative)
{
	if (m_device)		AddBuffer(m_vertices[alternative ? 1 : 0], data, size);
}

void CRayTracer::AddIndices(const void* data, u32 size, BOOL alternative)
{
	if (m_device)		AddBuffer(m_indices[alternative ? 1 : 0], data, size);
}

// Where the texture stands among the textures of the scene, u32(-1) if it cannot be read. Only its transparency is taken.
u32 CRayTracer::GetTexture(const shared_str& name, SLoading& loading)
{
	const xr_vector<shared_str>::iterator	known	= std::find(loading.textures.begin(), loading.textures.end(), name);
	if (known != loading.textures.end())
		return			u32(known - loading.textures.begin());

	string_path			path;
	if (loading.textures.size() == MAX_TEXTURES || (!FS.exist(path, "$game_textures$", *name, ".dds") && !FS.exist(path, "$level$", *name, ".dds")))
		return			u32(-1);
	DirectX::ScratchImage	file, plain;
	IReader*			reader	= FS.r_open(path);
	const HRESULT		loaded	= DirectX::LoadFromDDSMemory((const u8*)reader->pointer(), reader->length(), DirectX::DDS_FLAGS_NONE, NULL, file);
	FS.r_close			(reader);
	if (FAILED(loaded))
		return			u32(-1);

	// half a thousand pixels are enough for leaves
	size_t				mip		= 0;
	while (mip + 1 < file.GetMetadata().mipLevels && file.GetImage(mip, 0, 0)->width > 512)
		++mip;
	const DirectX::Image&	image	= *file.GetImage(mip, 0, 0);
	const HRESULT		unpacked	= DirectX::IsCompressed(image.format)
		? DirectX::Decompress(image, DXGI_FORMAT_R8G8B8A8_UNORM, plain)
		: DirectX::Convert(image, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, plain);
	if (FAILED(unpacked))
		return			u32(-1);

	const DirectX::Image&	pixels	= *plain.GetImage(0, 0, 0);
	const size_t		pitch	= (pixels.width + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~size_t(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
	xr_vector<u8>		alpha	(pitch * pixels.height);
	for (size_t y = 0; y < pixels.height; ++y)
		for (size_t x = 0; x < pixels.width; ++x)
			alpha[y * pitch + x]	= pixels.pixels[y * pixels.rowPitch + x * 4 + 3];

	D3D12_HEAP_PROPERTIES	heap = {};
	heap.Type			= D3D12_HEAP_TYPE_DEFAULT;
	D3D12_RESOURCE_DESC	desc = {};
	desc.Dimension		= D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Width			= pixels.width;
	desc.Height			= (UINT)pixels.height;
	desc.DepthOrArraySize	= 1;
	desc.MipLevels		= 1;
	desc.Format			= DXGI_FORMAT_R8_UNORM;
	desc.SampleDesc.Count	= 1;
	ComPtr<ID3D12Resource>	texture, upload;
	if (FAILED(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, NULL, IID_PPV_ARGS(&texture))) || !CreateUpload(&alpha.front(), alpha.size(), upload))
		return			u32(-1);

	D3D12_TEXTURE_COPY_LOCATION	from = {}, to = {};
	from.pResource		= upload.Get();
	from.Type			= D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	from.PlacedFootprint.Footprint.Format	= desc.Format;
	from.PlacedFootprint.Footprint.Width	= (UINT)desc.Width;
	from.PlacedFootprint.Footprint.Height	= desc.Height;
	from.PlacedFootprint.Footprint.Depth	= 1;
	from.PlacedFootprint.Footprint.RowPitch	= (UINT)pitch;
	to.pResource		= texture.Get();
	to.Type				= D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	m_list->CopyTextureRegion	(&to, 0, 0, 0, &from, NULL);
	const D3D12_RESOURCE_BARRIER	readable	= GetTransition(texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	m_list->ResourceBarrier		(1, &readable);
	loading.temporary.push_back	(upload);

	const u32			index	= loading.textures.size();
	D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
	descriptor.ptr		+= (VIEWS + index) * m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	m_device->CreateShaderResourceView	(texture.Get(), NULL, descriptor);
	loading.textures.push_back	(name);
	m_textures.push_back		(texture);
	loading.memory		+= u32(alpha.size());
	return				index;
}

// The triangles the shadow map would draw for the visual, in full detail. False if it casts no shadow or the rays cannot take it.
bool CRayTracer::GetMesh(const dxRender_Visual* visual, SLoading& loading, D3D12_RAYTRACING_GEOMETRY_DESC& mesh, SCutout& cutout)
{
	const FTreeVisual*	tree		= dynamic_cast<const FTreeVisual*>(visual);
	const Fvisual*		usual		= dynamic_cast<const Fvisual*>(visual);
	const bool			fast		= usual && usual->m_fast;
	const IRender_Mesh*	source		= tree;
	if (usual)
		source			= fast ? usual->m_fast : usual;
	if (!source || !visual->shader || !visual->shader->E[SE_R2_SHADOW] || visual->shader->E[SE_R2_SHADOW]->passes.empty())
		return			false;

	const xr_vector<ID3DVertexBuffer*>&	vbs	= fast ? RImplementation.xVB : RImplementation.nVB;
	const xr_vector<ID3DIndexBuffer*>&	ibs	= fast ? RImplementation.xIB : RImplementation.nIB;
	const u32			vb			= u32(std::find(vbs.begin(), vbs.end(), source->p_rm_Vertices) - vbs.begin());
	const u32			ib			= u32(std::find(ibs.begin(), ibs.end(), source->p_rm_Indices) - ibs.begin());
	if (vb >= m_vertices[fast].size() || ib >= m_indices[fast].size())
		return			false;

	u32					first		= source->iBase, count = source->iCount;
	const FSlideWindowItem*	details	= NULL;
	if (const FProgressive* progressive = dynamic_cast<const FProgressive*>(visual))
		details			= fast ? progressive->xSWI : &progressive->nSWI;
	else if (const FTreeVisual_PM* progressive = dynamic_cast<const FTreeVisual_PM*>(visual))
		details			= progressive->pSWI;
	if (details) {
		first			+= details->sw[0].offset;
		count			= details->sw[0].num_tris * 3;
	}

	const D3DVERTEXELEMENT9*	format	= RImplementation.getVB_Format(vb, fast);
	const D3DVERTEXELEMENT9*	uv		= NULL;
	const u32			stride		= (u32)FVF::ComputeVertexSize(format, 0);
	bool				position	= false;
	for (const D3DVERTEXELEMENT9* e = format; e->Stream != 0xff; ++e) {
		position		= position || (e->Usage == D3DDECLUSAGE_POSITION && e->Type == D3DDECLTYPE_FLOAT3 && !e->Offset);
		if (e->Usage == D3DDECLUSAGE_TEXCOORD && !e->UsageIndex && (e->Type == D3DDECLTYPE_SHORT2 || e->Type == D3DDECLTYPE_SHORT4))
			uv			= e;
	}
	if (!position)
		return			false;

	ZeroMemory			(&mesh, sizeof(mesh));
	ZeroMemory			(&cutout, sizeof(cutout));
	mesh.Type			= D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
	mesh.Flags			= D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
	mesh.Triangles.IndexFormat	= DXGI_FORMAT_R16_UINT;
	mesh.Triangles.IndexCount	= count;
	mesh.Triangles.IndexBuffer	= m_indices[fast][ib].resource->GetGPUVirtualAddress() + first * sizeof(u16);
	mesh.Triangles.VertexFormat	= DXGI_FORMAT_R32G32B32_FLOAT;
	mesh.Triangles.VertexCount	= source->vCount;
	mesh.Triangles.VertexBuffer.StartAddress	= m_vertices[fast][vb].resource->GetGPUVirtualAddress() + source->vBase * stride;
	mesh.Triangles.VertexBuffer.StrideInBytes	= stride;

	// the simple geometry is only made for what has no holes; of the rest the shader of the shadow map knows it
	const SPass&		pass		= *visual->shader->E[SE_R2_SHADOW]->passes[0];
	if (!fast && pass.ps && strstr(*pass.ps->cName, "aref")) {
		if (!uv || !pass.T || pass.T->empty())
			return		false;
		cutout.texture	= GetTexture(pass.T->front().second->cName, loading);
		if (cutout.texture == u32(-1))
			return		false;
		cutout.first_uv	= loading.uvs.size();
		cutout.uv_scale	= tree ? 1.f / float(FTreeVisual_quant) : 32.f / 32768.f;
		const u16*		indices		= (const u16*)&m_indices[fast][ib].copy.front() + first;
		const u8*		uvs			= &m_vertices[fast][vb].copy.front() + source->vBase * stride + uv->Offset;
		for (u32 i = 0; i < count; ++i)
			loading.uvs.push_back	(*(const u32*)(uvs + indices[i] * stride));
		mesh.Flags		= D3D12_RAYTRACING_GEOMETRY_FLAG_NONE;
	}
	loading.triangles	+= count / 3;
	return				true;
}

bool CRayTracer::BuildStructure(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, SLoading& loading, ComPtr<ID3D12Resource>& structure)
{
	ComPtr<ID3D12Resource>	scratch;
	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO	info = {};
	m_device->GetRaytracingAccelerationStructurePrebuildInfo	(&inputs, &info);
	if (!CreateBuffer(info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, structure))
		return			false;
	if (!CreateBuffer(info.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON, scratch))
		return			false;
	loading.temporary.push_back	(scratch);
	loading.memory		+= u32(info.ResultDataMaxSizeInBytes);

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC	build = {};
	build.DestAccelerationStructureData		= structure->GetGPUVirtualAddress();
	build.Inputs							= inputs;
	build.ScratchAccelerationStructureData	= scratch->GetGPUVirtualAddress();
	m_list->BuildRaytracingAccelerationStructure	(&build, 0, NULL);

	D3D12_RESOURCE_BARRIER	barrier = {};
	barrier.Type		= D3D12_RESOURCE_BARRIER_TYPE_UAV;
	barrier.UAV.pResource	= structure.Get();
	m_list->ResourceBarrier	(1, &barrier);
	return				true;
}

bool CRayTracer::BuildMeshes(const D3D12_RAYTRACING_GEOMETRY_DESC* meshes, u32 count, SLoading& loading)
{
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS	inputs = {};
	inputs.Type			= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
	inputs.Flags		= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	inputs.DescsLayout	= D3D12_ELEMENTS_LAYOUT_ARRAY;
	inputs.NumDescs		= count;
	inputs.pGeometryDescs	= meshes;
	m_structures.push_back	(ComPtr<ID3D12Resource>());
	return				BuildStructure(inputs, loading, m_structures.back());
}

bool CRayTracer::BuildScene(SLoading& loading)
{
	// a tree is a mesh put into many places, everything else stands where it was modelled
	typedef std::pair<std::pair<ID3DVertexBuffer*, u32>, std::pair<const Shader*, u32> >	tree_kind;
	xr_map<tree_kind, u32>						kinds;
	xr_vector<D3D12_RAYTRACING_GEOMETRY_DESC>	solid, holes, trees;
	xr_vector<SCutout>							holes_cutouts, trees_cutouts;
	xr_vector<std::pair<u32, const Fmatrix*> >	places;
	D3D12_RAYTRACING_GEOMETRY_DESC				mesh;
	SCutout										cutout;
	for (u32 i = 0; i < RImplementation.Visuals.size(); ++i) {
		dxRender_Visual*	visual	= RImplementation.Visuals[i];
		if (const FTreeVisual* tree = dynamic_cast<const FTreeVisual*>(visual)) {
			const tree_kind	kind	(std::make_pair(tree->p_rm_Vertices, tree->vBase), std::make_pair(tree->shader._get(), tree->iBase));
			xr_map<tree_kind, u32>::iterator	known	= kinds.find(kind);
			if (known == kinds.end()) {
				const bool	taken	= GetMesh(visual, loading, mesh, cutout);
				known		= kinds.insert(std::make_pair(kind, taken ? trees.size() : u32(-1))).first;
				if (taken) {
					trees.push_back			(mesh);
					trees_cutouts.push_back	(cutout);
				}
			}
			visual->m_bRayTraced	= known->second != u32(-1);
			if (visual->m_bRayTraced)
				places.push_back	(std::make_pair(known->second, &tree->xform));
		} else {
			visual->m_bRayTraced	= GetMesh(visual, loading, mesh, cutout);
			if (visual->m_bRayTraced && mesh.Flags == D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE)
				solid.push_back			(mesh);
			else if (visual->m_bRayTraced) {
				holes.push_back			(mesh);
				holes_cutouts.push_back	(cutout);
			}
		}
	}
	if (solid.empty() && holes.empty() && trees.empty())
		return			false;

	xr_vector<D3D12_RAYTRACING_INSTANCE_DESC>	instances;
	D3D12_RAYTRACING_INSTANCE_DESC	instance = {};
	instance.InstanceMask	= 0xff;
	instance.Transform[0][0]	= instance.Transform[1][1] = instance.Transform[2][2] = 1.f;
	if (!solid.empty()) {
		if (!BuildMeshes(&solid.front(), solid.size(), loading))
			return		false;
		instance.AccelerationStructure	= m_structures.back()->GetGPUVirtualAddress();
		instances.push_back	(instance);
	}
	if (!holes.empty()) {
		if (!BuildMeshes(&holes.front(), holes.size(), loading))
			return		false;
		instance.AccelerationStructure	= m_structures.back()->GetGPUVirtualAddress();
		instances.push_back	(instance);
	}
	const u32			first_tree	= m_structures.size();
	for (u32 i = 0; i < trees.size(); ++i)
		if (!BuildMeshes(&trees[i], 1, loading))
			return		false;
	for (u32 i = 0; i < places.size(); ++i) {
		const Fmatrix&	m	= *places[i].second;
		const Fvector*	rows[4]	= { &m.i, &m.j, &m.k, &m.c };
		for (u32 column = 0; column < 4; ++column) {
			instance.Transform[0][column]	= rows[column]->x;
			instance.Transform[1][column]	= rows[column]->y;
			instance.Transform[2][column]	= rows[column]->z;
		}
		instance.InstanceID	= holes.size() + places[i].first;	// its line among the cutouts
		instance.AccelerationStructure	= m_structures[first_tree + places[i].first]->GetGPUVirtualAddress();
		instances.push_back	(instance);
	}

	ComPtr<ID3D12Resource>	upload;
	if (!CreateUpload(&instances.front(), instances.size() * sizeof(instance), upload))
		return			false;
	loading.temporary.push_back	(upload);
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS	inputs = {};
	inputs.Type			= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
	inputs.Flags		= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	inputs.DescsLayout	= D3D12_ELEMENTS_LAYOUT_ARRAY;
	inputs.NumDescs		= instances.size();
	inputs.InstanceDescs	= upload->GetGPUVirtualAddress();
	if (!BuildStructure(inputs, loading, m_scene))
		return			false;

	// what tells the holes; never empty, a view of nothing is not allowed
	holes_cutouts.insert	(holes_cutouts.end(), trees_cutouts.begin(), trees_cutouts.end());
	holes_cutouts.push_back	(SCutout());
	loading.uvs.push_back	(0);
	const void*			data[2]		= { &loading.uvs.front(), &holes_cutouts.front() };
	const u64			sizes[2]	= { loading.uvs.size() * sizeof(u32), holes_cutouts.size() * sizeof(SCutout) };
	ComPtr<ID3D12Resource>*	buffers[2]	= { &m_uvs, &m_cutouts };
	for (u32 i = 0; i < 2; ++i) {
		if (!CreateUpload(data[i], sizes[i], upload) || !CreateBuffer(sizes[i], D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COMMON, *buffers[i]))
			return		false;
		m_list->CopyBufferRegion	(buffers[i]->Get(), 0, upload.Get(), 0, sizes[i]);
		loading.temporary.push_back	(upload);
		loading.memory	+= u32(sizes[i]);
	}
	Msg					("* rays: %d solid meshes, %d with holes, %d trees of %d kinds, %d textures", solid.size(), holes.size(), places.size(), trees.size(), loading.textures.size());
	return				true;
}

void CRayTracer::Load()
{
	if (!m_device)
		return;
	CTimer				timer;
	timer.Start			();
	WaitIdle			();

	SLoading			loading;
	loading.triangles	= 0;
	loading.memory		= 0;
	bool				built	= SUCCEEDED(m_allocators[0]->Reset()) && SUCCEEDED(m_list->Reset(m_allocators[0].Get(), NULL));
	if (built) {
		built			= BuildScene(loading);
		built			= SUCCEEDED(m_list->Close()) && built;
		if (built) {
			ID3D12CommandList*	list	= m_list.Get();
			m_queue->ExecuteCommandLists	(1, &list);
			WaitIdle	();
		}
	}
	if (built)
		Msg				("* rays: %d triangles, %d MB, built in %d ms", loading.triangles, loading.memory >> 20, timer.GetElapsed_ms());
	else {
		Msg				("! rays: no scene for this level, the sun keeps its shadow map");
		Unload			();
	}
	for (u32 i = 0; i < 2; ++i) {
		m_vertices[i].clear	();
		m_indices[i].clear	();
	}
}

void CRayTracer::Unload()
{
	if (m_scene)
		WaitIdle		();
	m_scene.Reset		();
	m_structures.clear	();
	m_uvs.Reset			();
	m_cutouts.Reset		();
	m_textures.clear	();
	for (u32 i = 0; i < 2; ++i) {
		m_vertices[i].clear	();
		m_indices[i].clear	();
	}
}

//////////////////////////////////////////////////////////////////////////
// The frame

bool CRayTracer::IsEnabled() const
{
	return				m_scene && ps_r2_ls_flags_ext.test(R2FLAGEXT_SUN_RAYS);
}

void CRayTracer::CopyDepth()
{
	// the depth buffer cannot be read while it is bound
	RCache.set_RT		(NULL, 0);
	RCache.set_RT		(NULL, 1);
	RCache.set_RT		(NULL, 2);
	RCache.set_ZB		(NULL);
	HW.pContext->OMSetRenderTargets	(0, NULL, NULL);

	ComPtr<ID3D11ComputeShader>			shader;
	ComPtr<ID3D11ShaderResourceView>	texture;
	HW.pContext->CSGetShader			(&shader, NULL, NULL);
	HW.pContext->CSGetShaderResources	(0, 1, &texture);

	ID3D11UnorderedAccessView*			target	= m_depth11.Get();
	HW.pContext->CSSetShader			(m_copy_depth.Get(), NULL, 0);
	HW.pContext->CSSetShaderResources	(0, 1, &HW.pBaseZBSRView);
	HW.pContext->CSSetUnorderedAccessViews	(0, 1, &target, NULL);
	HW.pContext->Dispatch				((m_width + 7) / 8, (m_height + 7) / 8, 1);

	// the renderer remembers what it has bound, give it back
	target				= NULL;
	HW.pContext->CSSetUnorderedAccessViews	(0, 1, &target, NULL);
	HW.pContext->CSSetShaderResources	(0, 1, texture.GetAddressOf());
	HW.pContext->CSSetShader			(shader.Get(), NULL, 0);
}

void CRayTracer::Render(const Fvector& sun_direction)
{
	if (!m_device || !CreateTargets())
		return;
	if (!IsEnabled()) {
		const float		light[4]	= { 0.f, 0.f, 0.f, 0.f };
		HW.pContext->ClearRenderTargetView	(m_shadow11.Get(), light);
		m_time			= 0.f;
		return;
	}
	PIX_EVENT			(RAYS_SUN);

	CopyDepth			();
	m_context11->Signal	(m_fence11.Get(), ++m_fence_value);
	HW.pContext->Flush	();
	m_queue->Wait		(m_fence.Get(), m_fence_value);

	const u32			frame		= m_frame++ % FRAMES;
	while (m_fence->GetCompletedValue() < m_allocators_used[frame])
		SwitchToThread	();
	if (m_allocators_used[frame])
		ReadTime		(frame);
	m_allocators[frame]->Reset	();
	m_list->Reset		(m_allocators[frame].Get(), NULL);
	m_list->EndQuery	(m_times.Get(), D3D12_QUERY_TYPE_TIMESTAMP, frame * 2);

	SSunRays			params;
	params.unproject	= Device.mInvFullTransform;
	params.to_sun.invert	(sun_direction).normalize();
	params.ray_length	= 1000.f;
	params.eye			= Device.vCameraPosition;
	params.sun_size		= tanf(deg2rad(ps_r5_sun_size));
	params.pixel_size	= 2.f * tanf(deg2rad(Device.fFOV) * 0.5f) / float(m_height);
	params.unused.set	(0.f, 0.f, 0.f);

	ID3D12DescriptorHeap*	heap	= m_descriptors.Get();
	m_list->SetDescriptorHeaps		(1, &heap);
	m_list->SetComputeRootSignature	(m_root.Get());
	m_list->SetComputeRoot32BitConstants		(0, sizeof(params) / 4, &params, 0);
	m_list->SetComputeRootShaderResourceView	(1, m_scene->GetGPUVirtualAddress());
	m_list->SetComputeRootShaderResourceView	(2, m_uvs->GetGPUVirtualAddress());
	m_list->SetComputeRootShaderResourceView	(3, m_cutouts->GetGPUVirtualAddress());
	D3D12_GPU_DESCRIPTOR_HANDLE	views	= m_descriptors->GetGPUDescriptorHandleForHeapStart();
	m_list->SetComputeRootDescriptorTable		(4, views);
	views.ptr			+= VIEWS * m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	m_list->SetComputeRootDescriptorTable		(5, views);

	// every pass writes what the next one reads
	const D3D12_RESOURCE_STATES	idle	= D3D12_RESOURCE_STATE_COMMON;
	const D3D12_RESOURCE_STATES	read	= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	const D3D12_RESOURCE_STATES	write	= D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	const D3D12_RESOURCE_BARRIER	barriers[PASSES + 1][2] = {
		{ GetTransition(m_depth.Get(), idle, read),		GetTransition(m_raw.Get(), read, write) },
		{ GetTransition(m_raw.Get(), write, read),		GetTransition(m_smooth.Get(), read, write) },
		{ GetTransition(m_smooth.Get(), write, read),	GetTransition(m_shadow.Get(), idle, write) },
		{ GetTransition(m_depth.Get(), read, idle),		GetTransition(m_shadow.Get(), write, idle) },
	};
	for (u32 i = 0; i < PASSES; ++i) {
		m_list->ResourceBarrier		(2, barriers[i]);
		m_list->SetPipelineState	(m_passes[i].Get());
		m_list->Dispatch			((m_width + 7) / 8, (m_height + 7) / 8, 1);
	}
	m_list->ResourceBarrier	(2, barriers[PASSES]);

	m_list->EndQuery	(m_times.Get(), D3D12_QUERY_TYPE_TIMESTAMP, frame * 2 + 1);
	m_list->ResolveQueryData	(m_times.Get(), D3D12_QUERY_TYPE_TIMESTAMP, frame * 2, 2, m_times_read.Get(), frame * 2 * sizeof(u64));
	m_list->Close		();

	ID3D12CommandList*	list		= m_list.Get();
	m_queue->ExecuteCommandLists	(1, &list);
	m_queue->Signal		(m_fence.Get(), ++m_fence_value);
	m_allocators_used[frame]	= m_fence_value;
	m_context11->Wait	(m_fence11.Get(), m_fence_value);
}

void CRayTracer::ReadTime(u32 frame)
{
	const u64*			times		= NULL;
	u64					frequency	= 0;
	const D3D12_RANGE	range		= { frame * 2 * sizeof(u64), (frame + 1) * 2 * sizeof(u64) };
	const D3D12_RANGE	nothing		= { 0, 0 };
	if (FAILED(m_queue->GetTimestampFrequency(&frequency)) || FAILED(m_times_read->Map(0, &range, (void**)&times)))
		return;
	const float			time		= float(double(times[frame * 2 + 1] - times[frame * 2]) * 1000. / double(frequency));
	m_times_read->Unmap	(0, &nothing);
	m_time				+= (time - m_time) * 0.05f;
}

void CRayTracer::WaitIdle()
{
	m_queue->Signal		(m_fence.Get(), ++m_fence_value);
	while (m_fence->GetCompletedValue() < m_fence_value)
		SwitchToThread	();
}
