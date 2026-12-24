#include "stdafx.h"
#include "../xrRenderPC_R4/r4_rendertarget.h"
#include "../../xrEngine/igame_persistent.h"

static Fvector4 GetColor(u32 color, float w)
{
	return				Fvector4().set(color_get_R(color) / 255.f, color_get_G(color) / 255.f, color_get_B(color) / 255.f, w);
}

// The end of the frame, by CPostProcess: from rt_Generic_0 to the screen. rt_Generic_1 is the mask of the distortion by now.
void CRenderTarget::phase_post(BOOL bDistort)
{
	CPostProcess::SParams	params	= {};
	params.threshold	= ps_r2_ls_bloom_threshold;

	Fvector3			dof;
	g_pGamePersistent->GetCurrentDof	(dof);
	params.focus.set	(dof.x, dof.y, dof.z, ps_r2_dof_sky);
	params.focus_kernel	= RImplementation.o.advancedpp && ps_r2_ls_flags.test(R2FLAG_DOF) ? ps_r2_dof_kernel_size : 0.f;

	// The rays bring as little light into a room as there really is: the eye gets used to the dark further than with R4. A day stays as
	// bright as it was.
	const float			usual	= ps_r2_ls_flags.test(R2FLAG_TONEMAP) ? ps_r2_tonemap_amount : 0.f;
	const float			amount	= usual > 0.f ? 1.f - (1.f - usual) / 1.8f : 0.f;
	const float			day		= .4f;
	f_luminance_adapt	= .9f*f_luminance_adapt + .1f*Device.fTimeDelta*ps_r2_tonemap_adaptation;
	clamp				(f_luminance_adapt, 0.f, 1.f);	// the frame after a loading takes seconds
	params.adaptation	= f_luminance_adapt;
	params.middle_gray	= (1.f + (ps_r2_tonemap_middlegray - 1.f)*usual) * (1.f - amount*(1.f - day)) / (1.f - usual*(1.f - day));
	params.adapts		= amount;
	params.low_luminance	= 1.f + (ps_r2_tonemap_low_lum - 1.f)*amount;

	const u32			noise_width		= RImplementation.Post.GetNoiseWidth();
	const u32			noise_height	= RImplementation.Post.GetNoiseHeight();
	Fvector2			n0, n1, r0, r1, l0, l1;
	u_calc_tc_duality_ss	(r0, r1, l0, l1);
	u_calc_tc_noise		(noise_width, noise_height, n0, n1);
	params.first_place.set	(r0.x, r0.y, r1.x - r0.x, r1.y - r0.y);
	params.second_place.set	(l0.x, l0.y, l1.x - l0.x, l1.y - l0.y);
	params.noise_place.set	(n0.x, n0.y, n1.x - n0.x, n1.y - n0.y);
	// as many pixels of the noise as fall into one of the frame
	params.noise_level	= _max(0.f, log2f(_max(params.noise_place.z * noise_width / Device.dwWidth, params.noise_place.w * noise_height / Device.dwHeight)));
	params.is_double	= param_duality_h > 0.001f || param_duality_v > 0.001f ? 1.f : 0.f;

	params.color		= GetColor(param_color_base, 1.f - clampr(param_noise, 0.f, 1.f));
	params.gray			= GetColor(param_color_gray, 1.f - clampr(param_gray, 0.f, 1.f));
	params.brightness.set	(param_color_add.x, param_color_add.y, param_color_add.z, 0.f);

	ID3D11Resource*		screen	= NULL;
	HW.pBaseRT->GetResource	(&screen);
	RImplementation.Post.Render	(params, rt_Generic_0->pSurface, bDistort ? rt_Generic_1->pSurface : NULL, rt_Position->pSurface, (ID3D11Texture2D*)screen);
	_RELEASE			(screen);
	u_setrt				(Device.dwWidth, Device.dwHeight, HW.pBaseRT, NULL, NULL, HW.pWindowZB);
}
