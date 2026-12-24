#pragma once

#include "HW12.h"

// The end of the frame on HW12: out of the last ones it is made smooth and as big as the window, then come the glow of what is
// bright, the exposure, and the finished picture for the screen.
class CPostProcess
{
public:
	// params in post.h. CRenderTarget::phase_post knows what the game wants, the rest is filled here.
	struct SParams
	{
		Fvector2				size;
		float					threshold;
		float					has_distortion;
		Fvector4				weights	[4];
		Fvector4				focus;
		float					focus_kernel;
		float					adaptation;
		float					middle_gray;
		float					adapts;
		float					low_luminance;
		float					noise_level;
		float					is_double;
		float					sharpness;
		Fvector4				color;
		Fvector4				gray;
		Fvector4				brightness;
		Fvector4				noise_place;
		Fvector4				first_place;
		Fvector4				second_place;
		Fmatrix					unproject;
		Fmatrix					previous;
		Fvector					eye;
		u32						is_fresh;
		Fvector2				jitter;
		u32						is_smooth;
		u32						has_motion;
		Fvector					eye_previous;
		u32						has_air;
		Fvector2				window;
		Fvector2				unused2;
	};

							CPostProcess		();

	void					Create				();
	void					Destroy				();
	// The window has another size, or the scene.
	void					Reset				();

	// In every frame the scene is drawn shifted by another part of a pixel, and the frames together show what lies between the
	// pixels. Whatever is drawn while a CJitter lives is shifted, by the viewport: no matrix of the game knows of it.
	class CJitter
	{
	public:
							CJitter				();
							~CJitter			();
	};
	bool					IsSmoothEnabled		() const;
	float					GetMipBias			() const;	// which levels the textures of the scene are taken from
	Fvector2				GetJitter			() const;	// of this frame, in pixels
	// For who works on the pixels of the shifted scene: from them back to the way from the eye, and a projection that leads to them.
	// Places of the world are too coarse for that: beside a wall its pixels lie closer to each other than those can tell.
	Fmatrix					GetUnproject		() const;
	Fmatrix					GetJittered			(const Fmatrix& project) const;

	// The picture of the scene, and the same divided by HDR for the glow: the rays put it together there, common between the passes. As soon as DX11
	// has to draw into it, it goes to rt_Generic_0 and rt_Generic_1 and stays there for this frame.
	ID3D12Resource*			GetImage			() const	{ return m_image.Get(); }
	ID3D12Resource*			GetBright			() const	{ return m_bright.Get(); }
	void					TakeImage			()			{ m_image_frame = Device.dwFrame; }
	bool					HasImage			() const	{ return m_image_frame == Device.dwFrame; }
	void					LeaveImage			();

	// Takes what is bright in the frame before its texture becomes the mask of the distortion.
	void					CopyBright			(ID3D11Texture2D* bright);
	// The picture goes straight to the screen. The mask of the distortion is there only if DX11 has drawn something into it, HW12 adds its own.
	void					Render				(SParams& params, ID3D11Texture2D* image, ID3D11Texture2D* distortion, ID3D11Texture2D* position);

	ID3D12Resource*			GetExposure			() const	{ return m_exposure.Get(); }	// common between the passes, as all that is shared
	ID3D12Resource*			GetDistance			(u32 frame) const	{ return m_history_distance[frame % 2].Get(); }	// from the eye, in even frames and in odd ones
	u32						GetNoiseWidth		() const	{ return m_noise ? u32(m_noise->GetDesc().Width) : 1; }
	u32						GetNoiseHeight		() const	{ return m_noise ? m_noise->GetDesc().Height : 1; }

private:
	template <class T> using ComPtr = CHW12::ComPtr<T>;

	enum					{ PASS_AIR, PASS_SMOOTH, PASS_BRIGHT, PASS_BLUR, PASS_BLUR_DOWN, PASS_ADAPT, PASS_ADAPT_LAST, PASS_MIX, PASSES };
	enum					{ READ = 15, WRITTEN = 8, VIEWS = READ + WRITTEN };	// descriptors, as in ROOT of post.h, once for even frames and once for odd ones

	bool					CreatePasses		();
	bool					CreateTargets		();
	bool					LoadNoise			();
	void					CreateViews			();

	ComPtr<ID3D12RootSignature>			m_root;
	ComPtr<ID3D12PipelineState>			m_passes		[PASSES];
	ComPtr<ID3D12DescriptorHeap>		m_descriptors;
	ComPtr<ID3D12Resource>				m_params		[CHW12::FRAMES];
	ComPtr<ID3D12Resource>				m_noise;
	ComPtr<ID3D12Resource>				m_history		[2];	// the smooth picture of the last frame and of this one
	ComPtr<ID3D12Resource>				m_history_distance[2];	// and how far from the eye it all was
	u32									m_history_frame;	// Device.dwFrame of the last one
	Fmatrix								m_history_view;		// Device.mFullTransform of that frame
	Fvector								m_history_eye;
	ComPtr<ID3D12Resource>				m_depth;			// of CRayTracer
	ComPtr<ID3D12Resource>				m_motion;			// of CDeferred
	ComPtr<ID3D12Resource>				m_rough;			// the frame with the light in the air
	ComPtr<ID3D12Resource>				m_glow;
	ComPtr<ID3D12Resource>				m_glow_between;
	ComPtr<ID3D12Resource>				m_luminance;

	// shared with DX11
	ComPtr<ID3D12Resource>				m_image;
	u32									m_image_frame;		// Device.dwFrame of the last one that DX11 has not got
	ComPtr<ID3D12Resource>				m_bright;
	ComPtr<ID3D12Resource>				m_distortion;
	ComPtr<ID3D12Resource>				m_position;		// that of CDeferred, or if DX11 has drawn some of it, the shared one
	ComPtr<ID3D12Resource>				m_position_shared;
	ComPtr<ID3D12Resource>				m_exposure;
	ComPtr<ID3D12Resource>				m_finished;			// the screen of HW12
	ComPtr<ID3D11Texture2D>				m_image11;
	ComPtr<ID3D11Texture2D>				m_bright11;
	ComPtr<ID3D11Texture2D>				m_distortion11;
	ComPtr<ID3D11Texture2D>				m_position11;
	ComPtr<ID3D11Texture2D>				m_exposure11;
	ref_texture							m_exposure_texture;
};
