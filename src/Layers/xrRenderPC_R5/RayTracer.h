#pragma once

#include <d3d11_4.h>
#include <d3d12.h>
#include <wrl/client.h>

// The sun's shadow of the static level, by ray tracing.
// The renderer stays on DX11. This is a DX12 device beside it on the same GPU: the depth of the frame goes there through
// a shared texture, the shadow comes back the same way, and a shared fence keeps the two in order.
class CRayTracer
{
public:
							CRayTracer			();

	void					Create				();
	void					Destroy				();

	// The level's shadow geometry (level.geomx): the loader hands over the buffers, then Load builds the scene of them.
	void					AddVertices			(const void* data, u32 size);
	void					AddIndices			(const void* data, u32 size);
	void					Load				();
	void					Unload				();

	// Traces the sun through the depth of the current frame into $user$ray_shadow: 1 is shadow.
	void					Render				(const Fvector& sun_direction);

	// The rays cast the shadow of the static level in this frame, so the shadow map has to leave it out.
	bool					IsEnabled			() const;

	// Milliseconds the GPU spends on the rays and their filter, averaged over the last frames.
	float					GetTime				() const	{ return m_time; }

private:
	template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

	enum					{ FRAMES = 3 };
	enum					{ PASSES = 3 };		// the rays, then the filter twice

	bool					CreateDevice		();
	bool					CreateTargets		();
	bool					CreateBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ComPtr<ID3D12Resource>& buffer);
	bool					AddBuffer			(xr_vector<ComPtr<ID3D12Resource> >& buffers, const void* data, u32 size);
	bool					BuildStructure		(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, ComPtr<ID3D12Resource>& structure, ComPtr<ID3D12Resource>& scratch);
	void					CopyDepth			();
	void					ReadTime			(u32 frame);
	void					WaitIdle			();

	// DX12
	ComPtr<ID3D12Device5>				m_device;
	ComPtr<ID3D12CommandQueue>			m_queue;
	ComPtr<ID3D12CommandAllocator>		m_allocators	[FRAMES];
	u64									m_allocators_used[FRAMES];	// fence value after which it is free again
	ComPtr<ID3D12GraphicsCommandList4>	m_list;
	ComPtr<ID3D12DescriptorHeap>		m_descriptors;
	ComPtr<ID3D12RootSignature>			m_root;
	ComPtr<ID3D12PipelineState>			m_passes		[PASSES];
	ComPtr<ID3D12Resource>				m_raw;			// what the rays found
	ComPtr<ID3D12Resource>				m_smooth;		// the same after the first pass of the filter
	ComPtr<ID3D12QueryHeap>				m_times;
	ComPtr<ID3D12Resource>				m_times_read;
	float								m_time;

	// the scene
	xr_vector<ComPtr<ID3D12Resource> >	m_vertices;
	xr_vector<ComPtr<ID3D12Resource> >	m_indices;
	ComPtr<ID3D12Resource>				m_level;
	ComPtr<ID3D12Resource>				m_scene;

	// shared with DX11
	ComPtr<ID3D12Fence>					m_fence;
	ComPtr<ID3D11Fence>					m_fence11;
	u64									m_fence_value;
	ComPtr<ID3D11DeviceContext4>		m_context11;
	ComPtr<ID3D12Resource>				m_depth;
	ComPtr<ID3D12Resource>				m_shadow;
	ComPtr<ID3D11UnorderedAccessView>	m_depth11;
	ComPtr<ID3D11RenderTargetView>		m_shadow11;
	ComPtr<ID3D11ComputeShader>			m_copy_depth;
	ref_texture							m_shadow_texture;
	u32									m_width;
	u32									m_height;
	u32									m_frame;
};
