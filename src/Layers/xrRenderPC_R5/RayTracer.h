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

	// The level's geometry: the loader hands over the buffers, of level.geom and of the alternative, simpler level.geomx,
	// then Load builds the scene of them.
	void					AddVertices			(const void* data, u32 size, BOOL alternative);
	void					AddIndices			(const void* data, u32 size, BOOL alternative);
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
	enum					{ VIEWS = 6 };		// descriptors of the passes, the textures of the scene follow them
	enum					{ MAX_TEXTURES = 1024 };

	struct SBuffer
	{
		ComPtr<ID3D12Resource>	resource;
		xr_vector<u8>			copy;
	};
	// A mesh with holes: where its triangles have their texture coordinates and which texture tells a hole. As in rays.hlsli.
	struct SCutout
	{
		u32						first_uv;
		u32						texture;
		float					uv_scale;
		u32						unused;
	};
	struct SLoading;							// what is needed only while the scene is being built

	bool					CreateDevice		();
	bool					CreateTargets		();
	bool					CreateBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ComPtr<ID3D12Resource>& buffer);
	bool					CreateUpload		(const void* data, u64 size, ComPtr<ID3D12Resource>& buffer);
	bool					AddBuffer			(xr_vector<SBuffer>& buffers, const void* data, u32 size);
	bool					GetMesh				(const dxRender_Visual* visual, SLoading& loading, D3D12_RAYTRACING_GEOMETRY_DESC& mesh, SCutout& cutout);
	u32						GetTexture			(const shared_str& name, SLoading& loading);
	bool					BuildScene			(SLoading& loading);
	bool					BuildStructure		(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, SLoading& loading, ComPtr<ID3D12Resource>& structure);
	bool					BuildMeshes			(const D3D12_RAYTRACING_GEOMETRY_DESC* meshes, u32 count, SLoading& loading);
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
	xr_vector<SBuffer>					m_vertices		[2];	// of level.geom and level.geomx, only until Load
	xr_vector<SBuffer>					m_indices		[2];
	xr_vector<ComPtr<ID3D12Resource> >	m_structures;			// the solid level, the level with holes, every kind of tree
	ComPtr<ID3D12Resource>				m_scene;				// where they stand
	ComPtr<ID3D12Resource>				m_uvs;
	ComPtr<ID3D12Resource>				m_cutouts;
	xr_vector<ComPtr<ID3D12Resource> >	m_textures;				// their transparency only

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
