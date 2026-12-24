#include "stdafx.h"
#include "flod.h"

#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/environment.h"

void R_dsgraph_structure::r_dsgraph_render_lods	(bool _setup_zb, bool _clear)
{
	if (_setup_zb)	mapLOD.getLR	(lstLODs)	;	// front-to-back
	else			mapLOD.getRL	(lstLODs)	;	// back-to-front
	if (lstLODs.empty())			return		;
 
	// *** Fill VB and generate groups
	u32				shid			= _setup_zb?SE_R1_LMODELS:SE_R1_NORMAL_LQ;
	FLOD*			firstV			= (FLOD*)lstLODs[0].pVisual;
	ref_selement	cur_S			= firstV->shader->E[shid];

	const u32	uiVertexPerImposter	= 4;
	const u32	uiImpostersFit		= RCache.Vertex.GetSize()
		/ (firstV->geom->vb_stride*uiVertexPerImposter);

	//Msg						("dbg_lods: shid[%d],firstV[%X]",shid,u32((void*)firstV));
	//Msg						("dbg_lods: shader[%X]",u32((void*)firstV->shader._get()));
	//Msg						("dbg_lods: shader_E[%X]",u32((void*)cur_S._get()));

	for (u32 i=0; i<lstLODs.size(); i++)
	{
		const u32	iBatchSize	= _min( lstLODs.size()-i, uiImpostersFit);
		int			cur_count	= 0;
		u32			vOffset;
		FLOD::_hw*	V			= (FLOD::_hw*)RCache.Vertex.Lock	(iBatchSize*uiVertexPerImposter,firstV->geom->vb_stride, vOffset);

		for ( u32 j=0; j<iBatchSize; ++j, ++i )
		{
			// sort out redundancy
			R_dsgraph::_LodItem		&P		= lstLODs[i];
			if (P.pVisual->shader->E[shid]==cur_S)	cur_count++	;
			else {
				lstLODgroups.push_back	(cur_count);
				cur_S				= P.pVisual->shader->E[shid];
				cur_count			= 1;
			}

			FLOD::_hw		corners	[4]		;
			((FLOD*)P.pVisual)->GetCorners	(P.ssa,corners);
			for (u32 vit=0; vit<4; vit++)	*V++ = corners[vit];
		}
		lstLODgroups.push_back		(cur_count);
		RCache.Vertex.Unlock		( iBatchSize*uiVertexPerImposter, firstV->geom->vb_stride );

		// *** Render
		RCache.set_xform_world		(Fidentity);
		for ( u32 uiPass = 0; uiPass < SHADER_PASSES_MAX; ++uiPass)
		{
			int current=0;
			u32 vCurOffset = vOffset;
			
			for (u32 g=0; g<lstLODgroups.size(); g++)	
			{
				int p_count				= lstLODgroups[g];
				u32 uiNumPasses			= lstLODs[current].pVisual->shader->E[shid]->passes.size();
				if (uiPass<uiNumPasses)
				{
					RCache.set_Element		(lstLODs[current].pVisual->shader->E[shid], uiPass);
					RCache.set_Geometry		(firstV->geom);
					RCache.Render			(D3DPT_TRIANGLELIST,vCurOffset,0,4*p_count,0,2*p_count);
				}
				RCache.stat.r.s_flora_lods.add	(4*p_count);
				current	+=	p_count		;
				vCurOffset	+=	4*p_count	;
			}

		}

		lstLODgroups.clear	();
	}

	lstLODs.clear		();

	if (_clear)			mapLOD.clear			();
}
