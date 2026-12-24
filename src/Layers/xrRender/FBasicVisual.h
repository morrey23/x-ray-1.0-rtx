#ifndef FBasicVisualH
#define FBasicVisualH
#pragma once

#include "../../xrEngine/vis_common.h"

#include "../../Include/xrRender/RenderVisual.h"

#define VLOAD_NOVERTICES		(1<<0)

// The class itself
class					CKinematicsAnimated;
class					CKinematics;
class					IParticleCustom;

struct					IRender_Mesh	
{
	// format
	ref_geom					rm_geom;

	// verts
#ifdef USE_DXR
	enum : u32					{ FIRST_MODEL = 1u << 31 };
	u32							vb;				// number of its buffer in level.geom; from FIRST_MODEL on one that a model shares with all of its copies
#else
	ID3DVertexBuffer*		p_rm_Vertices;
#endif
	u32							vBase;
	u32							vCount;

	// indices
#ifdef USE_DXR
	u32							ib;				// number of its buffer in level.geom
#else
	ID3DIndexBuffer*		p_rm_Indices;
#endif
	u32							iBase;
	u32							iCount;
	u32							dwPrimitives;

#ifdef USE_DXR
	IRender_Mesh				()				{ vb=u32(-1); ib=u32(-1);								}
	virtual ~IRender_Mesh		()				{}
#else
	IRender_Mesh				()				{ p_rm_Vertices=0; p_rm_Indices=0;						}
	virtual ~IRender_Mesh		();
#endif
private:
	IRender_Mesh				(const IRender_Mesh& other);
	void	operator=			( const IRender_Mesh& other);
};

// The class itself
class		ECORE_API			dxRender_Visual : public IRenderVisual
{
public:
#ifdef DEBUG
	shared_str					dbg_name	;
	virtual shared_str		getDebugName() { return dbg_name; }
#endif
public:
	// Common data for rendering
	u32							Type		;				// visual's type
	vis_data					vis			;				// visibility-data
	ref_shader					shader		;				// pipe state, shared
#ifdef USE_DXR
	bool						m_bRayTraced;				// a model that CRayTracer has taken into this frame already
#endif

	virtual void				Render					(float LOD)		{};		// LOD - Level Of Detail  [0..1], Ignored
	virtual void				Load						(const char* N, IReader *data, u32 dwFlags);
	virtual void				Release						();						// Shared memory release
	virtual void				Copy						(dxRender_Visual* from);
	virtual void				Spawn						()				{};
	virtual void				Depart						()				{};

//	virtual	CKinematics*		dcast_PKinematics			()				{ return 0;	}
//	virtual	CKinematicsAnimated*dcast_PKinematicsAnimated	()				{ return 0;	}
//	virtual IParticleCustom*	dcast_ParticleCustom		()				{ return 0;	}

	virtual vis_data&		getVisData() { return vis;}
	virtual u32					getType()	 { return Type;}

	dxRender_Visual				();
	virtual ~dxRender_Visual		();
};

#endif // !FBasicVisualH
