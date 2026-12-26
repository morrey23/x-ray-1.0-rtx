#pragma once
#define BI_NONE u16(-1)
struct CBoneData { Fmatrix bind_transform, m2b_transform; u16 parent; };
class CBoneInstance { public: Fmatrix mTransform; BoneCallback cb; void* p; CBoneInstance() : cb(0), p(0) { mTransform.identity(); } void* callback_param() { return p; } BoneCallback callback() { return cb; } void set_callback(int, BoneCallback c, void* x) { cb = c; p = x; } };
