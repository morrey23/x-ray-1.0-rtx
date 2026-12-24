#ifndef dxWindRender_included
#define dxWindRender_included
#pragma once

#include "..\..\Include\xrRender\WindRender.h"
#include "../../xrEngine/Wind.h"

// Draws what flies in the wind as a part of the scene: the sun, the shadows and the lamps fall on it.
class dxWindRender : public IWindRender
{
public:
	dxWindRender();
	virtual void Copy(IWindRender &_in);

	virtual void Render(CEffect_Wind &owner);
	virtual void RenderDust(CEffect_Wind &owner);

private:
	ref_shader						SH_Kinds	[CEffect_Wind::KINDS];
	ref_shader						SH_Dust;
	ref_geom						hGeom;
};

#endif	//	dxWindRender_included
