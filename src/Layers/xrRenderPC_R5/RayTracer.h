#pragma once

#include <d3d11_4.h>
#include <d3d12.h>
#include <wrl/client.h>

class ISpatial;
class Fvisual;
class CSkeletonX;
namespace DirectX { struct Image; }
class light;

// The shadows of the level and of the models in it, by ray tracing: from the sun and from the lamps.
// The renderer stays on DX11. This is a DX12 device beside it on the same GPU: the depth of the frame goes there through
// a shared texture, the shadows come back the same way, and a shared fence keeps the two in order.
class CRayTracer
{
public:
	enum ETime				{ TIME_SCENE, TIME_SUN, TIME_LIGHTS, TIME_BOUNCE, TIME_MIRROR, TIMES };

							CRayTracer			();

	void					Create				();
	void					Destroy				();

	// The level's geometry: the loader hands over the buffers of level.geom, then Load builds the scene of them.
	void					AddVertices			(const void* data, u32 size);
	void					AddIndices			(const void* data, u32 size);
	void					Load				();
	void					Unload				();

	// Traces the sun through the depth of the current frame into $user$ray_shadow: 1 is shadow.
	void					RenderSun			(const Fvector& direction);

	// The same for lamps, every one into its own layer of $user$ray_lights: light::vis.ray_ID. A lamp that gets none,
	// u16(-1), needs its shadow map.
	void					RenderLights		(const xr_vector<light*>& lights);

	// The light that comes from the sky and from what the sun and the lamps light, into $user$ray_bounce. Alpha 0: there is none.
	void					RenderBounce		();

	// What is seen in the surfaces that shine, into $user$ray_mirror. Alpha tells how much of it to take.
	void					RenderMirror		();

	// The models of the frame. Before the first rays the objects around are asked to draw themselves, and while it is
	// collecting, the renderer hands over what they draw instead of sorting it. ReleaseModels ends their frame.
	bool					IsCollecting		() const	{ return m_collecting; }
	void					AddModel			(dxRender_Visual* visual, const Fmatrix& transform);
	void					ReleaseModels		();

	// The rays cast the shadow of the sun in this frame, so the shadow map has to leave out every visual with m_bRayTraced.
	bool					IsSunEnabled		() const;
	// And of the lamps: of those that had a shadow map, or also of the spots that the level gives none.
	bool					IsLightsEnabled		() const;
	bool					IsAllLightsEnabled	() const;
	bool					IsBounceEnabled		() const;
	bool					IsMirrorEnabled		() const;

	// Milliseconds of the GPU for every frame, averaged over the last ones. A pass includes its filter.
	float					GetTime				(ETime of) const	{ return m_time[of]; }

private:
	template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

	enum					{ FRAMES = 3 };
	enum					{ PASS_SUN, PASS_SUN_MORE, PASS_LIGHT, PASS_LIGHT_MORE, PASS_FILTER, PASS_FILTER_SUN, PASS_FILTER_LIGHT,
							  PASS_BOUNCE, PASS_BOUNCE_GATHER, PASS_BOUNCE_FILTER, PASS_BOUNCE_FILTER_BACK, PASS_BOUNCE_SPREAD, PASS_MIRROR, PASS_MIRROR_GATHER, PASSES };
	// descriptors, one after another: of the passes, of the passes of the bounce for even and for odd frames, the transparency, the skies, the colours
	enum					{ VIEWS = 7, BOUNCE_VIEWS = 16, MAX_TEXTURES = 1024, MAX_SKIES = 64, MAX_COLORS = 2048 };
	enum					{ FIRST_TEXTURE = VIEWS + BOUNCE_VIEWS * 2, FIRST_SKY = FIRST_TEXTURE + MAX_TEXTURES,
							  FIRST_COLOR = FIRST_SKY + MAX_SKIES, DESCRIPTORS = FIRST_COLOR + MAX_COLORS };
	enum					{ MAX_LAMPS = 32, MAX_MODELS = 256 };	// that the bounce and the mirrors know of
	enum					{ MODEL = 0x800000 };	// InstanceID of the models, as in rays.hlsli: they have no line among the surfaces
	enum					{ MAX_LIGHTS = 16 };	// in a frame, the others keep their shadow maps
	enum					{ MAX_SPANS = 8 };		// of time measured in a frame

	struct SBuffer
	{
		ComPtr<ID3D12Resource>	resource;
		xr_vector<u8>			copy;
	};
	// What a mesh of the level is made of, and if it has holes, what tells them. As in rays.hlsli.
	struct SSurface
	{
		Fvector					albedo;
		u32						first_normal;
		u32						first_uv;
		u32						texture;
		float					uv_scale;
		u32						color;
	};
	struct SLoading;							// what is needed only while the scene is being built

	typedef xr_vector<ComPtr<ID3D12Resource> >	resources;

	// What the GPU may still be reading while the CPU prepares the next frame.
	struct SFrame
	{
		ComPtr<ID3D12CommandAllocator>	allocator;
		ComPtr<ID3D12Resource>	instances;
		ComPtr<ID3D12Resource>	bones;
		ComPtr<ID3D12Resource>	bounce;			// SBounce
		resources				temporary;
		u64						used;			// fence value after which it is free again
		ETime					spans	[MAX_SPANS];	// what was measured
		u32						span_count;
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
	struct SRays;								// params of the shaders
	struct SBounce;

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
	bool					CreateTexture		(const DirectX::Image* images, u32 count, u32 layers, resources& temporary, ComPtr<ID3D12Resource>& texture);
	bool					ReserveBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	bool					FillUpload			(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	bool					AddBuffer			(xr_vector<SBuffer>& buffers, const void* data, u32 size);
	bool					GetMesh				(const dxRender_Visual* visual, SLoading& loading, D3D12_RAYTRACING_GEOMETRY_DESC& mesh, SSurface& surface);
	u32						GetColor			(const dxRender_Visual* visual, resources& temporary);
	const SModel&			GetModel			(const Fvisual& visual, const CSkeletonX& skeleton);
	bool					LoadModel			(const Fvisual& visual, const CSkeletonX& skeleton, SModel& model);
	u32						GetTexture			(const shared_str& name, SLoading& loading);
	u32						GetSky				(const shared_str& name);
	void					GetLamps			(SBounce& bounce) const;
	bool					FillBounce			();
	bool					BuildScene			(SLoading& loading);
	bool					BuildStructure		(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS& inputs, resources& temporary, SStructure& structure);
	bool					BuildMeshes			(const D3D12_RAYTRACING_GEOMETRY_DESC* meshes, u32 count, resources& temporary, ComPtr<ID3D12Resource>& structure);
	bool					BuildModels			();
	void					CollectModels		(const Fvector* sun_direction);
	bool					BeginPass			(const Fvector* sun_direction);
	void					EndPass				();
	void					FillRays			(SRays& rays) const;
	void					Trace				(const SRays& rays, u32 pass, u32 last_filter);	// pass and the one after it
	void					DrawWater			();
	void					CopySurfaces		();
	void					BeginTime			(ETime of);
	void					EndTime				();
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
	ComPtr<ID3D12Resource>				m_between		[2];	// what the passes hand on to each other
	ComPtr<ID3D12Resource>				m_gathered		[2];	// the same for the bounce, of half the size
	ComPtr<ID3D12Resource>				m_history		[2];	// what the bounce brought up to the last frame and up to this one
	ComPtr<ID3D12Resource>				m_history_distance[2];
	ComPtr<ID3D12Resource>				m_seen;				// in the mirrors in this frame
	ComPtr<ID3D12Resource>				m_mirror_history[2];
	u32									m_bounce_frame;		// Device.dwFrame that the constants were filled for
	u32									m_history_frame;	// Device.dwFrame of the last one
	Fmatrix								m_history_view;		// Device.mFullTransform of that frame
	Fvector								m_history_eye;
	ComPtr<ID3D12QueryHeap>				m_times;
	ComPtr<ID3D12Resource>				m_times_read;
	float								m_time			[TIMES];

	// the scene
	xr_vector<SBuffer>					m_vertices;				// of level.geom, only until Load
	xr_vector<SBuffer>					m_indices;
	resources							m_structures;			// the solid level, the level with holes, every kind of tree
	xr_vector<D3D12_RAYTRACING_INSTANCE_DESC>	m_instances;	// where they stand, and after them the models of the frame
	u32									m_static_instances;
	SStructure							m_scene;				// built of the instances
	ComPtr<ID3D12Resource>				m_uvs;
	ComPtr<ID3D12Resource>				m_surfaces;
	ComPtr<ID3D12Resource>				m_normals;
	resources							m_textures;				// their transparency only
	resources							m_colors;				// the textures themselves, small
	xr_vector<Fvector>					m_albedos;				// and what they are on the average
	xr_map<shared_str, u32>				m_color_indices;
	xr_map<shared_str, u32>				m_sky_indices;
	resources							m_skies;
	xr_vector<dxRender_Visual*>			m_waters;
	ref_shader							m_water_shader;
	float								m_wetness;				// of the ground, from 0 to 1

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
	xr_vector<Fvector>					m_rigid_albedos;		// in the order of their instances
	xr_vector<Fvector>					m_bent_albedos;
	xr_vector<Fvector4>					m_bones;
	u32									m_bent_count;			// vertices
	bool								m_collecting;

	// shared with DX11
	ComPtr<ID3D12Fence>					m_fence;
	ComPtr<ID3D11Fence>					m_fence11;
	u64									m_fence_value;
	ComPtr<ID3D11DeviceContext4>		m_context11;
	ComPtr<ID3D12Resource>				m_depth;
	ComPtr<ID3D12Resource>				m_surface;				// normals and gloss
	ComPtr<ID3D12Resource>				m_water;
	ComPtr<ID3D12Resource>				m_shadow;
	ComPtr<ID3D12Resource>				m_lights;
	ComPtr<ID3D12Resource>				m_bounce;
	ComPtr<ID3D12Resource>				m_mirror;
	ComPtr<ID3D11UnorderedAccessView>	m_depth11;
	ComPtr<ID3D11UnorderedAccessView>	m_surface11;
	ComPtr<ID3D11RenderTargetView>		m_water11;
	ComPtr<ID3D11RenderTargetView>		m_shadow11;
	ComPtr<ID3D11RenderTargetView>		m_bounce11;
	ComPtr<ID3D11RenderTargetView>		m_mirror11;
	ComPtr<ID3D11ComputeShader>			m_copy_surfaces;
	ComPtr<ID3D11Buffer>				m_copy_params;
	ref_texture							m_shadow_texture;
	ref_texture							m_lights_texture;
	ref_texture							m_bounce_texture;
	ref_texture							m_mirror_texture;
	u32									m_width;
	u32									m_height;
	u32									m_frame;
	u32									m_scene_frame;		// Device.dwFrame that the scene was built for
	xr_vector<light*>					m_layers;			// which lamp has which layer in this frame
};
