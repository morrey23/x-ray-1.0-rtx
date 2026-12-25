#include "stdafx.h"
#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/environment.h"
#include "../../xrEngine/xr_efflensflare.h"
#include "../../xrEngine/customhud.h"

void CRender::render_menu	()
{
	PIX_EVENT(render_menu);
	Interface.SetTarget				(CInterface::MENU);
	g_pGamePersistent->OnRenderPPUI_main();
	Interface.SetTarget				(CInterface::BEND);
	g_pGamePersistent->OnRenderPPUI_PP	();
	Interface.AddMenu				();
}

extern u32 g_r;
void CRender::Render		()
{
	PIX_EVENT(CRender_Render);

	g_r						= 1;

	if (g_pGamePersistent && g_pGamePersistent->OnRenderPPUI_query())	{
		render_menu			();
		return;
	}

	IMainMenu*	pMainMenu	= g_pGamePersistent?g_pGamePersistent->m_pMainMenu:0;
	if (!(g_pGameLevel && g_hud) || (pMainMenu && pMainMenu->CanSkipSceneRendering()))
		return;

	if (m_bFirstFrameAfterReset)	{
		m_bFirstFrameAfterReset	= false;
		return;
	}

	CEnvironment&	environment	= g_pGamePersistent->Environment();

	// HOM
	ViewBase.CreateFromMatrix					(Device.mFullTransform, FRUSTUM_P_LRTB + FRUSTUM_P_FAR);
	View										= 0;
	if (!ps_r2_ls_flags.test(R2FLAG_EXP_MT_CALC))	{
		HOM.Enable									();
		HOM.Render									(ViewBase);
	}

	// Sync point
	Device.Statistic->RenderDUMP_Wait_S.Begin	();
	HW12.WaitFrame								();
	Device.Statistic->RenderDUMP_Wait_S.End		();

	// What is seen: r_dsgraph_insert_dynamic and _static hand it over to CDeferred and CForward
	HW12.SetHostPart							(CHW12::TIME_CULLING);
	Device.Statistic->RenderCALC.Begin			();
	r_pmask										(true,true);
	phase										= PHASE_NORMAL;
	render_main									(Device.mFullTransform,true);
	Device.Statistic->RenderCALC.End			();

	//******* What the light falls on: CDeferred
	HW12.SetHostPart							(CHW12::TIME_COLLECT);
	environment.RenderWind						();
	g_r											= 0;
	if (Wallmarks)								Wallmarks->Render	();
	if (g_hud->RenderActiveItemUIQuery())		g_hud->RenderActiveItemUI	();
	HW12.SetHostPart							(CHW12::TIME_DEFERRED);
	Deferred.BeginRender						();

	//******* While a thread draws that, the scene of the rays is built here
	HW12.SetHostPart							(CHW12::TIME_RAYS);
	const light&	sun							= *(light*)Lights.sun_adapted._get();
	const bool		has_sun						= ps_r2_ls_flags.test(R2FLAG_SUN) && !o.sunstatic && sun.color.r+sun.color.g+sun.color.b>EPS;
	Rays.BuildModels							(has_sun ? &sun.direction : NULL);
	HOM.Disable									();
	HW12.SetHostPart							(CHW12::TIME_DEFERRED);
	Deferred.EndRender							();

	//******* The light: CRayTracer
	HW12.SetHostPart							(CHW12::TIME_RAYS);
	if (has_sun)								Rays.RenderSun	(sun.direction);
	Rays.RenderLamps							();
	Rays.RenderBounce							();
	Rays.RenderMirror							();
	Rays.RenderAir								();
	Rays.RenderSmoke							();
	Rays.ReleaseModels							();
	Rays.Combine								();

	//******* What comes after it: CForward, and the end of the frame
	HW12.SetHostPart							(CHW12::TIME_FORWARD);
	render_forward								();
	HW12.SetHostPart							(CHW12::TIME_POST);
	Target->phase_post							();
	HW12.SetHostPart							(CHW12::TIME_HUD);		// the game draws it from here on, until End
}

void CRender::render_forward				()
{
	CEnvironment&	environment				= g_pGamePersistent->Environment();
	environment.eff_LensFlare->Render		(TRUE,FALSE,FALSE);		// the sun
	PortalTraverser.fade_render				();						// faded-portals
	environment.RenderLast					();						// rain/thunder-bolts
	environment.RenderFlares				();
}
