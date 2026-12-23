// EngineAPI.cpp: implementation of the CEngineAPI class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "EngineAPI.h"
#include "xrXRC.h"

extern xr_token* vid_quality_token;
extern u32 renderer_value;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

void __cdecl dummy		(void)	{
};
CEngineAPI::CEngineAPI	()
{
	hGame			= 0;
	hRender			= 0;
	hTuner			= 0;
	pCreate			= 0;
	pDestroy		= 0;
	tune_pause		= dummy	;
	tune_resume		= dummy	;
}

CEngineAPI::~CEngineAPI()
{
	// destroy quality token here
	if (vid_quality_token)
	{
		for( int i=0; vid_quality_token[i].name; i++ )
		{
			xr_free					(vid_quality_token[i].name);
		}
		xr_free						(vid_quality_token);
		vid_quality_token			= NULL;
	}
}
ENGINE_API int g_current_renderer = 0;

ENGINE_API bool is_enough_address_space_available()
{
	SYSTEM_INFO		system_info;

	GetSystemInfo(&system_info);

	return			(*(u32*)&system_info.lpMaximumApplicationAddress) > 0x90000000;
}


void CEngineAPI::Initialize(void)
{
	//////////////////////////////////////////////////////////////////////////
	// render: R4 is DX11, R5 is the same renderer with rays on DX12
	{
		g_current_renderer = renderer_value == 6 ? 5 : 4;
		LPCSTR			r_name	= g_current_renderer == 5 ? "xrRender_R5.dll" : "xrRender_R4.dll";
		Log				("Loading DLL:",	r_name);
		hRender			= LoadLibrary		(r_name);
		if (0==hRender)	R_CHK				(HRESULT_FROM_WIN32(GetLastError()));
		R_ASSERT2		(hRender,"Can't load the renderer DLL");
	}

	Device.ConnectToRender();

	// game
	{
		LPCSTR			g_name	= "xrGame.dll";
		Log				("Loading DLL:",g_name);
		hGame			= LoadLibrary	(g_name);
		if (0==hGame)	R_CHK			(HRESULT_FROM_WIN32(GetLastError()));
		R_ASSERT2		(hGame,"Game DLL raised exception during loading or there is no game DLL at all");
		pCreate			= (Factory_Create*)		GetProcAddress(hGame,"xrFactory_Create"		);	R_ASSERT(pCreate);
		pDestroy		= (Factory_Destroy*)	GetProcAddress(hGame,"xrFactory_Destroy"	);	R_ASSERT(pDestroy);
	}

	//////////////////////////////////////////////////////////////////////////
	// vTune
	tune_enabled		= FALSE;
	if (strstr(Core.Params,"-tune"))	{
		LPCSTR			g_name	= "vTuneAPI.dll";
		Log				("Loading DLL:",g_name);
		hTuner			= LoadLibrary	(g_name);
		if (0==hTuner)	R_CHK			(HRESULT_FROM_WIN32(GetLastError()));
		R_ASSERT2		(hTuner,"Intel vTune is not installed");
		tune_enabled	= TRUE;
		tune_pause		= (VTPause*)	GetProcAddress(hTuner,"VTPause"		);	R_ASSERT(tune_pause);
		tune_resume		= (VTResume*)	GetProcAddress(hTuner,"VTResume"	);	R_ASSERT(tune_resume);
	}
}

void CEngineAPI::Destroy	(void)
{
	if (hGame)				{ FreeLibrary(hGame);	hGame	= 0; }
	if (hRender)			{ FreeLibrary(hRender); hRender = 0; }
	pCreate					= 0;
	pDestroy				= 0;
	Engine.Event._destroy	();
	XRC.r_clear_compact		();
}

void CEngineAPI::CreateRendererList()
{
	if(vid_quality_token != NULL)		return;

	// the ids are the ones the "renderer" console command has always used: 5 is R4
	vid_quality_token						= xr_alloc<xr_token>(3);
	vid_quality_token[0].id					= 5;
	vid_quality_token[0].name				= xr_strdup("renderer_r4");
	vid_quality_token[1].id					= 6;
	vid_quality_token[1].name				= xr_strdup("renderer_r5");
	vid_quality_token[2].id					= -1;
	vid_quality_token[2].name				= NULL;
}
