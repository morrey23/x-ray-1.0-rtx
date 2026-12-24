#pragma once

// refs
struct	FSlideWindowItem;

#include "FBasicVisual.h"

class	FTreeVisual				:	public dxRender_Visual, public IRender_Mesh
{
private:
	struct	_5color
	{
		Fvector					rgb;		// - all static lighting
		float					hemi;		// - hemisphere
		float					sun;		// - sun
	};
protected:
	_5color						c_scale;
	_5color						c_bias;
public:
	Fmatrix						xform;
	float						m_base;		// where the tree that this is a part of comes out of the ground
	float						m_height;	// of all of that tree; 0 if the wind does not move it
public:
	virtual void Render			(float LOD		);									// LOD - Level Of Detail  [0.0f - min, 1.0f - max], Ignored
	virtual void Load			(LPCSTR N, IReader *data, u32 dwFlags);
	virtual void Copy			(dxRender_Visual *pFrom	);
	virtual void Release		();

	// How far the wind pushes it aside for every metre above m_base.
	Fvector2 GetLean			() const;
	// What its corners say of the open sky is multiplied by x, and y is added.
	Fvector2 GetHemi			() const;
	// How the leaves of all trees tremble in this frame.
	static void GetWave			(Fvector4& wave, Fvector2& wind);

	FTreeVisual(void);
	virtual ~FTreeVisual(void);

	// Finds out which parts make one tree, when all of the level is loaded.
	static void CalcHeights		(const xr_vector<dxRender_Visual*>& visuals);
};

class FTreeVisual_ST :	public FTreeVisual
{
	typedef FTreeVisual inherited;
public:
					FTreeVisual_ST	(void);
	virtual			~FTreeVisual_ST	(void);

	virtual void	Render			(float LOD		);									// LOD - Level Of Detail  [0.0f - min, 1.0f - max], Ignored
	virtual void	Load			(LPCSTR N, IReader *data, u32 dwFlags);
	virtual void	Copy			(dxRender_Visual *pFrom	);
	virtual void	Release			();
private:
	FTreeVisual_ST				(const FTreeVisual_ST& other);
	void	operator=			( const FTreeVisual_ST& other);
};

class FTreeVisual_PM :	public FTreeVisual
{
	typedef FTreeVisual inherited;
public:
	FSlideWindowItem*	pSWI;
private:
	u32					last_lod;
public:
					FTreeVisual_PM	(void);
	virtual			~FTreeVisual_PM	(void);

	virtual void	Render			(float LOD		);									// LOD - Level Of Detail  [0.0f - min, 1.0f - max], Ignored
	virtual void	Load			(LPCSTR N, IReader *data, u32 dwFlags);
	virtual void	Copy			(dxRender_Visual *pFrom	);
	virtual void	Release			();
private:
	FTreeVisual_PM				(const FTreeVisual_PM& other);
	void	operator=			( const FTreeVisual_PM& other);
};

const int		FTreeVisual_tile	= 16;
const int		FTreeVisual_quant	= 32768/FTreeVisual_tile;
