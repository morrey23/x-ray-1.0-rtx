#pragma once
#include "../xrEngine/xr_object.h"
class CAI_Stalker;
class CWeapon : public CObject { public: enum { eIdle, eShowing, eHiding, eReload }; int state; CAI_Stalker* man; Fmatrix off, strap; u32 frame; int GetState() const { return state; } bool IsHidden() const { return false; } void UpdateXForm(); void ForceUpdateXForm() { frame = u32(-1); UpdateXForm(); } };
