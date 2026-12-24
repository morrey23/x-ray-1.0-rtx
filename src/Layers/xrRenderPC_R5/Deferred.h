#pragma once

#include "HW12.h"
#include "../xrRender/DetailManager.h"

class dxRender_Visual;
class FTreeVisual;
struct FSlideWindowItem;

// What the light falls on, drawn by HW12 before it: CForward draws what comes after. Up to now that is the level itself with its
// trees and its grass; the rest DX11 draws on top, so it is handed the depth as well.
class CDeferred
{
public:
							CDeferred			();

	void					Create				();
	void					Destroy				();
	void					Reset				();		// before the size of the scene changes

	// The geometry of a level as its file has it, in the order of RImplementation.nVB and nIB.
	void					AddVertices			(const void* data, u32 size);
	void					AddIndices			(const void* data, u32 size);
	// The meshes of RImplementation.Visuals with all their textures.
	void					Load				();
	void					Unload				();

	// For this frame. False if it is nothing for HW12. The area is that on the screen, as CalcSSA has it.
	bool					AddMesh				(const dxRender_Visual* visual, float area, bool is_near);
	// Into the buffers of DX11 that are set.
	void					Render				();

private:
	template <class T> using ComPtr = CHW12::ComPtr<T>;

	enum					{ PASS_SOLID, PASS_GROUND, PASS_TREE, PASS_HOLES, PASS_TREE_HOLES, PASS_GRASS, PASSES };
	enum					{ MAX_PICTURES = 2048 };

	struct SParams;
	struct STree;
	struct STufts;
	struct SBlade;
	// How a mesh is drawn, draw in deferred.h.
	struct SDraw
	{
		u32						first;
		u32						stride;
		u32						place_offset;
		u32						light_offset;
		u32						base;
		u32						bump;
		u32						bump_rest;
		u32						detail;
		u32						detail_bump;
		u32						detail_bump_rest;
		u32						light_map;
		u32						mode;
		float					material;
		float					detail_scale;
		Fvector2				heights;		// the lowest and the highest that there are in bump_rest
		u32						grounds	[4];
		u32						ground_bumps[4];
	};
	struct SLook
	{
		SDraw					draw;
		u32						pass;			// PASSES if HW12 does not know such a shader
	};
	struct SMesh
	{
		SLook					looks	[2];	// from near and from afar
		u32						vb;
		u32						ib;
		u32						first;			// index
		u32						count;
		const FSlideWindowItem*	details;
		const FTreeVisual*		tree;			// NULL if it is none
	};
	struct SGrass								// a kind of it, as CDetailManager::objects has them
	{
		SLook					look;
		u32						first;			// index
		u32						count;
	};
	struct SBatch
	{
		const SMesh*			mesh;
		const SLook*			look;
		float					area;
		u32						first;
		u32						count;
	};

	bool					CreateTargets		();
	u32						LoadTexture			(const shared_str& name);		// u32(-1) if there is none
	const Fvector2&			GetHeights			(const shared_str& name);		// SDraw::heights
	void					LoadMesh			(const dxRender_Visual* visual);
	void					LoadGrass			();
	bool					FindLook			(const ShaderElement* element, SLook& look);
	bool					Draw				();
	void					DrawGrass			();
	void					Fill				();

	ComPtr<ID3D12RootSignature>			m_root;
	ComPtr<ID3D12PipelineState>			m_passes		[PASSES];
	ComPtr<ID3D12DescriptorHeap>		m_descriptors;
	ComPtr<ID3D12Resource>				m_params		[CHW12::FRAMES];

	ComPtr<ID3D11Texture2D>				m_position11;
	ComPtr<ID3D11Texture2D>				m_color11;
	ComPtr<ID3D11Texture2D>				m_depth11;
	ComPtr<ID3D12Resource>				m_position;
	ComPtr<ID3D12Resource>				m_color;
	ComPtr<ID3D12Resource>				m_depth;		// as DX11 is told of it
	ComPtr<ID3D12Resource>				m_depth_buffer;
	ref_texture							m_position_texture;
	ref_texture							m_color_texture;
	ref_texture							m_depth_texture;
	ref_shader							m_fill;
	ref_geom							m_quad;
	u32									m_width;
	u32									m_height;

	xr_vector<ComPtr<ID3D12Resource> >	m_vertices;		// the last ones are those of the grass, if there is any
	xr_vector<ComPtr<ID3D12Resource> >	m_indices;
	xr_map<shared_str, u32>				m_textures;
	xr_vector<ComPtr<ID3D12Resource> >	m_pictures;
	xr_map<shared_str, Fvector2>		m_heights;
	u64									m_loading;		// bytes that wait for the GPU to take them over
	xr_map<const dxRender_Visual*, SMesh>	m_meshes;
	xr_vector<SBatch>					m_batches;		// of this frame
	xr_vector<SGrass>					m_grass;
	xr_vector<CDetailManager::STuft>	m_tufts;		// of this frame
	ComPtr<ID3D12Resource>				m_tufts_upload	[CHW12::FRAMES];
};
