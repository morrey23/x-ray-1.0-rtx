#pragma once

#include "HW12.h"
#include "../xrRender/DetailManager.h"

class dxRender_Visual;
class FTreeVisual;
class FLOD;
struct FSlideWindowItem;
struct SModelTriangles;

// What the light falls on, drawn by HW12 before it: CForward draws what comes after. Up to now that is the level itself with its
// trees and its grass, what flies in the wind, who lives there, what the player holds, and the marks on all of that; the rest DX11 draws on top, so it is handed the depth as well.
class CDeferred
{
public:
							CDeferred			();

	void					Create				();
	void					Destroy				();
	void					Reset				();		// before the size of the scene changes

	// The geometry of a level as its file has it, and in that order.
	void					AddVertices			(const void* data, u32 size);
	void					AddIndices			(const void* data, u32 size);
	// The rays build their scene of it. NULL if it could not be loaded.
	ID3D12Resource*			GetVertices			(u32 vb) const	{ return m_vertices[vb].Get(); }
	ID3D12Resource*			GetIndices			(u32 ib) const	{ return m_indices[ib].Get(); }
	// The meshes of RImplementation.Visuals with all their textures.
	void					Load				();
	void					Unload				();
	bool					IsEnabled			() const;		// or all of it is left to DX11
	// DX11 has to draw something of this frame on top.
	void					LeaveRest			()			{ m_has_rest = true; }
	// Nothing was left in this frame, and the rays light all of it: who works on its surfaces takes them from here. Between the passes they
	// lie in the common state.
	bool					IsComplete			() const;
	ID3D12Resource*			GetPosition			() const	{ return m_position.Get(); }	// as $user$position
	ID3D12Resource*			GetColor			() const	{ return m_color.Get(); }		// as $user$albedo
	ID3D12Resource*			GetDepth			() const	{ return m_depth.Get(); }
	ID3D12Resource*			GetShine			() const	{ return m_shine.Get(); }		// how much shines by itself, one number

	// For this frame. False if it is nothing for HW12. The area is that on the screen, as CalcSSA has it.
	bool					AddMesh				(const dxRender_Visual* visual, float area, bool is_near);
	// For CRender::val_pObject.
	bool					AddModel			(const dxRender_Visual* visual, const Fmatrix& transform, float area, ShaderElement* element, bool in_hands);
	// A tree that is so far away that a picture of it will do: ssa as FLOD::GetCorners wants it.
	bool					AddLod				(const FLOD& lod, float ssa);
	// What the game builds anew in every frame, as CForward::AddSprites. The colour carries the normal, and in alpha how much of the sky is seen.
	bool					AddSprites			(const ref_shader& shader, const FVF::LIT* corners, u32 count);
	// Holes of bullets and blood, triangles with their age in the colour. Those on a body are seen from both sides.
	bool					AddMarks			(const ref_shader& shader, const FVF::LIT* corners, u32 count, bool on_body);
	// The picture on the screen of a detector in the hands, triangles.
	bool					AddScreen			(Shader* shader, const Fmatrix& transform, const FVF::LIT* corners, u32 count);
	// Into the buffers of DX11 that are set.
	void					Render				();
	// Where what moves by itself was in the last frame: motion in deferred.ps. A thing for compute shaders to read between the passes.
	bool					HasMotion			() const;
	ID3D12Resource*			GetMotion			() const	{ return m_motion.Get(); }

private:
	template <class T> using ComPtr = CHW12::ComPtr<T>;

	enum					{ PASS_SOLID, PASS_GROUND, PASS_MODEL, PASS_TREE, PASS_HOLES, PASS_MODEL_HOLES, PASS_TREE_HOLES, PASS_GRASS, PASS_LOD, PASS_SPRITES,
							  PASS_LEVEL_MARK, PASS_LEVEL_MARK_OVER, PASS_MARK, PASS_BLOOD, PASS_BODY_MARK, PASS_BODY_BLOOD, PASS_SCREEN, PASS_SHINE, PASS_MODEL_SHINE, PASSES };
	enum					{ VIEW_WORLD, VIEW_HANDS, VIEW_MARKS, VIEWS };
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
		float					shine;			// by itself, 0 for most things
	};
	struct SGrass								// a kind of it, as CDetailManager::objects has them
	{
		SLook					look;
		u32						first;			// index
		u32						count;
	};
	// A mesh of a model, one for all of its copies in the level.
	struct SModel
	{
		ComPtr<ID3D12Resource>	vertices;
		ComPtr<ID3D12Resource>	indices;		// NULL if it could not be loaded
	};
	struct SElement
	{
		ref_selement			held;			// as above
		SLook					look;
	};
	// Where a model stands, body in deferred.h.
	struct SBody
	{
		Fvector					sky;			// how much of it comes from the sides of the world that the axes point to,
		u32						first_bone;
		Fvector					sky_back;		// and from the others
		u32						first_bone_before;	// of the last frame; the same ones if it was not seen there
	};
	struct SMarks
	{
		const SLook*			look;
		u32						pass;
		u32						first;			// byte of m_mark_corners
		u32						count;
	};
	// What the next frame has to know of this one.
	struct SFrame
	{
		Fmatrix					view_project	[2];	// without the shift; SetView
		Fvector					eye;
		xr_vector<Fvector4>		bones;
		xr_map<const dxRender_Visual*, u32>	places;	// the first bone of each
	};
	struct SBatch
	{
		const SLook*			look;
		ID3D12Resource*			vertices;
		ID3D12Resource*			indices;
		float					area;
		u32						first;
		u32						count;
		const FTreeVisual*		tree;			// NULL if it is none
		u32						body;			// of m_bodies, for a model
		bool					in_hands;
		float					shine;
	};
	// Four corners each, all of them lie in m_quad_corners.
	struct SQuads
	{
		const SLook*			look;
		u32						first;			// byte
		u32						count;
	};

	bool					CreateTargets		();
	u32						LoadTexture			(const shared_str& name);		// u32(-1) if there is none
	const Fvector2&			GetHeights			(const shared_str& name);		// SDraw::heights
	void					LoadMesh			(const dxRender_Visual* visual);
	void					LoadGrass			();
	bool					LoadModel			(const SModelTriangles& triangles, SModel& model);
	bool					CreateIndices		(const void* data, u32 size, ComPtr<ID3D12Resource>& buffer);
	bool					FindLook			(const ShaderElement* element, SLook& look);
	static float			GetShine			(const dxRender_Visual* visual, const ShaderElement* element);
	const SLook&			GetLook				(ShaderElement* element);		// loaded when it is seen for the first time
	void					AddQuads			(const SLook& look, const void* corners, u32 count);
	// The detail that is enough for so large an area: calcLOD, and FProgressive::Render or CSkeletonX_PM::Render.
	static void				SetDetail			(const FSlideWindowItem* details, SBatch& batch);
	bool					Draw				();
	void					SetView				(ID3D12Resource* params, u32 view);
	void					DrawGrass			();
	void					DrawQuads			();
	void					DrawMarks			(ID3D12Resource* params);
	void					DrawShine			(ID3D12Resource* params);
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
	ComPtr<ID3D12Resource>				m_motion;
	u32									m_motion_frame;	// Device.dwFrame of the last one
	ComPtr<ID3D12Resource>				m_shine;
	bool								m_has_rest;		// LeaveRest
	u32									m_complete_frame;	// Device.dwFrame of the last one that had none
	ref_texture							m_position_texture;
	ref_texture							m_color_texture;
	ref_texture							m_depth_texture;
	ref_shader							m_fill;
	ref_shader							m_fill_depth;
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
	xr_map<u32, SModel>					m_models;		// by SModelTriangles::key
	xr_map<const ShaderElement*, SElement>	m_elements;
	xr_vector<SBatch>					m_batches;		// of this frame
	xr_vector<SBody>					m_bodies;		// of this frame
	SFrame								m_now;
	SFrame								m_before;
	ComPtr<ID3D12Resource>				m_bones_upload	[CHW12::FRAMES];
	xr_vector<SGrass>					m_grass;
	xr_vector<CDetailManager::STuft>	m_tufts;		// of this frame
	ComPtr<ID3D12Resource>				m_tufts_upload	[CHW12::FRAMES];
	xr_vector<SQuads>					m_quads;		// of this frame
	xr_vector<u8>						m_quad_corners;
	ComPtr<ID3D12Resource>				m_quads_upload	[CHW12::FRAMES];
	xr_vector<SBatch>					m_level_marks;	// of this frame
	xr_vector<SMarks>					m_marks;		// of this frame
	xr_vector<FVF::LIT>					m_mark_corners;
	ComPtr<ID3D12Resource>				m_marks_upload	[CHW12::FRAMES];
};
