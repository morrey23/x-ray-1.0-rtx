#pragma once

#include "HW12.h"
#include "Pictures.h"
#include "../xrRender/FVF.h"

class CTexture;

// What lies over the picture, drawn by HW12 straight into the screen: the menu, the indicators, the letters, the console, the loading screen.
// It is collected in the order that the game draws it in, until somebody needs the screen: the end of the frame, or DX11 for something of its own.
class CInterface
{
public:
	// SPRITES have four corners each, in the order of RCache.QuadIB.
	enum EKind				{ TRIANGLES, STRIP, LINES, LINE_STRIP, SPRITES };

							CInterface			();

	void					Create				();
	void					Destroy				();
	bool					IsEnabled			() const;

	// Into the target of RCache, over all that was added before. What HW12 cannot draw goes to DX11 from here.
	void					Add					(Shader* shader, const FVF::TL* corners, u32 count, EKind kind);
	// Something of the world that the game draws over the finished picture, tracers: what stands before it hides it. False if it is nothing for HW12.
	bool					Add					(Shader* shader, const Fmatrix& transform, const FVF::LIT* corners, u32 count, EKind kind);
	// The menu, that was added into the windows of CRenderTarget: the second one bends the first.
	void					AddMenu				();
	// Of all that is added from now on, as RCache.set_Scissor; NULL lets all of it through.
	void					SetScissor			(const Irect* rect);
	void					Render				();

	// What a shader of the interface draws, NULL if it draws only colours. It is loaded, so its size is known, and a film can be started.
	static CTexture*		GetTexture			(const Shader* shader);

private:
	template <class T> using ComPtr = CHW12::ComPtr<T>;

	enum ETarget			{ SCREEN, MENU, BEND, TARGETS };	// MENU and BEND in the place of rt_Window_0 and rt_Window_1
	enum					{ PASS_SET, PASS_OVER, PASS_ADD, PASS_ALPHA_ADD, PASS_MUL, PASS_MUL_2X, PASS_LINES, PASS_MENU, PASSES };
	// How it is drawn, as in interface.h.
	enum					{ LETTERS = 1, INVERTED = 2, FADED = 4, PLAIN = 8, FILM = 16, CLAMPED = 32, BENT = 64, DOUBLED = 128, FOURFOLD = 256, IN_WORLD = 512 };
	enum					{ WINDOWS = 2, FILMS = 16, FILM_VIEWS = CHW12::FRAMES + 1, FIRST_DEPTH = WINDOWS + FILMS * FILM_VIEWS, FIRST_PICTURE = FIRST_DEPTH + CHW12::FRAMES, MAX_PICTURES = 1024 };	// descriptors, in this order

	struct SDraw;
	struct SBatch
	{
		ETarget					target;
		u32						pass;
		u32						base;			// descriptor of the texture
		u32						mode;
		Irect					scissor;
		u32						first;			// corner
		u32						count;
	};
	// A film that DX11 would play in this texture.
	struct SFilm
	{
		ComPtr<ID3D12Resource>	picture;		// the last one
		u32						first;			// of its descriptors, the frames that the GPU is busy with still look at the last ones
		u32						shown;			// pictures so far
		u32						frame;			// Device.dwFrame that it was drawn in
	};

	static ETarget			FindTarget			();
	ID3D12Resource*			GetTarget			(ETarget target) const;
	bool					FindLook			(const Shader* shader, bool is_lines, SBatch& batch);	// false if HW12 cannot draw it
	u32						GetFilm				(CTexture& texture);		// the picture to show now, u32(-1) if there is none yet
	bool					CreateWindows		();
	void					AddCorners			(const FVF::TL* corners, u32 count, EKind kind);
	void					AddBatch			(SBatch& batch, u32 first);						// with the corners from there on
	void					DrawRest			(Shader* shader, u32 first, bool is_lines);		// by DX11, and takes the corners back from there on
	void					Draw				(const SBatch& batch, ID3D12Resource* depth);

	ComPtr<ID3D12RootSignature>			m_root;
	ComPtr<ID3D12PipelineState>			m_passes		[PASSES];
	ComPtr<ID3D12DescriptorHeap>		m_descriptors;
	CPictures							m_pictures;
	xr_map<const CTexture*, SFilm>		m_films;
	ComPtr<ID3D12Resource>				m_windows		[WINDOWS];	// MENU and BEND

	Irect								m_scissor;
	xr_vector<SBatch>					m_batches;
	xr_vector<FVF::TL>					m_corners;		// triangles, and pairs of the lines
	ref_geom							m_geom;			// of what is left to DX11
	xr_vector<shared_str>				m_unknown;		// shaders that the log knows of
};
