////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_search_actions.cpp
//	Created 	: 25.03.2004
//  Modified 	: 08.10.2007
//	Author		: Dmitriy Iassenev
//	Description : stalker search enemy action classes
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_search_actions.h"
#include "ai/stalker/ai_stalker.h"
#include "script_game_object.h"
#include "stalker_movement_manager.h"
#include "movement_manager_space.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "member_order.h"
#include "memory_manager.h"
#include "enemy_manager.h"
#include "hit_memory_manager.h"
#include "sight_manager.h"
#include "cover_evaluators.h"
#include "cover_manager.h"
#include "ai_space.h"
#include "stalker_movement_restriction.h"
#include "cover_point.h"
#include "detail_path_manager_space.h"
#include "ai/stalker/ai_stalker_space.h"
#include "stalker_decision_space.h"
#include "memory_space.h"

const float	MIN_AMBUSH_DISTANCE		= 4.f;		// from the place where the enemy has been lost
const float	MIN_AMBUSH_TIME			= 40000.f;	// of the most experienced
const float	MAX_AMBUSH_TIME			= 60000.f;

using namespace StalkerSpace;
using namespace StalkerDecisionSpace;

//////////////////////////////////////////////////////////////////////////
// CStalkerActionReachEnemyLocation
//////////////////////////////////////////////////////////////////////////

CStalkerActionReachEnemyLocation::CStalkerActionReachEnemyLocation(
		CAI_Stalker *object,
		CPropertyStorage *combat_storage,
		LPCSTR action_name
	) :
	inherited			(object,action_name),
	m_combat_storage	(combat_storage)
{
}

void CStalkerActionReachEnemyLocation::initialize		()
{
	inherited::initialize				();
	object().movement().set_desired_direction		(0);
	object().movement().set_path_type				(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type		(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state			(eMentalStateDanger);
	object().movement().set_body_state				(object().movement().body_state());	// the one who has stolen up goes on like that
	object().movement().set_movement_type			(eMovementTypeWalk);

	aim_ready										();

	object().agent_manager().member().member(m_object).cover(0);

	const MemorySpace::CHitObject		*hit = object().memory().hit().hit(object().memory().enemy().selected());
	if (!hit)
		m_last_hit_time					= 0;
	else
		m_last_hit_time					= hit->m_level_time;
}

void CStalkerActionReachEnemyLocation::finalize		()
{
	inherited::finalize					();
}

void CStalkerActionReachEnemyLocation::execute			()
{
#ifdef TEST_MENTAL_STATE
	VERIFY								((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();

	MemorySpace::CMemoryInfo			mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	const MemorySpace::CHitObject		*hit = object().memory().hit().hit(object().memory().enemy().selected());
	if (hit && hit->m_level_time > m_last_hit_time) {
		m_combat_storage->set_property	(eWorldPropertyLookedOut,		false);
		m_combat_storage->set_property	(eWorldPropertyPositionHolded,	false);
		m_combat_storage->set_property	(eWorldPropertyEnemyDetoured,	false);
		return;
	}

	if (object().movement().path_completed()) {
		if (object().movement().accessible(mem_object.m_object_params.m_level_vertex_id)) {
			object().movement().set_level_dest_vertex	(mem_object.m_object_params.m_level_vertex_id);
		}
		else {
			object().movement().set_nearest_accessible_position	(
				mem_object.m_object_params.m_position,
				mem_object.m_object_params.m_level_vertex_id
			);
		}

		object().sight().setup		(
			CSightAction(
				SightManager::eSightTypePosition,
				Fvector(mem_object.m_object_params.m_position).add(Fvector().set(0.f, .5f, 0.f)),
				true
			)
		);

		if (object().movement().path_completed()) {
			m_storage->set_property		(eWorldPropertyEnemyLocationReached, true);

#ifndef SILENT_COMBAT
			// the one who has stolen up keeps silent
			if (object().movement().body_state() == eBodyStateStand)
				play_start_search_sound	();
#endif // SILENT_COMBAT
		}
	}
	else {
		object().sight().setup		(
			CSightAction(
				SightManager::eSightTypePosition,
				Fvector(mem_object.m_object_params.m_position).add(Fvector().set(0.f, .5f, 0.f)),
				true
			)
		);
	}
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionReachAmbushLocation
//////////////////////////////////////////////////////////////////////////

CStalkerActionReachAmbushLocation::CStalkerActionReachAmbushLocation(CAI_Stalker *object, CPropertyStorage *combat_storage, LPCSTR action_name) :
	inherited			(object,action_name),
	m_combat_storage	(combat_storage)
{
}

void CStalkerActionReachAmbushLocation::initialize					()
{
	inherited::initialize				();

	const MemorySpace::CHitObject		*hit = object().memory().hit().hit(object().memory().enemy().selected());
	if (!hit)
		m_last_hit_time					= 0;
	else
		m_last_hit_time					= hit->m_level_time;
}

void CStalkerActionReachAmbushLocation::finalize					()
{
	inherited::finalize					();
}

void CStalkerActionReachAmbushLocation::execute						()
{
	inherited::execute					();

	MemorySpace::CMemoryInfo			mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	const MemorySpace::CHitObject		*hit = object().memory().hit().hit(object().memory().enemy().selected());
	if (hit && hit->m_level_time > m_last_hit_time) {
		m_combat_storage->set_property	(eWorldPropertyLookedOut,		false);
		m_combat_storage->set_property	(eWorldPropertyPositionHolded,	false);
		m_combat_storage->set_property	(eWorldPropertyEnemyDetoured,	false);
		return;
	}

	object().m_ce_ambush->setup			(mem_object.m_object_params.m_position,mem_object.m_self_params.m_position,MIN_AMBUSH_DISTANCE);
	const CCoverPoint					*point = ai().cover_manager().best_cover(mem_object.m_object_params.m_position,10.f,*object().m_ce_ambush,CStalkerMovementRestrictor(m_object,true));
	if (!point) {
		object().m_ce_ambush->setup		(mem_object.m_object_params.m_position,mem_object.m_self_params.m_position,MIN_AMBUSH_DISTANCE);
		point							= ai().cover_manager().best_cover(mem_object.m_object_params.m_position,30.f,*object().m_ce_ambush,CStalkerMovementRestrictor(m_object,true));
	}

	if (point) {
		object().movement().set_level_dest_vertex	(point->level_vertex_id());
		object().movement().set_desired_position	(&point->position());
	}
	else
		object().movement().set_nearest_accessible_position	();

	if (!object().movement().path_completed())
		return;

	m_storage->set_property				(eWorldPropertyAmbushLocationReached, true);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionHoldAmbushLocation
//////////////////////////////////////////////////////////////////////////

CStalkerActionHoldAmbushLocation::CStalkerActionHoldAmbushLocation	(CAI_Stalker *object, CPropertyStorage *combat_storage, LPCSTR action_name) :
	inherited			(object,action_name),
	m_combat_storage	(combat_storage)
{
}

void CStalkerActionHoldAmbushLocation::initialize					()
{
	inherited::initialize				();

	const MemorySpace::CHitObject		*hit = object().memory().hit().hit(object().memory().enemy().selected());
	if (!hit)
		m_last_hit_time					= 0;
	else
		m_last_hit_time					= hit->m_level_time;

	object().movement().set_body_state	(eBodyStateCrouch);
	set_inertia_time					(iFloor(object().rank_cover()*::Random.randF(MIN_AMBUSH_TIME,MAX_AMBUSH_TIME)));
}

void CStalkerActionHoldAmbushLocation::finalize						()
{
	inherited::finalize					();
}

void CStalkerActionHoldAmbushLocation::execute						()
{
	inherited::execute					();

	MemorySpace::CMemoryInfo			mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	const MemorySpace::CHitObject		*hit = object().memory().hit().hit(object().memory().enemy().selected());
	if (hit && hit->m_level_time > m_last_hit_time) {
		m_combat_storage->set_property	(eWorldPropertyLookedOut,		false);
		m_combat_storage->set_property	(eWorldPropertyPositionHolded,	false);
		m_combat_storage->set_property	(eWorldPropertyEnemyDetoured,	false);
		return;
	}

	// the enemy will come out from where he has been lost, or from where he is heard now. In a pair the other one looks behind
	if (object().agent_manager().plan().sector(&object()) == CAgentPlanManager::eSectorBack)
		look_around						(mem_object.m_object_params.m_position);
	else
		object().sight().setup			(
			CSightAction(
				SightManager::eSightTypePosition,
				Fvector(mem_object.m_object_params.m_position).add(Fvector().set(0.f, .5f, 0.f)),
				true
			)
		);

	if (!completed())
		return;

	// the squad has one memory, the enemy is forgotten when the most experienced of those who fight gives up
	for (const CMemberOrder *member : object().agent_manager().member().combat_members())
		if (member->object().rank_cover() > object().rank_cover())
			return;

	object().memory().enable			(object().memory().enemy().selected(),false);
}
