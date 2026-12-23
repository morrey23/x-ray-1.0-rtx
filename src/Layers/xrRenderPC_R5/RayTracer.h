#pragma once

#include <d3d11_4.h>
#include <d3d12.h>
#include <wrl/client.h>

class ISpatial;
class Fvisual;
class CSkeletonX;

// The sun's shadow of the level and of the models in it, by ray tracing.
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

	// The models of the frame. Render asks the objects around to draw themselves, and while it is collecting, the renderer
	// hands over what they draw instead of sorting it. ReleaseModels ends their frame, when the shadow maps are done.
	bool					IsCollecting		() const	{ return m_collecting; }
	void					AddModel			(dxRender_Visual* visual, const Fmatrix& transform);
	void					ReleaseModels		();

	// The rays cast shadows in this frame, so the shadow map has to leave out every visual with m_bRayTraced.
	bool					IsEnabled			() const;

	// Milliseconds the GPU spends on the models, the rays and their filter, averaged over the last frames.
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

	typedef xr_vector<ComPtr<ID3D12Resource> >	resources;

	// What the GPU may still be reading while the CPU prepares the next frame.
	struct SFrame
	{
		ComPtr<ID3D12CommandAllocator>	allocator;
		ComPtr<ID3D12Resource>	instances;
		ComPtr<ID3D12Resource>	bones;
		resources				temporary;
		u64						used;			// fence value after which it is free again
	};
	// What is built anew in every frame keeps its buffers.
	struct SStructure
	{
		ComPtr<ID3D12Resource>	resource;
		ComPtr<ID3D12Resource>	scratch;
	};
	// As in skinning.hlsl.
	struct SVertex
	{
		Fvector					position;
		u32						bones;			// four numbers of a byte
		u32						weights;		// of the first three bones, the last one takes what is left
	};
	// A mesh of a model, one for all of its copies in the level.
	struct SModel
	{
		ComPtr<ID3DVertexBuffer>	key;		// held, or another mesh could get its address
		ComPtr<ID3D12Resource>	vertices;
		ComPtr<ID3D12Resource>	indices;
		ComPtr<ID3D12Resource>	structure;		// only if it hangs on a single bone and never bends
		u32						vertex_count;
		u32						index_count;	// 0 if the rays cannot take it
	};
	struct SBentModel
	{
		const SModel*			model;
		u32						first_bone;
		u32						first_vertex;
	};

	bool					CreateDevice		();
	bool					CreateTargets		();
	bool					CreateBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ComPtr<ID3D12Resource>& buffer);
	bool					CreateUpload		(const void* data, u64 size, ComPtr<ID3D12Resource>& buffer);
	bool					CreateCopy			(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	bool					ReserveBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	bool					FillUpload			(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	bool					AddBuffer			(xr_vector<SBuffer>& buffers, const void* data, u32 size);
	bool					GetMesh				(const dxRender_Visual* visual, SLoading& loading, D3D12_RAYTRACING_GEOMETRY_DESC& mesh, SCutout& cutout);
	const SModel&			GetModel			(const Fvisual& visual, const CSkeletonX& skeleton);
	bool					LoadModel			(const Fvisual& visual, const CSkeletonX& skeleton, SModel& model);
	u32						GetTexture			(const shared_str& name, SLoading& loading);
	bool					BuildScene			(SLoading& loading);
	bool					BuildStructure		(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, resources& temporary, SStructure& structure);
	bool					BuildMeshes			(const D3D12_RAYTRACING_GEOMETRY_DESC* meshes, u32 count, resources& temporary, ComPtr<ID3D12Resource>& structure);
	bool					BuildModels			();
	void					CollectModels		(const Fvector& sun_direction);
	void					CopyDepth			();
	void					ReadTime			(u32 frame);
	void					WaitIdle			();

	// DX12
	ComPtr<ID3D12Device5>				m_device;
	ComPtr<ID3D12CommandQueue>			m_queue;
	SFrame								m_frames		[FRAMES];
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
	resources							m_structures;			// the solid level, the level with holes, every kind of tree
	xr_vector<D3D12_RAYTRACING_INSTANCE_DESC>	m_instances;	// where they stand, and after them the models of the frame
	u32									m_static_instances;
	SStructure							m_scene;				// built of the instances
	ComPtr<ID3D12Resource>				m_uvs;
	ComPtr<ID3D12Resource>				m_cutouts;
	resources							m_textures;				// their transparency only

	// the models
	xr_map<ID3DVertexBuffer*, SModel>	m_models;
	ComPtr<ID3D12RootSignature>			m_skinning_root;
	ComPtr<ID3D12PipelineState>			m_skinning;
	ComPtr<ID3D12Resource>				m_bent_vertices;
	SStructure							m_bent_structure;		// all the bent models at once, where they stand
	// of this frame
	xr_vector<ISpatial*>				m_objects;
	xr_vector<dxRender_Visual*>			m_taken;
	xr_vector<SBentModel>				m_bent;
	xr_vector<Fvector4>					m_bones;
	u32									m_bent_count;			// vertices
	bool								m_collecting;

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
