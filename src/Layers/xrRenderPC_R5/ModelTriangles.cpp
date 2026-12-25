#include "stdafx.h"
#include "ModelTriangles.h"
#include "LevelTriangles.h"
#include "Layers/xrRender/FVisual.h"
#include "Layers/xrRender/FProgressive.h"
#include "Layers/xrRender/SkeletonX.h"

bool SModelTriangles::Find(const dxRender_Visual* visual)
{
    const Fvisual* usual = dynamic_cast<const Fvisual*>(visual);
    skeleton = dynamic_cast<const CSkeletonX*>(visual);
    if (!skeleton || !usual || !usual->vCount || skeleton->RenderMode == CSkeletonX::RM_SKINNING_SOFT)
        return false;

    key = usual->vb;
    corner_count = usual->vCount;
    is_rigid = skeleton->RenderMode == CSkeletonX::RM_SINGLE;
    bone_count = is_rigid ? 1 : skeleton->RMS_bonecount;
    indices = *skeleton->m_Indices;
    index_count = usual->iCount;
    first = 0;
    count = usual->dwPrimitives * 3;
    details = nullptr;
    if (const FProgressive* progressive = dynamic_cast<const FProgressive*>(usual))
    {
        details = &progressive->nSWI;
        first = details->sw[0].offset;
        count = details->sw[0].num_tris * 3;
    }
    return indices != nullptr;
}

template <class T>
static void SetCorner(SModelTriangles::SCorner& to, const T& from, u32 bones, u32 weights)
{
// rounded as the vertices of DX11 are, q_N in FSkinned.cpp
#define PACK(v)                                                                                                \
    color_rgba(clampr(iFloor(((v).x + 1.f) * 127.5f), 0, 255), clampr(iFloor(((v).y + 1.f) * 127.5f), 0, 255), \
        clampr(iFloor(((v).z + 1.f) * 127.5f), 0, 255), 0)
    to.P = from.P;
    to.N = PACK(from.N);
    to.T = PACK(from.T);
    to.B = PACK(from.B);
    to.place.set(from.u, from.v);
    to.bones = bones;
    to.weights = weights;
#undef PACK
}

void SModelTriangles::GetCorners(xr_vector<SCorner>& corners) const
{
    corners.resize(corner_count);
    for (u32 i = 0; i < corner_count; ++i)
    {
        SCorner& to = corners[i];
// the weights are rounded as the picture has them
#define WEIGHT(w) u32(clampr(iFloor((w) * 255.f + .5f), 0, 255))
        switch (skeleton->RenderMode)
        {
        case CSkeletonX::RM_SINGLE:
        {
            SetCorner(to, skeleton->Vertices1W[i], 0, 0);
            break;
        }
        case CSkeletonX::RM_SKINNING_1B:
        {
            const vertBoned1W& from = skeleton->Vertices1W[i];
            SetCorner(to, from, from.matrix << 24, 0);
            break;
        }
        case CSkeletonX::RM_SKINNING_2B:
        {
            const vertBoned2W& from = skeleton->Vertices2W[i];
            SetCorner(to, from, from.matrix1 | from.matrix0 << 24, WEIGHT(from.w));
            break;
        }
        case CSkeletonX::RM_SKINNING_3B:
        {
            const vertBoned3W& from = skeleton->Vertices3W[i];
            SetCorner(to, from, from.m[0] | from.m[1] << 8 | from.m[2] << 24, WEIGHT(from.w[0]) | WEIGHT(from.w[1]) << 8);
            break;
        }
        case CSkeletonX::RM_SKINNING_4B:
        {
            const vertBoned4W& from = skeleton->Vertices4W[i];
            SetCorner(to, from, from.m[0] | from.m[1] << 8 | from.m[2] << 16 | from.m[3] << 24,
                WEIGHT(from.w[0]) | WEIGHT(from.w[1]) << 8 | WEIGHT(from.w[2]) << 16);
            break;
        }
        }
#undef WEIGHT
    }
}

void SModelTriangles::GetBent(const Fmatrix& transform, xr_vector<vertRender>& corners) const
{
    xr_vector<SCorner> straight;
    xr_vector<Fmatrix> bones(bone_count);
    GetCorners(straight);
    for (u32 i = 0; i < bone_count; ++i)
        bones[i] = GetBone(i, transform);
    corners.resize(corner_count);
    for (u32 i = 0; i < corner_count; ++i)
    {
        const SCorner& from = straight[i];
        const Fvector normal = GetNormal(from.N);
        vertRender& to = corners[i];
        to.P.set(0.f, 0.f, 0.f);
        to.N.set(0.f, 0.f, 0.f);
        to.u = from.place.x;
        to.v = from.place.y;
        u32 rest = 255;
        for (u32 k = 0; k < 4; ++k)
        {
            const u32 weight = k < 3 ? from.weights >> k * 8 & 0xff : rest;
            if (!weight)
                continue;
            const Fmatrix& bone = bones[from.bones >> k * 8 & 0xff];
            Fvector moved;
            bone.transform_tiny(moved, from.P);
            to.P.mad(moved, weight / 255.f);
            bone.transform_dir(moved, normal);
            to.N.mad(moved, weight / 255.f);
            rest -= _min(weight, rest);
        }
    }
}

Fmatrix SModelTriangles::GetBone(u32 number, const Fmatrix& transform) const
{
    Fmatrix place;
    place.mul_43(transform, skeleton->Parent->LL_GetTransform_R(u16(is_rigid ? skeleton->RMS_boneid : number)));
    return place;
}

void SModelTriangles::GetBones(const Fmatrix& transform, xr_vector<Fvector4>& rows) const
{
    for (u32 i = 0; i < bone_count; ++i)
    {
        const Fmatrix place = GetBone(i, transform);
        rows.push_back(Fvector4().set(place._11, place._21, place._31, place._41));
        rows.push_back(Fvector4().set(place._12, place._22, place._32, place._42));
        rows.push_back(Fvector4().set(place._13, place._23, place._33, place._43));
    }
}
