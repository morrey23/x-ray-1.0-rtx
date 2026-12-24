// SkeletonX.cpp: implementation of the CSkeletonX class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma hdrstop

#pragma warning(disable:4995)
#pragma warning(default:4995)

	#include	"../../xrEngine/Render.h"

#include "SkeletonX.h"
#include "SkeletonCustom.h"
#include "../../xrEngine/fmesh.h"
#include "skinw.h"

shared_str	s_bones_array_const;

//////////////////////////////////////////////////////////////////////
// Body Part
//////////////////////////////////////////////////////////////////////
void CSkeletonX::AfterLoad	(CKinematics* parent, u16 child_idx)
{
	SetParent				(parent);
    ChildIDX				= child_idx;
}
void CSkeletonX::_Copy		(CSkeletonX *B)
{
	Parent					= NULL;
	ChildIDX				= B->ChildIDX;
	Vertices1W				= B->Vertices1W;
	Vertices2W				= B->Vertices2W;
	Vertices3W				= B->Vertices3W;
	Vertices4W				= B->Vertices4W;
	BonesUsed				= B->BonesUsed;

	// caution - overlapped (union)
	cache_DiscardID			= B->cache_DiscardID;
	cache_vCount			= B->cache_vCount;
	cache_vOffset			= B->cache_vOffset;
	RenderMode				= B->RenderMode;
	RMS_boneid				= B->RMS_boneid;
	RMS_bonecount			= B->RMS_bonecount;

	m_Indices				= B->m_Indices;
}
//////////////////////////////////////////////////////////////////////
void CSkeletonX::_Render	(ref_geom& hGeom, u32 vCount, u32 iOffset, u32 pCount)
{
	RCache.stat.r.s_dynamic.add		(vCount);
	switch (RenderMode)
	{
	case RM_SKINNING_SOFT:
		_Render_soft		(hGeom,vCount,iOffset,pCount);
		RCache.stat.r.s_dynamic_sw.add	(vCount);
		break;
	case RM_SINGLE:	
		{
			Fmatrix	W;	W.mul_43	(RCache.xforms.m_w,Parent->LL_GetTransform_R	(u16(RMS_boneid)));
			RCache.set_xform_world	(W);
			RCache.set_Geometry		(hGeom);
			RCache.Render			(D3DPT_TRIANGLELIST,0,0,vCount,iOffset,pCount);
			RCache.stat.r.s_dynamic_inst.add	(vCount);
		}
		break;
	case RM_SKINNING_1B:
	case RM_SKINNING_2B:
	case RM_SKINNING_3B:
	case RM_SKINNING_4B:
		{
			// transfer matrices
			ref_constant			array	= RCache.get_c(s_bones_array_const);
			u32						count	= RMS_bonecount;
			for (u32 mid = 0; mid<count; mid++)	
			{
				Fmatrix&	M				= Parent->LL_GetTransform_R(u16(mid));
				u32			id				= mid*3;
				RCache.set_ca				(&*array,id+0,M._11,M._21,M._31,M._41);
				RCache.set_ca				(&*array,id+1,M._12,M._22,M._32,M._42);
				RCache.set_ca				(&*array,id+2,M._13,M._23,M._33,M._43);
			}

			// render
			RCache.set_Geometry				(hGeom);
			RCache.Render					(D3DPT_TRIANGLELIST,0,0,vCount,iOffset,pCount);
			if (RM_SKINNING_1B==RenderMode)	
				RCache.stat.r.s_dynamic_1B.add	(vCount);
			else
			if (RM_SKINNING_2B==RenderMode)	
				RCache.stat.r.s_dynamic_2B.add	(vCount);
			else
			if (RM_SKINNING_3B==RenderMode)	
				RCache.stat.r.s_dynamic_3B.add	(vCount);
			else
			if (RM_SKINNING_4B==RenderMode)	
				RCache.stat.r.s_dynamic_4B.add	(vCount);
		}
		break;
	}
}
void CSkeletonX::_Render_soft	(ref_geom& hGeom, u32 vCount, u32 iOffset, u32 pCount)
{
	u32 vOffset				= cache_vOffset;

	_VertexStream&	_VS		= RCache.Vertex;
	if (cache_DiscardID!=_VS.DiscardID() || vCount>=cache_vCount )
	{
		vertRender*	Dest	= (vertRender*)_VS.Lock(vCount,hGeom->vb_stride,vOffset);
		cache_DiscardID		= _VS.DiscardID();
		cache_vCount		= vCount;
		cache_vOffset		= vOffset;
		
		Device.Statistic->RenderDUMP_SKIN.Begin	();
		if (*Vertices1W)
		{
			skin1W(
				Dest,										// dest
				*Vertices1W,								// source
				vCount,										// count
				Parent->bone_instances						// bones
				);
		}else 
		if(*Vertices2W)
		{
			skin2W(
				Dest,										// dest
				*Vertices2W,								// source
				vCount,										// count
				Parent->bone_instances						// bones
				);
		}else
		if(*Vertices3W)
		{
			skin3W(
				Dest,										// dest
				*Vertices3W,								// source
				vCount,										// count
				Parent->bone_instances						// bones
				);
		}else
		if(*Vertices4W)
		{
			skin4W(
				Dest,										// dest
				*Vertices4W,								// source
				vCount,										// count
				Parent->bone_instances						// bones
				);
		}else
			R_ASSERT2(0,"unsupported soft rendering");

		Device.Statistic->RenderDUMP_SKIN.End	();
		_VS.Unlock			(vCount,hGeom->vb_stride);
	}

	RCache.set_Geometry		(hGeom);
	RCache.Render			(D3DPT_TRIANGLELIST,vOffset,0,vCount,iOffset,pCount);
}

void CSkeletonX::_Load	(const char* N, IReader *data, u32& dwVertCount) 
{	
	s_bones_array_const		= "sbones_array";
	xr_vector<u16>			bids;

	// Load vertices
	R_ASSERT				(data->find_chunk(OGF_VERTICES));
			
	//u16			hw_bones_cnt		= u16((HW.Caps.geometry.dwRegisters-22)/3);
	//	Igor: some shaders in r1 need more free constant registers
#ifdef USE_DXR
	u16			hw_bones_cnt		= 255;		// HW12 has them in a buffer, their numbers are bytes: SModelTriangles::SCorner
#else
	u16			hw_bones_cnt		= u16((HW.Caps.geometry.dwRegisters-22-3)/3);
#endif


	u16			sw_bones_cnt		= 0;

	u32								dwVertType,size,it,crc;
	dwVertType						= data->r_u32(); 
	dwVertCount						= data->r_u32();

	RenderMode						= RM_SKINNING_SOFT;
	Render->shader_option_skinning	(-1);
	
	switch(dwVertType)
	{
	case OGF_VERTEXFORMAT_FVF_1L: // 1-Link
	case 1:
		{
			size					= dwVertCount*sizeof(vertBoned1W);
			vertBoned1W* pVO		= (vertBoned1W*)data->pointer();

			for (it=0; it<dwVertCount; ++it)
			{
				const vertBoned1W& VB = pVO[it];
				u16 mid				= (u16)VB.matrix;
				
				if(bids.end() == std::find(bids.begin(),bids.end(),mid))	
					bids.push_back	(mid);

				sw_bones_cnt		= _max(sw_bones_cnt, mid);
			}
			if(1==bids.size())	
			{
				// HW- single bone
				RenderMode						= RM_SINGLE;
				RMS_boneid						= *bids.begin();
				Render->shader_option_skinning	(0);
			}else 
			if(sw_bones_cnt<=hw_bones_cnt) 
			{
				// HW- one weight
				RenderMode						= RM_SKINNING_1B;
				RMS_bonecount					= sw_bones_cnt+1;
				Render->shader_option_skinning	(1);
			}else 
			{
				// software
				crc								= crc32	(data->pointer(),size);
				Vertices1W.create				(crc,dwVertCount,(vertBoned1W*)data->pointer());
				Render->shader_option_skinning	(-1);
			}
		}
		break;
	case OGF_VERTEXFORMAT_FVF_2L: // 2-Link
	case 2:
		{
			size								= dwVertCount*sizeof(vertBoned2W);
			vertBoned2W* pVO					= (vertBoned2W*)data->pointer();

			for(it=0; it<dwVertCount; ++it)
			{
				const vertBoned2W& VB			= pVO[it];
				sw_bones_cnt					= _max(sw_bones_cnt, VB.matrix0);
				sw_bones_cnt					= _max(sw_bones_cnt, VB.matrix1);

				if(bids.end() == std::find(bids.begin(),bids.end(),VB.matrix0))	
					bids.push_back(VB.matrix0);

				if(bids.end() == std::find(bids.begin(),bids.end(),VB.matrix1))	
					bids.push_back(VB.matrix1);
			}
//.			R_ASSERT(sw_bones_cnt<=hw_bones_cnt);
			if(sw_bones_cnt<=hw_bones_cnt)
			{
				// HW- two weights
				RenderMode						= RM_SKINNING_2B;
				RMS_bonecount					= sw_bones_cnt+1;
				Render->shader_option_skinning	(2);
			}
			else 
			{
				// software
				crc								= crc32	(data->pointer(),size);
				Vertices2W.create				(crc,dwVertCount,(vertBoned2W*)data->pointer());
				Render->shader_option_skinning	(-1);
			}
		}break;
	case OGF_VERTEXFORMAT_FVF_3L: // 3-Link
	case 3:
		{
			size								= dwVertCount*sizeof(vertBoned3W);
			vertBoned3W* pVO					= (vertBoned3W*)data->pointer();

			for(it=0; it<dwVertCount; ++it)
			{
				const vertBoned3W& VB			= pVO[it];
				for(int i=0; i<3; ++i)
				{
					sw_bones_cnt				= _max(sw_bones_cnt, VB.m[i]);

					if(bids.end() == std::find(bids.begin(),bids.end(),VB.m[i]))	
						bids.push_back(VB.m[i]);
				}
			}
//.			R_ASSERT(sw_bones_cnt<=hw_bones_cnt);
			if((sw_bones_cnt<=hw_bones_cnt))
			{
				RenderMode						= RM_SKINNING_3B;
				RMS_bonecount					= sw_bones_cnt+1;
				Render->shader_option_skinning	(3);
			}else
			{
				crc								= crc32	(data->pointer(),size);
				Vertices3W.create				(crc,dwVertCount,(vertBoned3W*)data->pointer());
				Render->shader_option_skinning	(-1);
			}
		}break;
	case OGF_VERTEXFORMAT_FVF_4L: // 4-Link
	case 4:
		{
			size								= dwVertCount*sizeof(vertBoned4W);
			vertBoned4W* pVO					= (vertBoned4W*)data->pointer();

			for(it=0; it<dwVertCount; ++it)
			{
				const vertBoned4W& VB			= pVO[it];

				for(int i=0; i<4; ++i)
				{
					sw_bones_cnt				= _max(sw_bones_cnt, VB.m[i]);

					if(bids.end() == std::find(bids.begin(),bids.end(),VB.m[i]))	
						bids.push_back(VB.m[i]);
				}
			}
//.			R_ASSERT(sw_bones_cnt<=hw_bones_cnt);
			if(sw_bones_cnt<=hw_bones_cnt)
			{
				RenderMode						= RM_SKINNING_4B;
				RMS_bonecount					= sw_bones_cnt+1;
				Render->shader_option_skinning	(4);
			}else
			{
				crc								= crc32	(data->pointer(),size);
				Vertices4W.create				(crc,dwVertCount,(vertBoned4W*)data->pointer());
				Render->shader_option_skinning	(-1);
			}
		}break;
	default:
		Debug.fatal	(DEBUG_INFO,"Invalid vertex type in skinned model '%s'",N);
		break;
	}
	if (bids.size()>1)	
    {
		crc					= crc32(&*bids.begin(),bids.size()*sizeof(u16)); 
		BonesUsed.create	(crc,bids.size(),&*bids.begin());
	}
}

BOOL CSkeletonX::has_visible_bones()
{
	if	(RM_SINGLE==RenderMode)	
	{
		return Parent->LL_GetBoneVisible((u16)RMS_boneid);
	}

	for (u32 it=0; it<BonesUsed.size(); it++)
		if (Parent->LL_GetBoneVisible(BonesUsed[it]))	
		{
			return	TRUE;
		}
	return	FALSE;
}


void 	get_pos_bones(const vertBoned1W &v, Fvector& p, CKinematics* Parent )
{
	const Fmatrix& xform	= Parent->LL_GetBoneInstance((u16)v.matrix).mRenderTransform; 
	xform.transform_tiny	( p, v.P );
}

void 	get_pos_bones(const vertBoned2W &vert, Fvector& p, CKinematics* Parent )
{
	Fvector		P0,P1;
	
	Fmatrix& xform0			= Parent->LL_GetBoneInstance( vert.matrix0 ).mRenderTransform; 
	Fmatrix& xform1			= Parent->LL_GetBoneInstance( vert.matrix1 ).mRenderTransform; 
	xform0.transform_tiny	( P0, vert.P );
	xform1.transform_tiny	( P1, vert.P );
	p.lerp					( P0, P1, vert.w );
}

void 	get_pos_bones(const vertBoned3W &vert, Fvector& p, CKinematics* Parent )
{
		Fmatrix& M0		= Parent->LL_GetBoneInstance( vert.m[0] ).mRenderTransform;
        Fmatrix& M1		= Parent->LL_GetBoneInstance( vert.m[1] ).mRenderTransform;
        Fmatrix& M2		= Parent->LL_GetBoneInstance( vert.m[2] ).mRenderTransform;

		Fvector	P0,P1,P2;
		M0.transform_tiny(P0, vert.P); P0.mul(vert.w[0]);
        M1.transform_tiny(P1, vert.P); P1.mul(vert.w[1]);
        M2.transform_tiny(P2, vert.P); P2.mul(1.0f-vert.w[0]-vert.w[1]);

		p			= P0;
		p.add		(P1);
		p.add		(P2);
}
void 	get_pos_bones(const vertBoned4W &vert, Fvector& p, CKinematics* Parent )
{
		Fmatrix& M0		= Parent->LL_GetBoneInstance( vert.m[0] ).mRenderTransform;
        Fmatrix& M1		= Parent->LL_GetBoneInstance( vert.m[1] ).mRenderTransform;
        Fmatrix& M2		= Parent->LL_GetBoneInstance( vert.m[2] ).mRenderTransform;
		Fmatrix& M3		= Parent->LL_GetBoneInstance( vert.m[3] ).mRenderTransform;

		Fvector	P0,P1,P2,P3;
		M0.transform_tiny(P0, vert.P); P0.mul(vert.w[0]);
        M1.transform_tiny(P1, vert.P); P1.mul(vert.w[1]);
		M2.transform_tiny(P2, vert.P); P2.mul(vert.w[2]);
        M3.transform_tiny(P3,vert.P); P3.mul(1.0f-vert.w[0]-vert.w[1]-vert.w[2]);
		
		p			= P0;
		p.add		(P1);
		p.add		(P2);
		p.add		(P3);
}

//-----------------------------------------------------------------------------------------------------
// Wallmarks
//-----------------------------------------------------------------------------------------------------
#include "cl_intersect.h"
BOOL	CSkeletonX::_PickBoneSoft1W	(IKinematics::pick_result &r, float dist, const Fvector& S, const Fvector& D, u16* indices, CBoneData::FacesVec& faces)
{
		return pick_bone<vertBoned1W>( Vertices1W, Parent, r, dist, S, D, indices, faces);
}

BOOL CSkeletonX::_PickBoneSoft2W	(IKinematics::pick_result &r, float dist, const Fvector& S, const Fvector& D, u16* indices, CBoneData::FacesVec& faces)
{
		return pick_bone<vertBoned2W>( Vertices2W, Parent,r, dist, S, D, indices, faces);
}

BOOL CSkeletonX::_PickBoneSoft3W	(IKinematics::pick_result &r, float dist, const Fvector& S, const Fvector& D, u16* indices, CBoneData::FacesVec& faces)
{
		return pick_bone<vertBoned3W>( Vertices3W, Parent, r, dist, S, D, indices, faces);
}

BOOL CSkeletonX::_PickBoneSoft4W	(IKinematics::pick_result &r, float dist, const Fvector& S, const Fvector& D, u16* indices, CBoneData::FacesVec& faces)
{
		return pick_bone<vertBoned4W>( Vertices4W, Parent, r, dist, S, D, indices, faces);
}
/*
BOOL	CSkeletonX::_PickBoneSoft1W	(Fvector& normal, float& dist, const Fvector& S, const Fvector& D, u16* indices, CBoneData::FacesVec& faces)
{
	VERIFY				(*Vertices1W);
	bool intersect		= FALSE;
	for (CBoneData::FacesVecIt it=faces.begin(); it!=faces.end(); it++){
		Fvector			p[3];
		u32 idx			= (*it)*3;
		for (u32 k=0; k<3; k++){
			vertBoned1W& vert		= Vertices1W[indices[idx+k]];
			get_pos_bones(vert, p[k], Parent);
		}
		float u,v,range	= flt_max;
		if (CDB::TestRayTri(S,D,p,u,v,range,true)&&(range<dist)){
			normal.mknormal(p[0],p[1],p[2]);
			dist		= range;
			intersect	= TRUE;
		}
	}
	return intersect;
}

BOOL CSkeletonX::_PickBoneSoft2W	(Fvector& normal, float& dist, const Fvector& S, const Fvector& D, u16* indices, CBoneData::FacesVec& faces)
{
	VERIFY				(*Vertices2W);
	bool intersect		= FALSE;
	for (CBoneData::FacesVecIt it=faces.begin(); it!=faces.end(); it++){
		Fvector			p[3];
		u32 idx			= (*it)*3;
		for (u32 k=0; k<3; k++){
			vertBoned2W& vert		= Vertices2W[indices[idx+k]];
			get_pos_bones(vert, p[k], Parent);
		}
		float u,v,range	= flt_max;
		if (CDB::TestRayTri(S,D,p,u,v,range,true)&&(range<dist)){
			normal.mknormal(p[0],p[1],p[2]);
			dist		= range;
			intersect	= TRUE;
		}
	}
	return intersect;
}
*/
// Fill Vertices
static void get_bones(const vertBoned1W& v, u16 (&bone_id)[4], float (&weight)[4])
{
	bone_id[0]				= u16(v.matrix);
	weight[0]				= 1.f;
}
static void get_bones(const vertBoned2W& v, u16 (&bone_id)[4], float (&weight)[4])
{
	bone_id[0]				= v.matrix0;
	bone_id[1]				= v.matrix1;
	weight[0]				= 1.f-v.w;
	weight[1]				= v.w;
}
static void get_bones(const vertBoned3W& v, u16 (&bone_id)[4], float (&weight)[4])
{
	for (u32 i=0; i<3; i++)	bone_id[i]	= v.m[i];
	weight[0]				= v.w[0];
	weight[1]				= v.w[1];
	weight[2]				= 1.f-v.w[0]-v.w[1];
}
static void get_bones(const vertBoned4W& v, u16 (&bone_id)[4], float (&weight)[4])
{
	for (u32 i=0; i<4; i++)	bone_id[i]	= v.m[i];
	for (u32 i=0; i<3; i++)	weight[i]	= v.w[i];
	weight[3]				= 1.f-v.w[0]-v.w[1]-v.w[2];
}

template <typename vertex_type>
static void fill_vertices(const vertex_type* vertices, CKinematics* Parent, const Fmatrix& view, CSkeletonWallmark& wm, const Fvector& normal, float size, const u16* indices, const CBoneData::FacesVec& faces)
{
	for (u32 face=0; face<faces.size(); face++){
		Fvector			p[3];
		const u16*		corner	= indices+u32(faces[face])*3;
		CSkeletonWallmark::WMFace F = {};
		for (u32 k=0; k<3; k++){
			const vertex_type& vert	= vertices[corner[k]];
			F.vert[k].set			(vert.P);
			get_bones				(vert,F.bone_id[k],F.weight[k]);
			get_pos_bones			(vert,p[k],Parent);
			// the heavy ones first: RenderWallmark stops at the first that has no weight
			for (u32 i=1; i<4; i++)
				for (u32 j=i; j>0 && F.weight[k][j]>F.weight[k][j-1]; j--){
					std::swap		(F.weight[k][j],F.weight[k][j-1]);
					std::swap		(F.bone_id[k][j],F.bone_id[k][j-1]);
				}
		}
		Fvector test_normal;
		test_normal.mknormal	(p[0],p[1],p[2]);
		if (test_normal.dotproduct(normal)<EPS || !CDB::TestSphereTri(wm.ContactPoint(),size,p))
			continue;
		for (u32 k=0; k<3; k++){
			Fvector				UV;
			view.transform_tiny	(UV,p[k]);
			F.uv[k].set			((1+UV.x)*.5f,(1-UV.y)*.5f);
		}
		wm.m_Faces.push_back	(F);
	}
}

void CSkeletonX::_FillVertices(const Fmatrix& view, CSkeletonWallmark& wm, const Fvector& normal, float size, u16 bone_id, u32 iBase)
{
	VERIFY					(Parent&&(ChildIDX!=u16(-1)));
	const CBoneData::FacesVec&	faces	= Parent->LL_GetData(bone_id).child_faces[ChildIDX];
	const u16*				indices	= *m_Indices+iBase;
	if		(*Vertices1W)	fill_vertices(*Vertices1W,Parent,view,wm,normal,size,indices,faces);
	else if	(*Vertices2W)	fill_vertices(*Vertices2W,Parent,view,wm,normal,size,indices,faces);
	else if	(*Vertices3W)	fill_vertices(*Vertices3W,Parent,view,wm,normal,size,indices,faces);
	else if	(*Vertices4W)	fill_vertices(*Vertices4W,Parent,view,wm,normal,size,indices,faces);
}

void CSkeletonX::_DuplicateIndices(const char* N, IReader *data)
{
	//	We will have trouble with container since don't know were to take readable indices
	VERIFY(!data->find_chunk(OGF_ICONTAINER));
	//	Index buffer replica since we can't read from index buffer in DX10
	//ref_smem<u16>			Indices;
	R_ASSERT			(data->find_chunk(OGF_INDICES));
	u32 iCount			= data->r_u32();

	u32 size				= iCount*2;
	u32 crc					= crc32( data->pointer(), size);
	m_Indices.create		( crc, iCount, (u16*)data->pointer());
}
