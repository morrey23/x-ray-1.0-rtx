#ifndef WindRender_included
#define WindRender_included
#pragma once

class CEffect_Wind;

class IWindRender
{
public:
	virtual ~IWindRender() {;}
	virtual void Copy(IWindRender &_in) = 0;

	virtual void Render(CEffect_Wind &owner) = 0;
	virtual void RenderDust(CEffect_Wind &owner) = 0;
};

#endif	//	WindRender_included
