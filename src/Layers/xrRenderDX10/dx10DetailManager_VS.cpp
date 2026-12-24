#include "stdafx.h"
#include "../xrRender/DetailManager.h"

#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/environment.h"
#include "../../xrEngine/wind.h"

#include "../xrRenderDX10/dx10BufferUtils.h"

const int			quant	= 16384;
const int			c_hdr	= 10;
const int			c_size	= 4;

static D3DVERTEXELEMENT9 dwDecl[] =
{
	{ 0, 0,  D3DDECLTYPE_FLOAT3,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_POSITION,	0 },	// pos
	{ 0, 12, D3DDECLTYPE_SHORT4,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_TEXCOORD,	0 },	// uv
	D3DDECL_END()
};

#pragma pack(push,1)
struct	vertHW
{
	float		x,y,z;
	short		u,v,t,mid;
};
#pragma pack(pop)

short QC (float v);
//{
//	int t=iFloor(v*float(quant)); clamp(t,-32768,32767);
//	return short(t&0xffff);
//}

void CDetailManager::hw_Load_Shaders()
{
	// Create shader to access constant storage
	ref_shader		S;	S.create("details\\set");
	R_constant_table&	T0	= *(S->E[0]->passes[0]->constants);
	R_constant_table&	T1	= *(S->E[1]->passes[0]->constants);
	hwc_consts			= T0.get("consts");
	hwc_wave			= T0.get("wave");
	hwc_wind			= T0.get("dir2D");
	hwc_array			= T0.get("array");
	hwc_s_consts		= T1.get("consts");
	hwc_s_xform			= T1.get("xform");
	hwc_s_array			= T1.get("array");
}

void CDetailManager::hw_GetWaves(SWave (&waves)[2])
{
	// Render-prepare
	//	Update timer
	//	Can't use Device.fTimeDelta since it is smoothed! Don't know why, but smoothed value looks more choppy!
	float fDelta = Device.fTimeGlobal-m_global_time_old;
	if ( (fDelta<0) || (fDelta>1))	fDelta = 0.03;
	m_global_time_old = Device.fTimeGlobal;

	// the blades tremble along the wind, the harder it blows, the more and the faster; the gusts bend them in hw_GetTufts
	const float		strength	= g_pGamePersistent->Environment().wind_strength_factor;
	const Fvector&	direction	= g_pGamePersistent->Environment().eff_Wind->GetDirection();
	swing_current.lerp		(swing_desc[0],swing_desc[1],strength);
	m_time_pos		+= fDelta*(1.5f + 5.f*strength);

	waves[0].wind.set		(direction.x,0,direction.z,0).mul(swing_current.amp1*(.2f + .8f*strength));
	waves[1].wind.set		(direction.x*.8f - direction.z*.6f,0,direction.z*.8f + direction.x*.6f,0).mul(swing_current.amp2*(.2f + .8f*strength));
	waves[0].wave.set		(1.f/5.f,		1.f/7.f,	1.f/3.f,	m_time_pos).div(PI_MUL_2);
	waves[1].wave.set		(1.f/3.f,		1.f/7.f,	1.f/5.f,	m_time_pos).div(PI_MUL_2);
}

void CDetailManager::hw_GetTufts(u32 var_id, u32 object_id, xr_vector<STuft>& tufts)
{
	xr_vector<SlotItemVec*>&	slots	= m_visibles[var_id][object_id];
	for (u32 i=0; i<slots.size(); ++i)
	{
		const SlotItemVec&	items	= *slots[i];
		// all that grows in this slot leans the same way: it is two metres wide, a gust much more
		Fvector2		lean		= { 0.f, 0.f };
		if (var_id!=0 && !items.empty())
			lean					= g_pGamePersistent->Environment().eff_Wind->GetLean(items[0]->mRotY.c, .5f);
		for (u32 k=0; k<items.size(); ++k)
		{
			const SlotItem&	item	= *items[k];
			const float		scale	= item.scale_calculated;
			const Fmatrix&	M		= item.mRotY;
			STuft			tuft;
			tuft.to_world[0].set	((M._11 + lean.x*M._12)*scale,	(M._21 + lean.x*M._22)*scale,	(M._31 + lean.x*M._32)*scale,	M._41	);
			tuft.to_world[1].set	(M._12*scale,	M._22*scale,	M._32*scale,	M._42	);
			tuft.to_world[2].set	((M._13 + lean.y*M._12)*scale,	(M._23 + lean.y*M._22)*scale,	(M._33 + lean.y*M._32)*scale,	M._43	);
			tuft.light.set			(item.c_sun,	item.c_sun,		item.c_sun,		item.c_hemi	);
			tufts.push_back			(tuft);
		}
	}
	slots.clear_not_free		();
}

#ifndef USE_DXR		// CDeferred::DrawGrass
void CDetailManager::hw_Render()
{
	SWave		waves[2];
	hw_GetWaves				(waves);

	// Setup geometry and DMA
	RCache.set_Geometry		(hw_Geom);

	float		scale			=	1.f/float(quant);
	Fvector4	consts;
	consts.set				(scale,		scale,		ps_r__Detail_l_aniso,	ps_r__Detail_l_ambient);
	hw_Render_dump			(consts, waves[0].wave, waves[0].wind, 1, 0);
	hw_Render_dump			(consts, waves[1].wave, waves[1].wind, 2, 0);

	// Still
	consts.set				(scale,		scale,		scale,				1.f);
	hw_Render_dump			(consts, waves[1].wave, waves[1].wind, 0, 1);
}

void CDetailManager::hw_Render_dump(const Fvector4 &consts, const Fvector4 &wave, const Fvector4 &wind, u32 var_id, u32 lod_id)
{
	static shared_str strConsts("consts");
	static shared_str strWave("wave");
	static shared_str strDir2D("dir2D");
	static shared_str strArray("array");
	static shared_str strXForm("xform");

	Device.Statistic->RenderDUMP_DT_Count	= 0;

	// Matrices and offsets
	u32		vOffset	=	0;
	u32		iOffset	=	0;
	xr_vector<STuft>	tufts;

	// Iterate
	for (u32 O=0; O<objects.size(); O++)
	{
		CDetail&	Object				= *objects	[O];
		tufts.clear_not_free			();
		hw_GetTufts						(var_id, O, tufts);
		for ( u32 iPass=0; !tufts.empty() && iPass<Object.shader->E[lod_id]->passes.size(); ++iPass)
		{
			// Setup matrices + colors (and flush it as necessary)
			RCache.set_Element				(Object.shader->E[lod_id], iPass);
			RImplementation.apply_lmaterial	();

			//	This could be cached in the corresponding consatant buffer
			//	as it is done for DX9
			RCache.set_c(strConsts, consts);
			RCache.set_c(strWave, wave);
			RCache.set_c(strDir2D, wind);
			RCache.set_c(strXForm, Device.mFullTransform);

			for (u32 first=0; first<tufts.size(); first+=hw_BatchSize)
			{
				const u32	dwBatch			= _min(hw_BatchSize, u32(tufts.size())-first);
				//	Map constants to memory directly
				void*		pVData;
				RCache.get_ConstantDirect	(strArray, hw_BatchSize*sizeof(STuft), &pVData, 0, 0);
				VERIFY						(pVData);
				CopyMemory					(pVData, &tufts[first], dwBatch*sizeof(STuft));

				Device.Statistic->RenderDUMP_DT_Count	+= dwBatch;
				u32 dwCNT_verts				= dwBatch * Object.number_vertices;
				u32 dwCNT_prims				= (dwBatch * Object.number_indices)/3;
				RCache.Render				(D3DPT_TRIANGLELIST,vOffset,0,dwCNT_verts,iOffset,dwCNT_prims);
				RCache.stat.r.s_details.add	(dwCNT_verts);
			}
		}
		vOffset		+=	hw_BatchSize * Object.number_vertices;
		iOffset		+=	hw_BatchSize * Object.number_indices;
	}
}
#endif
