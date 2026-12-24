#include "stdafx.h"
#pragma hdrstop

#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/igame_level.h"
#include "../../xrEngine/environment.h"
#include "../../xrEngine/fmesh.h"
#include "../../xrEngine/wind.h"

#include "ftreevisual.h"

shared_str					m_xform		;
shared_str					m_xform_v	;
shared_str					c_consts	;
shared_str					c_wave		;
shared_str					c_wind		;
shared_str					c_c_bias	;
shared_str					c_c_scale	;
shared_str					c_c_sun		;

FTreeVisual::FTreeVisual	(void)
{
	m_base				= 0.f;
	m_height			= 0.f;
}

FTreeVisual::~FTreeVisual	(void)
{
}

void FTreeVisual::Release	()
{
	dxRender_Visual::Release	();
}

void FTreeVisual::Load		(const char* N, IReader *data, u32 dwFlags)
{
	dxRender_Visual::Load		(N,data,dwFlags);

#ifndef USE_DXR
	D3DVERTEXELEMENT9*	vFormat	= NULL;
#endif

	// read vertices
	R_ASSERT			(data->find_chunk(OGF_GCONTAINER));
	{
		// verts
		u32 ID				= data->r_u32				();
		vBase				= data->r_u32				();
		vCount				= data->r_u32				();
#ifdef USE_DXR
		vb					= ID;
#else
		vFormat				= RImplementation.getVB_Format	(ID);
		
		VERIFY				(NULL==p_rm_Vertices);

		p_rm_Vertices		= RImplementation.getVB			(ID);
		p_rm_Vertices->AddRef();
#endif

		// indices
		dwPrimitives		= 0;
		ID					= data->r_u32				();
		iBase				= data->r_u32				();
		iCount				= data->r_u32				();
		dwPrimitives		= iCount/3;
		
#ifdef USE_DXR
		ib					= ID;
#else
		VERIFY				(NULL==p_rm_Indices);
		p_rm_Indices			= RImplementation.getIB		(ID);
		p_rm_Indices->AddRef	();
#endif
	}

	// load tree-def
	R_ASSERT			(data->find_chunk(OGF_TREEDEF2));
	{
		data->r			(&xform,	sizeof(xform));
		data->r			(&c_scale,	sizeof(c_scale));	c_scale.rgb.mul	(.5f);	c_scale.hemi*=.5f;	c_scale.sun	*=.5f;
		data->r			(&c_bias,	sizeof(c_bias));	c_bias.rgb.mul	(.5f);	c_bias.hemi	*=.5f;	c_bias.sun	*=.5f;
		//Msg				("hemi[%f / %f], sun[%f / %f]",c_scale.hemi,c_bias.hemi,c_scale.sun,c_bias.sun);
	}

#ifndef USE_DXR
	// Geom
	rm_geom.create			(vFormat,p_rm_Vertices,p_rm_Indices);
#endif

	// Get constants
	m_xform				= "m_xform";
	m_xform_v			= "m_xform_v";
	c_consts			= "consts";
	c_wave				= "wave";
	c_wind				= "wind";
	c_c_bias			= "c_bias";
	c_c_scale			= "c_scale";
	c_c_sun				= "c_sun";
}

struct	FTreeVisual_setup
{
	u32			dwFrame;
	float		scale;
	Fvector4	wave;
	Fvector4	wind;		// of the leaves alone in x and z
	float		time;		// of the leaves: a strong wind hurries them

	FTreeVisual_setup()
	{
		dwFrame	= 0;
		time	= 0.f;
	}

	void		calculate	()
	{
		dwFrame					= Device.dwFrame;

		const float	strength	= g_pGamePersistent->Environment().wind_strength_factor;
		const Fvector&	direction	= g_pGamePersistent->Environment().eff_Wind->GetDirection();
		wind.set				(direction.x,0,direction.z,0).mul(ps_r__Tree_w_amp*(.4f + 4.f*strength));
		scale					= 1.f/float(FTreeVisual_quant);

		// setup constants
		time					+= Device.fTimeDelta*ps_r__Tree_w_speed*(1.f + 5.f*strength);
		wave.set				(ps_r__Tree_Wave.x,	ps_r__Tree_Wave.y,	ps_r__Tree_Wave.z,	time);			// wave
		wave.div				(PI_MUL_2);
	}
};

static FTreeVisual_setup& GetSetup	()
{
	static FTreeVisual_setup	tvs;
	if (tvs.dwFrame!=Device.dwFrame)	tvs.calculate();
	return tvs;
}

void FTreeVisual::GetWave	(Fvector4& wave, Fvector2& wind)
{
	wave			= GetSetup().wave;
	wind.set		(GetSetup().wind.x,GetSetup().wind.z);
}

Fvector2 FTreeVisual::GetHemi	() const
{
	const float	s	= ps_r__Tree_SBC*1.3333f;
	return Fvector2().set	(s*c_scale.hemi,s*c_bias.hemi);
}

Fvector2 FTreeVisual::GetLean	() const
{
	if (m_height<=0.f)	return Fvector2().set(0.f,0.f);
	return g_pGamePersistent->Environment().eff_Wind->GetLean	(Fvector().set(xform.c.x,m_base,xform.c.z),m_height);
}

// A tree comes as several visuals, one for each of its textures, and all of them have the same matrix. What the wind does not
// move, a car or a stone, has a shader of its own.
void FTreeVisual::CalcHeights	(const xr_vector<dxRender_Visual*>& visuals)
{
	typedef std::pair<float,std::pair<float,float> >	place;
	xr_map<place,Fvector2>			trees;		// the lowest and the highest point
	for (u32 pass=0; pass<2; pass++)
		for (u32 i=0; i<visuals.size(); i++)
		{
			FTreeVisual*			tree	= dynamic_cast<FTreeVisual*>(visuals[i]);
			const ShaderElement*	drawn	= tree && tree->shader ? tree->shader->E[SE_R2_NORMAL_HQ]._get() : NULL;
			if (!drawn || drawn->passes.empty() || strstr(*drawn->passes[0]->vs->cName,"tree_s"))	continue;
			const place				where	= std::make_pair(tree->xform.c.x,std::make_pair(tree->xform.c.y,tree->xform.c.z));
			const Fbox&				box		= tree->vis.box;
			if (pass==0)
			{
				Fvector2&			heights	= trees.insert(std::make_pair(where,Fvector2().set(box.min.y,box.max.y))).first->second;
				heights.set			(_min(heights.x,box.min.y),_max(heights.y,box.max.y));
			}
			else
			{
				tree->m_base		= trees[where].x;
				tree->m_height		= trees[where].y-tree->m_base;
			}
		}
}

void FTreeVisual::Render	(float LOD)
{
	FTreeVisual_setup&		tvs	= GetSetup();
	// setup constants
	Fmatrix					xform_v			;
							xform_v.mul_43	(RCache.get_xform_view(),xform);
							RCache.tree.set_m_xform_v	(xform_v);									// matrix
	float	s				= ps_r__Tree_SBC;
	RCache.tree.set_m_xform	(xform);														// matrix
	RCache.tree.set_consts	(tvs.scale,tvs.scale,m_base,0);								// consts/scale
	RCache.tree.set_wave	(tvs.wave);													// wave
	const Fvector2	lean	= GetLean();
	Fvector4		wind	= tvs.wind;
	wind.y					= lean.x;
	wind.w					= lean.y;
	RCache.tree.set_wind	(wind);														// wind
	s *= 1.3333f;
	const Fvector2	hemi	= GetHemi();
	RCache.tree.set_c_scale	(s*c_scale.rgb.x,	s*c_scale.rgb.y,	s*c_scale.rgb.z,	hemi.x);	// scale
	RCache.tree.set_c_bias	(s*c_bias.rgb.x,	s*c_bias.rgb.y,		s*c_bias.rgb.z,		hemi.y);	// bias
	RCache.tree.set_c_sun	(s*c_scale.sun,  s*c_bias.sun,0,0);							// sun
}

#define PCOPY(a)	a = pFrom->a
void	FTreeVisual::Copy	(dxRender_Visual *pSrc)
{
	dxRender_Visual::Copy	(pSrc);

	FTreeVisual	*pFrom		= dynamic_cast<FTreeVisual*> (pSrc);

	PCOPY(rm_geom);

#ifdef USE_DXR
	PCOPY(vb);
	PCOPY(ib);
#else
	PCOPY(p_rm_Vertices);	if (p_rm_Vertices) p_rm_Vertices->AddRef();
	PCOPY(p_rm_Indices);	if (p_rm_Indices) p_rm_Indices->AddRef();
#endif

	PCOPY(vBase);
	PCOPY(vCount);

	PCOPY(iBase);
	PCOPY(iCount);
	PCOPY(dwPrimitives);

	PCOPY(xform);
	PCOPY(m_base);
	PCOPY(m_height);
	PCOPY(c_scale);
	PCOPY(c_bias);
}

//-----------------------------------------------------------------------------------
// Stripified Tree
//-----------------------------------------------------------------------------------
FTreeVisual_ST::FTreeVisual_ST	(void)
{
}
FTreeVisual_ST::~FTreeVisual_ST	(void)
{
}
void FTreeVisual_ST::Release	()
{
	inherited::Release			();
}
void FTreeVisual_ST::Load		(const char* N, IReader *data, u32 dwFlags)
{
	inherited::Load				(N,data,dwFlags);
}
void FTreeVisual_ST::Render		(float LOD)
{
	inherited::Render			(LOD);
	RCache.set_Geometry			(rm_geom);
	RCache.Render				(D3DPT_TRIANGLELIST,vBase,0,vCount,iBase,dwPrimitives);
	RCache.stat.r.s_flora.add	(vCount);
}
void FTreeVisual_ST::Copy		(dxRender_Visual *pSrc)
{
	inherited::Copy				(pSrc);
}

//-----------------------------------------------------------------------------------
// Progressive Tree
//-----------------------------------------------------------------------------------
FTreeVisual_PM::FTreeVisual_PM(void)
{
	pSWI						= 0;
	last_lod					= 0;
}
FTreeVisual_PM::~FTreeVisual_PM(void)
{
}
void FTreeVisual_PM::Release	()
{
	inherited::Release			();
}
void FTreeVisual_PM::Load		(const char* N, IReader *data, u32 dwFlags)
{
	inherited::Load				(N,data,dwFlags);
	R_ASSERT					(data->find_chunk(OGF_SWICONTAINER));
	{
		u32 ID					= data->r_u32				();
		pSWI					= RImplementation.getSWI	(ID);
	}
}
void FTreeVisual_PM::Render		(float LOD)
{
	inherited::Render			(LOD);
	int lod_id					= last_lod;
	if (LOD>=0.f) {
		lod_id					= iFloor((1.f-LOD)*float(pSWI->count-1)+0.5f);
		last_lod				= lod_id;
	}
	VERIFY						(lod_id>=0 && lod_id<int(pSWI->count));
	FSlideWindow& SW			= pSWI->sw[lod_id];
	RCache.set_Geometry			(rm_geom);
	RCache.Render				(D3DPT_TRIANGLELIST,vBase,0,SW.num_verts,iBase+SW.offset,SW.num_tris);
	RCache.stat.r.s_flora.add	(SW.num_verts);
}
void FTreeVisual_PM::Copy		(dxRender_Visual *pSrc)
{
	inherited::Copy				(pSrc);
	FTreeVisual_PM	*pFrom		= dynamic_cast<FTreeVisual_PM*> (pSrc);
	PCOPY						(pSWI);
}

