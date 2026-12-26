#pragma once
#include "../../xrEngine/bone.h"
#include "../../xrEngine/EnnumerateVertices.h"
class IKinematics;
typedef void (*UpdateCallback)(IKinematics*);
// lays out bones as CKinematics does : once for a time, the callbacks are called, a chain apart from them goes on copies
class IKinematics { public: struct B { std::string name; CBoneData d; CBoneInstance i; Fmatrix local; xr_vector<Fvector> tris; }; xr_vector<B> b; xr_map<std::string,u16> ids; u32 time; UpdateCallback update; int count; IKinematics() : time(0), update(0), count(0) {}
 u16 LL_BoneID(LPCSTR n) { auto i = ids.find(n); return i == ids.end() ? u16(-1) : i->second; } u16 LL_BoneCount() { return u16(b.size()); } BOOL LL_GetBoneVisible(u16) { return TRUE; } u64 LL_GetBonesVisible() { return 1; }
 Fmatrix& LL_GetTransform(u16 i) { return b[i].i.mTransform; } CBoneInstance& LL_GetBoneInstance(u16 i) { return b[i].i; } CBoneData& LL_GetData(u16 i) { return b[i].d; } void EnumBoneVertices(SEnumVerticesCallback& C, u16 i) { for (auto const& v : b[i].tris) C(v); }
 UpdateCallback GetUpdateCallback() { return update; } void SetUpdateCallback(UpdateCallback c) { update = c; } void CalculateBones_Invalidate() { time = 0; }
 void CalculateBones(BOOL exact = FALSE) { if (Device.dwTimeGlobal == time) return; if (!exact && (Device.dwTimeGlobal < time + 100)) return; time = Device.dwTimeGlobal; ++count; for (auto& x : b) { x.i.mTransform = x.d.parent == BI_NONE ? x.local : Fmatrix().mul_43(b[x.d.parent].i.mTransform, x.local); if (x.i.cb) x.i.cb(&x.i); } if (update) update(this); }
 void chain(Fmatrix& r, u16 i, bool ignore) { CBoneInstance c = b[i].i; if (b[i].d.parent == BI_NONE) c.mTransform = b[i].local; else { Fmatrix p; chain(p, b[i].d.parent, ignore); c.mTransform.mul_43(p, b[i].local); } if (!ignore && c.cb) c.cb(&c); r = c.mTransform; }
 void Bone_GetAnimPos(Fmatrix& r, u16 i, u8, bool ignore) { chain(r, i, ignore); } };
struct vis { u32 hom_frame; }; struct IRenderVisual { IKinematics* k; vis v; IKinematics* dcast_PKinematics() { return k; } vis& getVisData() { return v; } };
