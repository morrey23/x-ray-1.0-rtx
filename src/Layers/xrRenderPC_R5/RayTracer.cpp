#include "stdafx.h"
#include "RayTracer.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"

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

	D3D12_DESCRIPTOR_HEAP_DESC	heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 6, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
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

bool CRayTracer::AddBuffer(xr_vector<ComPtr<ID3D12Resource> >& buffers, const void* data, u32 size)
{
	ComPtr<ID3D12Resource>	buffer;
	if (!CreateBuffer(size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ, buffer))
		return			false;
	void*				mapped	= NULL;
	CHECK_RAYS			(buffer->Map(0, NULL, &mapped));
	CopyMemory			(mapped, data, size);
	buffer->Unmap		(0, NULL);
	buffers.push_back	(buffer);
	return				true;
}

void CRayTracer::AddVertices(const void* data, u32 size)
{
	if (m_device)		AddBuffer(m_vertices, data, size);
}

void CRayTracer::AddIndices(const void* data, u32 size)
{
	if (m_device)		AddBuffer(m_indices, data, size);
}

bool CRayTracer::BuildStructure(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, ComPtr<ID3D12Resource>& structure, ComPtr<ID3D12Resource>& scratch)
{
	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO	info = {};
	m_device->GetRaytracingAccelerationStructurePrebuildInfo	(&inputs, &info);
	if (!CreateBuffer(info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, structure))
		return			false;
	if (!CreateBuffer(info.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON, scratch))
		return			false;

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

void CRayTracer::Load()
{
	if (!m_device || m_vertices.empty() || m_indices.empty())
		return;
	CTimer				timer;
	timer.Start			();

	// every static mesh that has shadow geometry, in its full detail
	const u32			stride		= 3 * sizeof(float);
	u32					triangles	= 0;
	xr_vector<D3D12_RAYTRACING_GEOMETRY_DESC>	meshes;
	for (u32 i = 0; i < RImplementation.Visuals.size(); ++i) {
		const Fvisual*	visual		= dynamic_cast<const Fvisual*>(RImplementation.Visuals[i]);
		const IRender_Mesh*	fast	= visual ? visual->m_fast : NULL;
		if (!fast)
			continue;
		const u32		vb			= u32(std::find(RImplementation.xVB.begin(), RImplementation.xVB.end(), fast->p_rm_Vertices) - RImplementation.xVB.begin());
		const u32		ib			= u32(std::find(RImplementation.xIB.begin(), RImplementation.xIB.end(), fast->p_rm_Indices) - RImplementation.xIB.begin());
		if (vb >= m_vertices.size() || ib >= m_indices.size())
			continue;

		u32				first		= fast->iBase, count = fast->iCount;
		const FProgressive*	progressive	= dynamic_cast<const FProgressive*>(visual);
		if (progressive && progressive->xSWI) {
			first		+= progressive->xSWI->sw[0].offset;
			count		= progressive->xSWI->sw[0].num_tris * 3;
		}

		D3D12_RAYTRACING_GEOMETRY_DESC	mesh = {};
		mesh.Type		= D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
		mesh.Flags		= D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
		mesh.Triangles.IndexFormat	= DXGI_FORMAT_R16_UINT;
		mesh.Triangles.IndexCount	= count;
		mesh.Triangles.IndexBuffer	= m_indices[ib]->GetGPUVirtualAddress() + first * sizeof(u16);
		mesh.Triangles.VertexFormat	= DXGI_FORMAT_R32G32B32_FLOAT;
		mesh.Triangles.VertexCount	= fast->vCount;
		mesh.Triangles.VertexBuffer.StartAddress	= m_vertices[vb]->GetGPUVirtualAddress() + fast->vBase * stride;
		mesh.Triangles.VertexBuffer.StrideInBytes	= stride;
		meshes.push_back	(mesh);
		triangles		+= count / 3;
	}

	ComPtr<ID3D12Resource>	scratch[2], instances;
	bool				built		= !meshes.empty() && SUCCEEDED(m_allocators[0]->Reset()) && SUCCEEDED(m_list->Reset(m_allocators[0].Get(), NULL));
	if (built) {
		D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS	inputs = {};
		inputs.Type		= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
		inputs.Flags	= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
		inputs.DescsLayout	= D3D12_ELEMENTS_LAYOUT_ARRAY;
		inputs.NumDescs	= meshes.size();
		inputs.pGeometryDescs	= &meshes.front();
		built			= BuildStructure(inputs, m_level, scratch[0]);

		D3D12_RAYTRACING_INSTANCE_DESC*	instance	= NULL;
		built			= built
			&& CreateBuffer(sizeof(*instance), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ, instances)
			&& SUCCEEDED(instances->Map(0, NULL, (void**)&instance));
		if (built) {
			ZeroMemory	(instance, sizeof(*instance));
			instance->Transform[0][0]	= instance->Transform[1][1] = instance->Transform[2][2] = 1.f;
			instance->InstanceMask		= 0xff;
			instance->AccelerationStructure	= m_level->GetGPUVirtualAddress();
			instances->Unmap			(0, NULL);

			inputs.Type					= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
			inputs.NumDescs				= 1;
			inputs.InstanceDescs		= instances->GetGPUVirtualAddress();
			built		= BuildStructure(inputs, m_scene, scratch[1]);
		}
		built			= SUCCEEDED(m_list->Close()) && built;
		if (built) {
			ID3D12CommandList*	list	= m_list.Get();
			m_queue->ExecuteCommandLists	(1, &list);
			WaitIdle	();
		}
	}
	if (built)
		Msg				("* rays: %d meshes, %d triangles, %d MB, built in %d ms", meshes.size(), triangles, u32(m_level->GetDesc().Width >> 20), timer.GetElapsed_ms());
	else {
		Msg				("! rays: no scene for this level, the sun keeps its shadow map");
		m_scene.Reset	();
		m_level.Reset	();
	}

	// the structure holds its own copy of the triangles
	m_vertices.clear	();
	m_indices.clear		();
}

void CRayTracer::Unload()
{
	if (m_scene)
		WaitIdle		();
	m_scene.Reset		();
	m_level.Reset		();
	m_vertices.clear	();
	m_indices.clear		();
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
	m_list->SetComputeRootDescriptorTable		(2, m_descriptors->GetGPUDescriptorHandleForHeapStart());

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
