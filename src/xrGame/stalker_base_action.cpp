////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_base_action.cpp
//	Created 	: 25.03.2004
//  Modified 	: 27.09.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker base action
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_base_action.h"
#include "ai/stalker/ai_stalker.h"
#include "script_game_object.h"
#include "stalker_animation_manager.h"
#include "stalker_planner.h"
#include "ai/stalker/ai_stalker_space.h" 
#include "stalker_movement_manager.h"
#include "sight_manager.h"
#include "inventory.h"
#include "weapon.h"

using namespace StalkerSpace;

CStalkerActionBase::CStalkerActionBase		(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object,action_name)
{
}

void CStalkerActionBase::initialize			()
{
	inherited::initialize							();
	object().animation().clear_script_animations	();
	object().brain().affect_cover					(false);
}

void CStalkerActionBase::execute			()
{
	inherited::execute								();
}

void CStalkerActionBase::finalize			()
{
	inherited::finalize								();
	object().animation().clear_script_animations	();
}

// He runs as fast as he can and does not fire. The weapon stays where it is, in his hands or on his back,
// he puts it on his back only if there is no motion for the one who holds it
void CStalkerActionBase::sprint				()
{
	CInventoryItem		*item = object().inventory().ActiveItem();
	CWeapon				*weapon = smart_cast<CWeapon*>(item);
	bool const			can_sprint = object().animation().can_sprint();
	if (weapon)
		object().CObjectHandler::set_goal			(weapon->strapped_mode() || !can_sprint ? eObjectActionStrapped : eObjectActionIdle,item);
	else
		object().CObjectHandler::set_goal			(eObjectActionIdle,item ? object().best_weapon() : 0);

	object().movement().set_body_state				(eBodyStateStand);
	object().movement().set_movement_type			(eMovementTypeRun);
	object().movement().set_mental_state			(can_sprint ? eMentalStatePanic : eMentalStateDanger);
	object().sight().setup							(CSightAction(SightManager::eSightTypePathDirection));
}
