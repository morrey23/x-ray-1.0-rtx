#include "stdafx.h"
#include "LevelTriangles.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"
#include "../xrRender/FTreeVisual.h"

bool SLevelTriangles::Find(const dxRender_Visual* visual)
{
	const FTreeVisual*	tree		= dynamic_cast<const FTreeVisual*>(visual);
	const Fvisual*		usual		= dynamic_cast<const Fvisual*>(visual);
	const IRender_Mesh*	source		= tree;
	if (usual)
		source			= usual;
	if (!source)
		return			false;

	const xr_vector<ID3DVertexBuffer*>&	vbs	= RImplementation.nVB;
	const xr_vector<ID3DIndexBuffer*>&	ibs	= RImplementation.nIB;
	vb					= u32(std::find(vbs.begin(), vbs.end(), source->p_rm_Vertices) - vbs.begin());
	ib					= u32(std::find(ibs.begin(), ibs.end(), source->p_rm_Indices) - ibs.begin());
	if (vb >= vbs.size() || ib >= ibs.size())
		return			false;

	first_vertex		= source->vBase;
	vertex_count		= source->vCount;
	first				= source->iBase;
	count				= source->iCount;
	details				= NULL;
	if (const FProgressive* progressive = dynamic_cast<const FProgressive*>(visual))
		details			= &progressive->nSWI;
	else if (const FTreeVisual_PM* progressive = dynamic_cast<const FTreeVisual_PM*>(visual))
		details			= progressive->pSWI;
	if (details) {
		first			+= details->sw[0].offset;
		count			= details->sw[0].num_tris * 3;
	}
	format				= RImplementation.getVB_Format(vb);
	stride				= (u32)FVF::ComputeVertexSize(format, 0);
	return				true;
}
