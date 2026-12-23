#include "stdafx.h"
#include "RayTracer.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"
#include "../xrRender/FTreeVisual.h"
#include "../xrRender/SkeletonX.h"

#include <DirectXTex.h>
#include <dxgi1_2.h>

// built from the .hlsl files beside this one
#include "copy_depth.h"
#include "skinning.h"
#include "sun_rays.h"
#include "sun_rays_more.h"
#include "light_rays.h"
#include "light_rays_more.h"
#include "filter.h"
#include "filter_sun.h"
#include "filter_light.h"

#pragma comment(lib, "d3d12.lib")

#define r5_RT_ray_shadow	"$user$ray_shadow"
#define r5_RT_ray_lights	"$user$ray_lights"

// Logs what failed and leaves the calling function with false.
#define CHECK_RAYS(expression)																\
	do {																					\
		const HRESULT	result	= (expression);												\
		if (FAILED(result)) {																\
			Msg			("! rays: 0x%08x at %s(%d): %s", result, __FUNCTION__, __LINE__, #expression);	\
			return		false;																\
		}																					\
	} while (0)

float					ps_r5_sun_size		= 0.27f;	// the real sun
float					ps_r5_light_size	= 0.04f;	// a bulb

// params in rays.hlsli
struct CRayTracer::SRays
{
	Fmatrix				unproject;
	Fvector				eye;
	float				pixel_size;
	Fvector				source;
	float				source_size;
	Fvector				axis;
	float				cone;
	float				range;
	u32					layer;
	u32					corner	[2];
	u32					extent	[2];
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

static D3D12_RAYTRACING_GEOMETRY_DESC GetTriangles(D3D12_GPU_VIRTUAL_ADDRESS vertices, u32 stride, u32 vertex_count, D3D12_GPU_VIRTUAL_ADDRESS indices, u32 index_count)
{
	D3D12_RAYTRACING_GEOMETRY_DESC	mesh = {};
	mesh.Type			= D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
	mesh.Flags			= D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
	mesh.Triangles.IndexFormat	= DXGI_FORMAT_R16_UINT;
	mesh.Triangles.IndexCount	= index_count;
	mesh.Triangles.IndexBuffer	= indices;
	mesh.Triangles.VertexFormat	= DXGI_FORMAT_R32G32B32_FLOAT;
	mesh.Triangles.VertexCount	= vertex_count;
	mesh.Triangles.VertexBuffer.StartAddress	= vertices;
	mesh.Triangles.VertexBuffer.StrideInBytes	= stride;
	return				mesh;
}

static D3D12_RAYTRACING_INSTANCE_DESC GetInstance(ID3D12Resource* structure, const Fmatrix& place)
{
	D3D12_RAYTRACING_INSTANCE_DESC	instance = {};
	instance.InstanceMask			= 0xff;
	instance.AccelerationStructure	= structure->GetGPUVirtualAddress();
	const Fvector*		rows[4]		= { &place.i, &place.j, &place.k, &place.c };
	for (u32 column = 0; column < 4; ++column) {
		instance.Transform[0][column]	= rows[column]->x;
		instance.Transform[1][column]	= rows[column]->y;
		instance.Transform[2][column]	= rows[column]->z;
	}
	return				instance;
}

CRayTracer::CRayTracer()
{
	for (u32 i = 0; i < FRAMES; ++i) {
		m_frames[i].used		= 0;
		m_frames[i].span_count	= 0;
	}
	for (u32 i = 0; i < TIMES; ++i)
		m_time[i]		= 0.f;
	m_static_instances	= 0;
	m_bent_count		= 0;
	m_collecting		= false;
	m_fence_value		= 0;
	m_width				= 0;
	m_height			= 0;
	m_frame				= 0;
	m_scene_frame		= u32(-1);
}

void CRayTracer::Create()
{
	// the shaders ask for the textures even when there are no rays: empty means no shadow
	m_shadow_texture.create	(r5_RT_ray_shadow);
	m_lights_texture.create	(r5_RT_ray_lights);

	if (RImplementation.o.dx10_msaa) {
		Msg				("! rays: not with MSAA, the shadow maps stay");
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
	if (m_lights_texture)
		m_lights_texture->surface_set	(NULL);
	m_shadow_texture.destroy	();
	m_lights_texture.destroy	();
	m_copy_depth.Reset	();
	m_shadow11.Reset	();
	m_depth11.Reset		();
	m_lights.Reset		();
	m_shadow.Reset		();
	m_depth.Reset		();
	m_between[0].Reset	();
	m_between[1].Reset	();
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
	m_skinning.Reset	();
	m_skinning_root.Reset	();
	m_descriptors.Reset	();
	m_list.Reset		();
	for (u32 i = 0; i < FRAMES; ++i) {
		m_frames[i]		= SFrame();
		m_frames[i].used		= 0;
		m_frames[i].span_count	= 0;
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
		CHECK_RAYS		(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_frames[i].allocator)));
	CHECK_RAYS			(m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_frames[0].allocator.Get(), NULL, IID_PPV_ARGS(&m_list)));
	CHECK_RAYS			(m_list->Close());

	D3D12_DESCRIPTOR_HEAP_DESC	heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS + MAX_TEXTURES, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
	CHECK_RAYS			(m_device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
	CHECK_RAYS			(m_device->CreateRootSignature(0, g_sun_rays, sizeof(g_sun_rays), IID_PPV_ARGS(&m_root)));
	const D3D12_SHADER_BYTECODE	shaders[PASSES] = {
		{ g_sun_rays,		sizeof(g_sun_rays) },
		{ g_sun_rays_more,	sizeof(g_sun_rays_more) },
		{ g_light_rays,		sizeof(g_light_rays) },
		{ g_light_rays_more,	sizeof(g_light_rays_more) },
		{ g_filter,			sizeof(g_filter) },
		{ g_filter_sun,		sizeof(g_filter_sun) },
		{ g_filter_light,	sizeof(g_filter_light) },
	};
	for (u32 i = 0; i < PASSES; ++i) {
		D3D12_COMPUTE_PIPELINE_STATE_DESC	pipeline = {};
		pipeline.pRootSignature	= m_root.Get();
		pipeline.CS		= shaders[i];
		CHECK_RAYS		(m_device->CreateComputePipelineState(&pipeline, IID_PPV_ARGS(&m_passes[i])));
	}

	D3D12_COMPUTE_PIPELINE_STATE_DESC	skinning = {};
	CHECK_RAYS			(m_device->CreateRootSignature(0, g_skinning, sizeof(g_skinning), IID_PPV_ARGS(&m_skinning_root)));
	skinning.pRootSignature	= m_skinning_root.Get();
	skinning.CS.pShaderBytecode	= g_skinning;
	skinning.CS.BytecodeLength	= sizeof(g_skinning);
	CHECK_RAYS			(m_device->CreateComputePipelineState(&skinning, IID_PPV_ARGS(&m_skinning)));

	// two moments for every span, the start and the end
	D3D12_QUERY_HEAP_DESC	times = { D3D12_QUERY_HEAP_TYPE_TIMESTAMP, FRAMES * MAX_SPANS * 2 };
	CHECK_RAYS			(m_device->CreateQueryHeap(&times, IID_PPV_ARGS(&m_times)));
	if (!CreateBuffer(FRAMES * MAX_SPANS * 2 * sizeof(u64), D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, m_times_read))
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

// Of the size of the frame: the textures that both devices see, and the two the passes hand on to each other.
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

	ComPtr<ID3D11Texture2D>	textures[3];
	ComPtr<ID3D12Resource>*	shared[3]	= { &m_depth, &m_shadow, &m_lights };
	const DXGI_FORMAT		formats[3]	= { DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM };
	const u32				layers[3]	= { 1, 1, MAX_LIGHTS };
	for (u32 i = 0; i < 3; ++i) {
		desc.Format		= formats[i];
		desc.ArraySize	= layers[i];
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
	m_lights_texture->surface_set	(textures[2].Get());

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
	CHECK_RAYS			(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &between, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, NULL, IID_PPV_ARGS(m_between[0].ReleaseAndGetAddressOf())));
	CHECK_RAYS			(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &between, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, NULL, IID_PPV_ARGS(m_between[1].ReleaseAndGetAddressOf())));

	// in the order of ROOT in rays.hlsli
	D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
	const u32			step		= m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	ID3D12Resource*		read[3]		= { m_depth.Get(), m_between[0].Get(), m_between[1].Get() };
	ID3D12Resource*		written[4]	= { m_between[0].Get(), m_between[1].Get(), m_shadow.Get(), m_lights.Get() };
	for (u32 i = 0; i < 3; ++i, descriptor.ptr += step)
		m_device->CreateShaderResourceView	(read[i], NULL, descriptor);
	for (u32 i = 0; i < 4; ++i, descriptor.ptr += step)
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
	resources									temporary;	// until the GPU is done with the building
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

// The data in the memory of the GPU, for the shaders and the structures, once the list is executed.
bool CRayTracer::CreateCopy(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer)
{
	ComPtr<ID3D12Resource>	upload;
	if (!CreateUpload(data, size, upload) || !CreateBuffer(size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COMMON, buffer))
		return			false;
	m_list->CopyBufferRegion	(buffer.Get(), 0, upload.Get(), 0, size);
	const D3D12_RESOURCE_BARRIER	readable	= GetTransition(buffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	m_list->ResourceBarrier		(1, &readable);
	temporary.push_back	(upload);
	return				true;
}

// Keeps the buffer if it is big enough. The old one stays among the temporary: the GPU may still be reading it.
bool CRayTracer::ReserveBuffer(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, resources& temporary, ComPtr<ID3D12Resource>& buffer)
{
	if (buffer && buffer->GetDesc().Width >= size)
		return			true;
	if (buffer) {
		temporary.push_back	(buffer);
		size			+= size / 2;
	}
	return				CreateBuffer(size, heap, flags, state, buffer);
}

// As CreateUpload, but into the buffer of an earlier frame that the GPU is done with.
bool CRayTracer::FillUpload(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer)
{
	if (!ReserveBuffer(size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ, temporary, buffer))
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

	ZeroMemory			(&cutout, sizeof(cutout));
	mesh				= GetTriangles(
		m_vertices[fast][vb].resource->GetGPUVirtualAddress() + source->vBase * stride, stride, source->vCount,
		m_indices[fast][ib].resource->GetGPUVirtualAddress() + first * sizeof(u16), count);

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

bool CRayTracer::BuildStructure(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, resources& temporary, SStructure& structure)
{
	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO	info = {};
	m_device->GetRaytracingAccelerationStructurePrebuildInfo	(&inputs, &info);
	if (!ReserveBuffer(info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, temporary, structure.resource))
		return			false;
	if (!ReserveBuffer(info.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON, temporary, structure.scratch))
		return			false;

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC	build = {};
	build.DestAccelerationStructureData		= structure.resource->GetGPUVirtualAddress();
	build.Inputs							= inputs;
	build.ScratchAccelerationStructureData	= structure.scratch->GetGPUVirtualAddress();
	m_list->BuildRaytracingAccelerationStructure	(&build, 0, NULL);

	D3D12_RESOURCE_BARRIER	barrier = {};
	barrier.Type		= D3D12_RESOURCE_BARRIER_TYPE_UAV;
	barrier.UAV.pResource	= structure.resource.Get();
	m_list->ResourceBarrier	(1, &barrier);
	return				true;
}

// Meshes that never change their shape: built once, and well.
bool CRayTracer::BuildMeshes(const D3D12_RAYTRACING_GEOMETRY_DESC* meshes, u32 count, resources& temporary, ComPtr<ID3D12Resource>& structure)
{
	SStructure			built;
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS	inputs = {};
	inputs.Type			= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
	inputs.Flags		= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	inputs.DescsLayout	= D3D12_ELEMENTS_LAYOUT_ARRAY;
	inputs.NumDescs		= count;
	inputs.pGeometryDescs	= meshes;
	if (!BuildStructure(inputs, temporary, built))
		return			false;
	temporary.push_back	(built.scratch);
	structure			= built.resource;
	return				true;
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

	const u32			first_tree	= (solid.empty() ? 0 : 1) + (holes.empty() ? 0 : 1);
	m_structures.resize	(first_tree + trees.size());
	if (!solid.empty()) {
		if (!BuildMeshes(&solid.front(), solid.size(), loading.temporary, m_structures.front()))
			return		false;
		m_instances.push_back	(GetInstance(m_structures.front().Get(), Fidentity));
	}
	if (!holes.empty()) {
		if (!BuildMeshes(&holes.front(), holes.size(), loading.temporary, m_structures[first_tree - 1]))
			return		false;
		m_instances.push_back	(GetInstance(m_structures[first_tree - 1].Get(), Fidentity));
	}
	for (u32 i = 0; i < trees.size(); ++i)
		if (!BuildMeshes(&trees[i], 1, loading.temporary, m_structures[first_tree + i]))
			return		false;
	for (u32 i = 0; i < places.size(); ++i) {
		m_instances.push_back	(GetInstance(m_structures[first_tree + places[i].first].Get(), *places[i].second));
		m_instances.back().InstanceID	= holes.size() + places[i].first;	// its line among the cutouts
	}
	m_static_instances	= m_instances.size();

	// what tells the holes; never empty, a view of nothing is not allowed
	holes_cutouts.insert	(holes_cutouts.end(), trees_cutouts.begin(), trees_cutouts.end());
	holes_cutouts.push_back	(SCutout());
	loading.uvs.push_back	(0);
	if (!CreateCopy(&loading.uvs.front(), loading.uvs.size() * sizeof(u32), loading.temporary, m_uvs) ||
		!CreateCopy(&holes_cutouts.front(), holes_cutouts.size() * sizeof(SCutout), loading.temporary, m_cutouts))
		return			false;
	for (u32 i = 0; i < m_structures.size(); ++i)
		loading.memory	+= u32(m_structures[i]->GetDesc().Width);
	loading.memory		+= u32(m_uvs->GetDesc().Width + m_cutouts->GetDesc().Width);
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
	ID3D12CommandAllocator*	allocator	= m_frames[0].allocator.Get();
	bool				built	= SUCCEEDED(allocator->Reset()) && SUCCEEDED(m_list->Reset(allocator, NULL));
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
	if (m_queue && m_fence)
		WaitIdle		();
	ReleaseModels		();
	m_models.clear		();
	m_bent_structure	= SStructure();
	m_bent_vertices.Reset	();
	for (u32 i = 0; i < FRAMES; ++i)
		m_frames[i].temporary.clear	();

	m_scene				= SStructure();
	m_scene_frame		= u32(-1);
	m_instances.clear	();
	m_static_instances	= 0;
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
// The models

// Uploads the mesh the way the shader of skinning reads it, whatever number of bones it has for a vertex.
bool CRayTracer::LoadModel(const Fvisual& visual, const CSkeletonX& skeleton, SModel& model)
{
	xr_vector<SVertex>	vertices	(visual.vCount);
	for (u32 i = 0; i < vertices.size(); ++i) {
		SVertex&		to			= vertices[i];
		// the weights are rounded as the picture has them
		#define WEIGHT(w)	u32(clampr(iFloor((w) * 255.f + .5f), 0, 255))
		switch (skeleton.RenderMode) {
		case CSkeletonX::RM_SINGLE:
		case CSkeletonX::RM_SKINNING_1B: {
			const vertBoned1W&	from	= skeleton.Vertices1W[i];
			to.position		= from.P;
			to.bones		= from.matrix << 24;
			to.weights		= 0;
			break;
		}
		case CSkeletonX::RM_SKINNING_2B: {
			const vertBoned2W&	from	= skeleton.Vertices2W[i];
			to.position		= from.P;
			to.bones		= from.matrix1 | from.matrix0 << 24;
			to.weights		= WEIGHT(from.w);
			break;
		}
		case CSkeletonX::RM_SKINNING_3B: {
			const vertBoned3W&	from	= skeleton.Vertices3W[i];
			to.position		= from.P;
			to.bones		= from.m[0] | from.m[1] << 8 | from.m[2] << 24;
			to.weights		= WEIGHT(from.w[0]) | WEIGHT(from.w[1]) << 8;
			break;
		}
		case CSkeletonX::RM_SKINNING_4B: {
			const vertBoned4W&	from	= skeleton.Vertices4W[i];
			to.position		= from.P;
			to.bones		= from.m[0] | from.m[1] << 8 | from.m[2] << 16 | from.m[3] << 24;
			to.weights		= WEIGHT(from.w[0]) | WEIGHT(from.w[1]) << 8 | WEIGHT(from.w[2]) << 16;
			break;
		}
		}
		#undef WEIGHT
	}

	u32					first		= 0, count = visual.dwPrimitives * 3;
	if (const FProgressive* progressive = dynamic_cast<const FProgressive*>(&visual)) {
		first			= progressive->nSWI.sw[0].offset;
		count			= progressive->nSWI.sw[0].num_tris * 3;
	}

	resources&			temporary	= m_frames[m_frame % FRAMES].temporary;
	if (!CreateCopy(&vertices.front(), vertices.size() * sizeof(SVertex), temporary, model.vertices) ||
		!CreateCopy(&skeleton.m_Indices[first], count * sizeof(u16), temporary, model.indices))
		return			false;
	if (skeleton.RenderMode == CSkeletonX::RM_SINGLE) {
		const D3D12_RAYTRACING_GEOMETRY_DESC	mesh	= GetTriangles(model.vertices->GetGPUVirtualAddress(), sizeof(SVertex), vertices.size(), model.indices->GetGPUVirtualAddress(), count);
		if (!BuildMeshes(&mesh, 1, temporary, model.structure))
			return		false;
		// the structure has its own copy of the triangles
		temporary.push_back	(model.vertices);
		temporary.push_back	(model.indices);
		model.vertices.Reset	();
		model.indices.Reset		();
	}
	model.vertex_count	= vertices.size();
	model.index_count	= count;
	return				true;
}

const CRayTracer::SModel& CRayTracer::GetModel(const Fvisual& visual, const CSkeletonX& skeleton)
{
	SModel&				model		= m_models[visual.p_rm_Vertices];
	if (!model.key) {
		model.key			= visual.p_rm_Vertices;
		model.index_count	= 0;
		if (!LoadModel(visual, skeleton, model))
			model.index_count	= 0;
	}
	return				model;
}

void CRayTracer::AddModel(dxRender_Visual* visual, const Fmatrix& transform)
{
	const CSkeletonX*	skeleton	= dynamic_cast<const CSkeletonX*>(visual);
	const Fvisual*		usual		= dynamic_cast<const Fvisual*>(visual);
	if (!skeleton || !usual || skeleton->RenderMode == CSkeletonX::RM_SKINNING_SOFT || visual->m_bRayTraced)
		return;

	// what the shadow map would not draw either, and what has holes: that is left to it
	const ShaderElement*	shader	= visual->shader ? visual->shader->E[SE_R2_SHADOW]._get() : NULL;
	if (!shader || shader->passes.empty() || shader->flags.iPriority / 2 || shader->flags.bStrictB2F)
		return;
	const SPass&		pass		= *shader->passes[0];
	if (pass.ps && strstr(*pass.ps->cName, "aref"))
		return;

	const SModel&		model		= GetModel(*usual, *skeleton);
	if (!model.index_count)
		return;
	Fmatrix				place;
	if (model.structure) {
		place.mul_43	(transform, skeleton->Parent->LL_GetTransform_R(u16(skeleton->RMS_boneid)));
		if (_abs(place.i.dotproduct(Fvector().crossproduct(place.j, place.k))) < EPS)
			return;		// a hidden bone is shrunk to a point
		m_instances.push_back	(GetInstance(model.structure.Get(), place));
	} else {
		const SBentModel	bent	= { &model, m_bones.size() , m_bent_count };
		for (u32 i = 0; i < skeleton->RMS_bonecount; ++i) {
			place.mul_43	(transform, skeleton->Parent->LL_GetTransform_R(u16(i)));
			m_bones.push_back	(Fvector4().set(place._11, place._21, place._31, place._41));
			m_bones.push_back	(Fvector4().set(place._12, place._22, place._32, place._42));
			m_bones.push_back	(Fvector4().set(place._13, place._23, place._33, place._43));
		}
		m_bent.push_back	(bent);
		m_bent_count		+= model.vertex_count;
	}
	visual->m_bRayTraced	= true;
	m_taken.push_back	(visual);
}

void CRayTracer::ReleaseModels()
{
	for (u32 i = 0; i < m_taken.size(); ++i)
		m_taken[i]->m_bRayTraced	= false;
	m_taken.clear		();
	m_instances.resize	(m_static_instances);
	m_bent.clear		();
	m_bones.clear		();
	m_bent_count		= 0;
}

// Every object whose shadow may reach the picture: the sun, if there is one, throws it there, or a lamp in the picture shines on it.
void CRayTracer::CollectModels(const Fvector* sun_direction)
{
	const float			distance		= 150.f;	// from the camera, as far as the last shadow map goes
	const float			shadow_length	= 100.f;
	const CFrustum&		view			= RImplementation.ViewBase;
	xr_vector<light*>	lights;
	light_Package*		packages[2]		= { &RImplementation.LP_normal, &RImplementation.LP_pending };
	for (u32 i = 0; i < 2 && IsLightsEnabled(); ++i) {
		lights.insert	(lights.end(), packages[i]->v_shadowed.begin(), packages[i]->v_shadowed.end());
		if (IsAllLightsEnabled())
			lights.insert	(lights.end(), packages[i]->v_spot.begin(), packages[i]->v_spot.end());
	}

	m_collecting		= true;
	RImplementation.set_Object	(NULL);
	g_SpatialSpace->q_sphere	(m_objects, 0, STYPE_RENDERABLE, Device.vCameraPosition, distance);
	for (u32 i = 0; i < m_objects.size(); ++i) {
		ISpatial&		object		= *m_objects[i];
		const Fsphere&	sphere		= object.spatial.sphere;
		if (!object.spatial.sector)
			continue;

		bool			needed		= sun_direction != NULL;
		if (needed) {
			Fvector		end;
			end.mad		(sphere.P, *sun_direction, shadow_length);
			for (int plane = 0; needed && plane < view.p_count; ++plane)
				needed	= _min(view.planes[plane].classify(sphere.P), view.planes[plane].classify(end)) <= sphere.R;
		}
		for (u32 k = 0; !needed && k < lights.size(); ++k)
			needed		= lights[k]->position.distance_to_sqr(sphere.P) < _sqr(lights[k]->range + sphere.R);
		IRenderable*	renderable	= needed ? object.dcast_Renderable() : NULL;
		if (renderable)
			renderable->renderable_Render	();
	}
	m_collecting		= false;
}

// Bends the collected models and builds the scene of the frame: the level and the models in it.
bool CRayTracer::BuildModels()
{
	SFrame&				frame		= m_frames[m_frame % FRAMES];
	D3D12_RESOURCE_BARRIER	barrier	= {};
	barrier.Type		= D3D12_RESOURCE_BARRIER_TYPE_UAV;
	m_list->ResourceBarrier	(1, &barrier);		// the rays of the last frame are done with what is written here

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS	inputs = {};
	inputs.DescsLayout	= D3D12_ELEMENTS_LAYOUT_ARRAY;
	if (!m_bent.empty()) {
		if (!FillUpload(&m_bones.front(), m_bones.size() * sizeof(Fvector4), frame.temporary, frame.bones) ||
			!ReserveBuffer(m_bent_count * sizeof(Fvector), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON, frame.temporary, m_bent_vertices))
			return		false;

		const D3D12_GPU_VIRTUAL_ADDRESS	bent	= m_bent_vertices->GetGPUVirtualAddress();
		xr_vector<D3D12_RAYTRACING_GEOMETRY_DESC>	meshes;
		m_list->SetPipelineState			(m_skinning.Get());
		m_list->SetComputeRootSignature		(m_skinning_root.Get());
		m_list->SetComputeRootShaderResourceView	(2, frame.bones->GetGPUVirtualAddress());
		m_list->SetComputeRootUnorderedAccessView	(3, bent);
		for (u32 i = 0; i < m_bent.size(); ++i) {
			const SModel&	model		= *m_bent[i].model;
			const u32		params[3]	= { model.vertex_count, m_bent[i].first_bone, m_bent[i].first_vertex };
			m_list->SetComputeRoot32BitConstants		(0, 3, params, 0);
			m_list->SetComputeRootShaderResourceView	(1, model.vertices->GetGPUVirtualAddress());
			m_list->Dispatch	((model.vertex_count + 63) / 64, 1, 1);
			meshes.push_back	(GetTriangles(bent + m_bent[i].first_vertex * sizeof(Fvector), sizeof(Fvector), model.vertex_count, model.indices->GetGPUVirtualAddress(), model.index_count));
		}
		barrier			= GetTransition(m_bent_vertices.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
		m_list->ResourceBarrier	(1, &barrier);

		inputs.Type		= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
		inputs.Flags	= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD;
		inputs.NumDescs	= meshes.size();
		inputs.pGeometryDescs	= &meshes.front();
		if (!BuildStructure(inputs, frame.temporary, m_bent_structure))
			return		false;
		m_instances.push_back	(GetInstance(m_bent_structure.resource.Get(), Fidentity));
	}

	if (!FillUpload(&m_instances.front(), m_instances.size() * sizeof(m_instances.front()), frame.temporary, frame.instances))
		return			false;
	inputs.Type			= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
	inputs.Flags		= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	inputs.NumDescs		= m_instances.size();
	inputs.InstanceDescs	= frame.instances->GetGPUVirtualAddress();
	return				BuildStructure(inputs, frame.temporary, m_scene);
}

//////////////////////////////////////////////////////////////////////////
// The frame

bool CRayTracer::IsSunEnabled() const
{
	return				m_static_instances && ps_r2_ls_flags_ext.test(R2FLAGEXT_SUN_RAYS);
}

bool CRayTracer::IsLightsEnabled() const
{
	return				m_static_instances && ps_r2_ls_flags_ext.test(R2FLAGEXT_LIGHT_RAYS);
}

bool CRayTracer::IsAllLightsEnabled() const
{
	return				IsLightsEnabled() && ps_r2_ls_flags_ext.test(R2FLAGEXT_LIGHT_RAYS_ALL);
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

// Opens the list for a pass and binds what all of them read. The first pass in a frame also builds the scene and brings the depth.
bool CRayTracer::BeginPass(const Fvector* sun_direction)
{
	if (m_scene_frame == Device.dwFrame)
		m_list->Reset	(m_frames[m_frame % FRAMES].allocator.Get(), NULL);
	else {
		SFrame&			frame		= m_frames[++m_frame % FRAMES];
		while (m_fence->GetCompletedValue() < frame.used)
			SwitchToThread	();
		ReadTime		(m_frame % FRAMES);
		frame.span_count	= 0;
		frame.temporary.clear	();
		frame.allocator->Reset	();
		m_list->Reset	(frame.allocator.Get(), NULL);
		m_layers.clear	();

		BeginTime		(TIME_SCENE);
		CollectModels	(sun_direction);
		if (!BuildModels()) {
			Msg			("! rays: no scene for this frame, the shadow maps are back");
			m_list->Close	();
			Unload		();
			return		false;
		}
		EndTime			();

		// DX12 waits here for all that DX11 did before, also for its last use of the shadows
		CopyDepth		();
		m_context11->Signal	(m_fence11.Get(), ++m_fence_value);
		HW.pContext->Flush	();
		m_queue->Wait	(m_fence.Get(), m_fence_value);
		m_scene_frame	= Device.dwFrame;
	}

	ID3D12DescriptorHeap*	heap	= m_descriptors.Get();
	m_list->SetDescriptorHeaps		(1, &heap);
	m_list->SetComputeRootSignature	(m_root.Get());
	m_list->SetComputeRootShaderResourceView	(1, m_scene.resource->GetGPUVirtualAddress());
	m_list->SetComputeRootShaderResourceView	(2, m_uvs->GetGPUVirtualAddress());
	m_list->SetComputeRootShaderResourceView	(3, m_cutouts->GetGPUVirtualAddress());
	D3D12_GPU_DESCRIPTOR_HANDLE	views	= m_descriptors->GetGPUDescriptorHandleForHeapStart();
	m_list->SetComputeRootDescriptorTable		(4, views);
	views.ptr			+= VIEWS * m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	m_list->SetComputeRootDescriptorTable		(5, views);

	const D3D12_RESOURCE_BARRIER	readable	= GetTransition(m_depth.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	m_list->ResourceBarrier			(1, &readable);
	return				true;
}

// Sends the list off; DX11 goes on when it is done.
void CRayTracer::EndPass()
{
	const D3D12_RESOURCE_BARRIER	idle	= GetTransition(m_depth.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
	m_list->ResourceBarrier	(1, &idle);
	m_list->Close		();

	ID3D12CommandList*	list		= m_list.Get();
	m_queue->ExecuteCommandLists	(1, &list);
	m_queue->Signal		(m_fence.Get(), ++m_fence_value);
	m_frames[m_frame % FRAMES].used	= m_fence_value;
	m_context11->Wait	(m_fence11.Get(), m_fence_value);
}

// What is the same for the sun and the lamps: all of the frame, all sides.
void CRayTracer::FillRays(SRays& rays) const
{
	ZeroMemory			(&rays, sizeof(rays));
	rays.unproject		= Device.mInvFullTransform;
	rays.eye			= Device.vCameraPosition;
	rays.pixel_size		= 2.f * tanf(deg2rad(Device.fFOV) * 0.5f) / float(m_height);
	rays.cone			= -2.f;
	rays.extent[0]		= m_width;
	rays.extent[1]		= m_height;
}

// The first rays, the others, then the filter twice; each step writes what the next one reads.
void CRayTracer::Trace(const SRays& rays, u32 pass, u32 last_filter)
{
	const D3D12_RESOURCE_STATES	read	= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	const D3D12_RESOURCE_STATES	write	= D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	const D3D12_RESOURCE_BARRIER	barriers[4][2] = {
		{ GetTransition(m_between[0].Get(), read, write) },
		{ GetTransition(m_between[0].Get(), write, read), GetTransition(m_between[1].Get(), read, write) },
		{ GetTransition(m_between[1].Get(), write, read), GetTransition(m_between[0].Get(), read, write) },
		{ GetTransition(m_between[0].Get(), write, read) },
	};
	const u32			counts[4]	= { 1, 2, 2, 1 };
	const u32			steps[4]	= { pass, pass + 1, PASS_FILTER, last_filter };
	m_list->SetComputeRoot32BitConstants	(0, sizeof(rays) / 4, &rays, 0);
	for (u32 i = 0; i < 4; ++i) {
		m_list->ResourceBarrier		(counts[i], barriers[i]);
		m_list->SetPipelineState	(m_passes[steps[i]].Get());
		m_list->Dispatch			((rays.extent[0] + 7) / 8, (rays.extent[1] + 7) / 8, 1);
	}
}

void CRayTracer::RenderSun(const Fvector& direction)
{
	if (!m_device || !CreateTargets())
		return;
	if (!IsSunEnabled()) {
		const float		light[4]	= { 0.f, 0.f, 0.f, 0.f };
		HW.pContext->ClearRenderTargetView	(m_shadow11.Get(), light);
		m_time[TIME_SUN]	= 0.f;
		return;
	}
	PIX_EVENT			(RAYS_SUN);
	if (!BeginPass(&direction))
		return;

	SRays				rays;
	FillRays			(rays);
	rays.source.invert	(direction).normalize();
	rays.source_size	= tanf(deg2rad(ps_r5_sun_size));
	rays.range			= 1000.f;

	const D3D12_RESOURCE_BARRIER	writable	= GetTransition(m_shadow.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	const D3D12_RESOURCE_BARRIER	idle		= GetTransition(m_shadow.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
	BeginTime			(TIME_SUN);
	m_list->ResourceBarrier	(1, &writable);
	Trace				(rays, PASS_SUN, PASS_FILTER_SUN);
	m_list->ResourceBarrier	(1, &idle);
	EndTime				();
	EndPass				();
}

// The part of the frame that a ball in the world may cover.
static void GetScreenPart(const Fvector& centre, float radius, u32 (&corner)[2], u32 (&extent)[2])
{
	const float			size[2]		= { float(Device.dwWidth), float(Device.dwHeight) };
	float				low[2]		= { size[0], size[1] };
	float				high[2]		= { 0.f, 0.f };
	for (u32 i = 0; i < 8; ++i) {
		const Fvector	p			= Fvector().set(i & 1 ? radius : -radius, i & 2 ? radius : -radius, i & 4 ? radius : -radius).add(centre);
		Fvector4		projected;
		Device.mFullTransform.transform	(projected, p);
		if (projected.w < VIEWPORT_NEAR) {		// it reaches behind the eye
			low[0]		= low[1] = 0.f;
			high[0]		= size[0];
			high[1]		= size[1];
			break;
		}
		const float		place[2]	= { (projected.x / projected.w * 0.5f + 0.5f) * size[0], (0.5f - projected.y / projected.w * 0.5f) * size[1] };
		for (u32 k = 0; k < 2; ++k) {
			low[k]		= _min(low[k], place[k]);
			high[k]		= _max(high[k], place[k]);
		}
	}
	for (u32 k = 0; k < 2; ++k) {
		corner[k]		= u32(clampr(low[k] - 1.f, 0.f, size[k] - 1.f));
		extent[k]		= u32(clampr(high[k] + 2.f, float(corner[k] + 1), size[k])) - corner[k];
	}
}

void CRayTracer::RenderLights(const xr_vector<light*>& lights)
{
	for (u32 i = 0; i < lights.size(); ++i)
		lights[i]->vis.ray_ID	= u16(-1);
	if (!IsLightsEnabled())
		m_time[TIME_LIGHTS]	= 0.f;
	if (lights.empty() || !m_device || !IsLightsEnabled() || !CreateTargets())
		return;
	PIX_EVENT			(RAYS_LIGHTS);
	if (!BeginPass(NULL))
		return;

	const D3D12_RESOURCE_BARRIER	writable	= GetTransition(m_lights.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	const D3D12_RESOURCE_BARRIER	idle		= GetTransition(m_lights.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
	BeginTime			(TIME_LIGHTS);
	m_list->ResourceBarrier	(1, &writable);
	for (u32 i = 0; i < lights.size(); ++i) {
		light*			lamp		= lights[i];
		const bool		part		= lamp->flags.type == IRender_Light::OMNIPART;

		// a lamp that shines to all sides comes as six, one layer is enough for them
		for (u32 k = 0; part && k < m_layers.size() && lamp->vis.ray_ID == u16(-1); ++k)
			if (m_layers[k]->flags.type == IRender_Light::OMNIPART && m_layers[k]->range == lamp->range && m_layers[k]->position.similar(lamp->position, EPS_S))
				lamp->vis.ray_ID	= u16(k);
		if (lamp->vis.ray_ID != u16(-1) || m_layers.size() == MAX_LIGHTS)
			continue;
		lamp->vis.ray_ID	= u16(m_layers.size());
		m_layers.push_back	(lamp);

		SRays			rays;
		FillRays		(rays);
		rays.source		= lamp->position;
		rays.source_size	= ps_r5_light_size;
		rays.range		= lamp->range;
		rays.layer		= lamp->vis.ray_ID;
		if (!part) {
			// round the corners of the square that the shadow map would cover: compute_xf_spot
			const float	half		= _min(lamp->cone * 0.5f + deg2rad(2.5f), deg2rad(88.f));
			rays.axis.set	(lamp->direction).normalize();
			rays.cone		= _cos(atanf(tanf(half) * 1.4143f));
		}
		GetScreenPart	(part ? lamp->position : lamp->spatial.sphere.P, part ? lamp->range : lamp->spatial.sphere.R, rays.corner, rays.extent);
		Trace			(rays, PASS_LIGHT, PASS_FILTER_LIGHT);
	}
	m_list->ResourceBarrier	(1, &idle);
	EndTime				();
	EndPass				();
}

void CRayTracer::BeginTime(ETime of)
{
	SFrame&				frame		= m_frames[m_frame % FRAMES];
	VERIFY				(frame.span_count < MAX_SPANS);
	frame.spans[frame.span_count]	= of;
	m_list->EndQuery	(m_times.Get(), D3D12_QUERY_TYPE_TIMESTAMP, (m_frame % FRAMES * MAX_SPANS + frame.span_count) * 2);
}

void CRayTracer::EndTime()
{
	const u32			query		= (m_frame % FRAMES * MAX_SPANS + m_frames[m_frame % FRAMES].span_count++) * 2;
	m_list->EndQuery	(m_times.Get(), D3D12_QUERY_TYPE_TIMESTAMP, query + 1);
	m_list->ResolveQueryData	(m_times.Get(), D3D12_QUERY_TYPE_TIMESTAMP, query, 2, m_times_read.Get(), query * sizeof(u64));
}

void CRayTracer::ReadTime(u32 frame)
{
	const u64*			times		= NULL;
	u64					frequency	= 0;
	const u32			first		= frame * MAX_SPANS * 2;
	const D3D12_RANGE	range		= { first * sizeof(u64), (first + MAX_SPANS * 2) * sizeof(u64) };
	const D3D12_RANGE	nothing		= { 0, 0 };
	if (!m_frames[frame].span_count || FAILED(m_queue->GetTimestampFrequency(&frequency)) || FAILED(m_times_read->Map(0, &range, (void**)&times)))
		return;
	float				sums		[TIMES]	= {};
	for (u32 i = 0; i < m_frames[frame].span_count; ++i)
		sums[m_frames[frame].spans[i]]	+= float(double(times[first + i * 2 + 1] - times[first + i * 2]) * 1000. / double(frequency));
	m_times_read->Unmap	(0, &nothing);
	for (u32 i = 0; i < TIMES; ++i)
		m_time[i]		+= (sums[i] - m_time[i]) * 0.05f;
}

void CRayTracer::WaitIdle()
{
	m_queue->Signal		(m_fence.Get(), ++m_fence_value);
	while (m_fence->GetCompletedValue() < m_fence_value)
		SwitchToThread	();
}
