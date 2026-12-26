#pragma once
#include "../Include/xrRender/Kinematics.h"
class CObject { public: shared_str name; IRenderVisual* v; Fmatrix x; shared_str const& cNameVisual() const { return name; } IRenderVisual* Visual() const { return v; } Fmatrix& XFORM() { return x; } Fmatrix const& XFORM() const { return x; } Fvector const& Position() const { return x.c; } };
