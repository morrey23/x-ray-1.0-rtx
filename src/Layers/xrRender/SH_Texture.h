#ifndef SH_TEXTURE_H
#define SH_TEXTURE_H
#pragma once

#include "../../xrCore/xr_resource.h"

class  ENGINE_API CAviPlayerCustom;
class  CTheoraSurface;
#ifdef USE_DXR
class  CFilm;
#endif

class  ECORE_API CTexture : public xr_resource_named
{
public:
	//	Since DX10 allows up to 128 unique textures, 
	//	distance between enum values should be at leas 128
	enum ResourceShaderType	//	Don't change this since it's hardware-dependent
	{
		rstPixel = 0,	//	Default texture offset
		rstVertex = D3DVERTEXTEXTURESAMPLER0,
		rstGeometry = rstVertex+256,
		rstHull = rstGeometry+256,
		rstDomain = rstHull+256,
		rstCompute = rstDomain+256,
        rstInvalid = rstCompute+256
	};

public:
#ifndef USE_DXR
	void	__stdcall					apply_load		(u32	stage);
	void	__stdcall					apply_theora	(u32	stage);
	void	__stdcall					apply_avi		(u32	stage);
	void	__stdcall					apply_seq		(u32	stage);
	void	__stdcall					apply_normal	(u32	stage);
	void								PostLoad		();

	void								surface_set		(ID3DBaseTexture* surf );
	ID3DBaseTexture*					surface_get 	();
	ID3DShaderResourceView*				get_SRView() {return m_pSRView;}
#else
	// DX12 loads the pictures by the name, CTextureFile: there is no surface here
	void								surface_set		(ID3DBaseTexture* )	{}
	ID3DBaseTexture*					surface_get 	()					{ return NULL; }
	ID3DShaderResourceView*				get_SRView		()					{ return NULL; }

	CFilm*								GetFilm			()					{ if (!flags.bLoaded) Load(); return pFilm; }	// NULL if nothing plays in it
#endif

	void								Preload			();
	void								Load			();
	void								Unload			(void);
//	void								Apply			(u32 dwStage);

	IC BOOL								isUser			()		{ return flags.bUser;					}
	IC u32								get_Width		()		{ desc_enshure(); return desc.Width;	}
	IC u32								get_Height		()		{ desc_enshure(); return desc.Height;	}

	void								video_Sync		(u32 _time){m_play_time=_time;}
	void								video_Play		(BOOL looped, u32 _time=0xFFFFFFFF);
	void								video_Pause		(BOOL state);
	void								video_Stop		();
	BOOL								video_IsPlaying	();

	CTexture							();
	virtual ~CTexture					();

private:
#ifdef USE_DXR
	IC BOOL								desc_valid		()		{ return desc.Width!=0; }
#else
	IC BOOL								desc_valid		()		{ return pSurface==desc_cache; }
	void								Apply			(u32 dwStage);
	void								ProcessStaging();
	D3D_USAGE							GetUsage();
#endif
	IC void								desc_enshure	()		{ if (!desc_valid()) desc_update(); }
	void								desc_update		();

	//	Class data
public:	//	Public class members (must be encapsulated furthur)
	struct 
	{
		u32					bLoaded		: 1;
		u32					bUser		: 1;
		u32					seqCycles	: 1;
		u32					MemoryUsage	: 28;
		u32					bLoadedAsStaging: 1;
	}									flags;
#ifndef USE_DXR
	fastdelegate::FastDelegate1<u32>	bind;
#endif

	CAviPlayerCustom*					pAVI;
	CTheoraSurface*						pTheora;
	float								m_material;
	shared_str							m_bumpmap;

	union{
		u32								m_play_time;		// sync theora time
		u32								seqMSPF;			// Sequence data milliseconds per frame
	};

private:
	D3D_TEXTURE2D_DESC					desc;

#ifdef USE_DXR
	shared_str							m_file;				// that tells the size, of a row of pictures the first one
	CFilm*								pFilm;				// the picture of the two players, or of such a row
#else
	ID3DBaseTexture*					pSurface;
	// Sequence data
	xr_vector<ID3DBaseTexture*>			seqDATA;

	// Description
	ID3DBaseTexture*					desc_cache;

	ID3DShaderResourceView*			m_pSRView;
	// Sequence view data
	xr_vector<ID3DShaderResourceView*>m_seqSRView;
#endif
};
struct 		resptrcode_texture	: public resptr_base<CTexture>
{
	void				create			(LPCSTR	_name);
	void				destroy			()					{ _set(NULL);					}
	shared_str			bump_get		()					{ return _get()->m_bumpmap;		}
	bool				bump_exist		()					{ return 0!=bump_get().size();	}
};
typedef	resptr_core<CTexture,resptrcode_texture >	
	ref_texture;

#endif
