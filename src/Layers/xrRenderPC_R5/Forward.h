#pragma once

#include "HW12.h"
#include "../xrRender/FVF.h"

class dxRender_Visual;
namespace PS { class CParticleEffect; }

// What one can look through, drawn by HW12 over the lit scene: the water and all the particles. The renderer hands them over instead of
// sorting them. Glass, the rain and the marks on the walls are still drawn by DX11, before that.
class CForward
{
public:
	enum					{ WATER_CORNER = 32 };	// bytes, as in water.vs

							CForward			();

	void					Create				();
	void					Destroy				();

	// The textures of all the particles there are, or the first smoke would stop the game for a moment.
	void					Load				();
	// Water of the level: corners tells the vertices of its triangles, each of them has WATER_CORNER bytes.
	void					LoadWater			(dxRender_Visual* visual, const void* vertices, const u16* corners, u32 count);
	void					Unload				();

	// For this frame. False if it is nothing for HW12.
	bool					AddWater			(dxRender_Visual* visual, float distance);
	bool					AddParticles		(PS::CParticleEffect& effect, float distance);
	bool					HasDistortion		() const;

	// For the rays, before the scene is lit: the normal of the water with its waves, and how far it is from the eye.
	void					RenderWaves			(ID3D12Resource* waves, ID3D12Resource* depth);
	// Into the frame, and into the mask of the distortion if there is one. The list is open, and all that is shared lies in the common state.
	void					Render				(ID3D12Resource* image, ID3D12Resource* distortion, ID3D12Resource* position, ID3D12Resource* depth);

private:
	template <class T> using ComPtr = CHW12::ComPtr<T>;

	enum					{ PASS_OVER, PASS_ADD, PASS_ALPHA_ADD, PASS_DISTORT, PASS_WATER, PASS_WATER_DISTORT, PASS_WAVES, PASSES };
	enum					{ INPUTS = 5, VIEWS = INPUTS * 2 * CHW12::FRAMES, MAX_PICTURES = 512 };	// descriptors: of the frame, twice in each, and the textures

	struct SParams;
	struct SDraw;
	// One picture, or many that follow each other as in a film.
	struct STexture
	{
		u32						first;
		u32						count;
		u32						milliseconds;	// that each of them is shown
	};
	struct SWater
	{
		dxRender_Visual*		visual;
		shared_str				base;
		u32						first;
		u32						count;
		bool					is_soft;
		float					distance;
		u32						frame;			// Device.dwFrame that it was seen in
	};
	struct SSprites
	{
		shared_str				base;
		float					distance;
		u32						first;
		u32						count;
		u32						pass;			// PASSES if it only distorts
		bool					distorts;
		bool					is_strict;		// sorted by the distance, the others are drawn before all such ones
		u32						mode;			// as in forward.h
	};

	bool					CreatePasses		();
	const STexture&			LoadTexture			(const shared_str& name);
	u32						GetPicture			(const shared_str& name);	// the one to show now, u32(-1) if there is none
	static bool				FindShader			(const shared_str& name, SSprites& sprites);	// false if HW12 does not draw such ones
	bool					BeginDraw			(ID3D12Resource* depth, ID3D12Resource* position, ID3D12Resource* mirror, ID3D12Resource* smoke);
	void					Draw				(const SWater& water, u32 pass);
	void					Draw				(const SSprites& sprites, u32 pass);

	ComPtr<ID3D12RootSignature>			m_root;
	ComPtr<ID3D12PipelineState>			m_passes		[PASSES];
	ComPtr<ID3D12DescriptorHeap>		m_descriptors;
	u32									m_views;		// the next ones of the frame
	ComPtr<ID3D12Resource>				m_params		[CHW12::FRAMES];
	u32									m_params_frame;	// Device.dwFrame that they were filled for

	xr_map<shared_str, STexture>		m_textures;
	xr_vector<ComPtr<ID3D12Resource> >	m_pictures;

	xr_map<const dxRender_Visual*, u32>	m_water_indices;
	xr_vector<SWater>					m_waters;
	xr_vector<u8>						m_water_corners;
	ComPtr<ID3D12Resource>				m_water_buffer;

	xr_vector<SSprites>					m_sprites;		// of this frame
	xr_vector<FVF::LIT>					m_corners;
	ComPtr<ID3D12Resource>				m_corners_buffer[CHW12::FRAMES];
};
