#pragma once
#include "../../../xrEngine/xr_object.h"
#include "../../weapon.h"
#include "../../IKLimbsController.h"
#include "../../object_handler_space.h"
namespace StalkerSpace { enum EHand { eHandLeft = u32(0), eHandRight, eHandCount }; }
template <class T> T smart_cast(IRenderVisual* v) { return v->k; } template <class T> T smart_cast(CWeapon* w) { return w; }
struct CInventory { CWeapon* w; CWeapon* ActiveItem() const { return w; } };
struct Storage { bool strapped; bool property(int) const { return strapped; } }; struct Planner { Storage m_storage; int id; int current_action_state_id() const { return id; } };
class CObjectHandler { public: Planner p; Planner const& planner() const { return p; } };
class CStalkerAnimationManager;
class CAI_Stalker : public CObject, public CObjectHandler { public: CInventory i; CIKLimbsController legs; CStalkerAnimationManager* a; CInventory const& inventory() const { return i; } CIKLimbsController* character_ik_controller() { return &legs; } struct N { LPCSTR operator*() const { return "man"; } }; N cName() const { return N(); } CStalkerAnimationManager& animation() const { return *a; } };
