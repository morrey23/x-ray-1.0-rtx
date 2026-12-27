////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_property_evaluators.cpp
//	Created 	: 25.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker property evaluators classes
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_property_evaluators.h"
#include "ai/stalker/ai_stalker.h"
#include "stalker_decision_space.h"
#include "script_game_object.h"
#include "inventory.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "memory_manager.h"
#include "visual_memory_manager.h"
#include "item_manager.h"
#include "enemy_manager.h"
#include "danger_manager.h"
#include "ai_space.h"
#include "ai/stalker/ai_stalker.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "alife_human_brain.h"
#include "actor.h"
#include "actor_memory.h"
#include "stalker_movement_manager.h"
#include "agent_manager.h"
#include "agent_enemy_manager.h"
#include "agent_member_manager.h"
#include "agent_plan_manager.h"
#include "cover_point.h"
#include "level_graph.h"
#include "cover_point.h"
#include "level_graph.h"
#include "stalker_animation_manager.h"
#include "weapon.h"
#include "stalker_combat_actions.h"

using namespace StalkerDecisionSpace;

typedef CStalkerPropertyEvaluator::_value_type _value_type;

const float wounded_enemy_reached_distance	= 3.f;

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorALife
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorALife::CStalkerPropertyEvaluatorALife	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorALife::evaluate	()
{
	return			(!!ai().get_alife());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorAlive
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorAlive::CStalkerPropertyEvaluatorAlive	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorAlive::evaluate	()
{
	return			(!!object().g_Alive());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorItems
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorItems::CStalkerPropertyEvaluatorItems	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorItems::evaluate	()
{
	return			(!!m_object->memory().item().selected());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorEnemies
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorEnemies::CStalkerPropertyEvaluatorEnemies	(
	CAI_Stalker *object, 
	LPCSTR evaluator_name, 
	u32 time_to_wait,
	const bool *dont_wait
) : 
	inherited	(object ? object->lua_game_object() : 0,evaluator_name)
{
	m_time_to_wait	= time_to_wait;
	m_dont_wait		= dont_wait;
}

_value_type CStalkerPropertyEvaluatorEnemies::evaluate	()
{
	if (m_object->memory().enemy().selected())
		return			(true);

	if (m_dont_wait && *m_dont_wait)
		return			(false);

	if (Device.dwTimeGlobal < m_object->memory().enemy().last_enemy_time() + m_time_to_wait)
		return			(true);

	// the scripts call him back to his work when there are no enemies
	return				(m_time_to_wait && m_object->should_search_body());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorSeeEnemy
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorSeeEnemy::CStalkerPropertyEvaluatorSeeEnemy	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorSeeEnemy::evaluate	()
{
	const CEntityAlive	*enemy = m_object->memory().enemy().selected();
	return				(enemy && m_object->memory().visual().visible_now(enemy) && !m_object->avoids_enemy() && !m_object->agent_manager().plan().holds_fire(m_object));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorEnemySeeMe
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorEnemySeeMe::CStalkerPropertyEvaluatorEnemySeeMe	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorEnemySeeMe::evaluate	()
{
	// a sniper takes his place first and fires from there, also when nobody has noticed him
	if (m_object->sniper() && !m_storage->property(eWorldPropertyInCover))
		return				(true);

	// the one whose turn to go back is does not stay for a good shot
	return					(m_object->enemies_see_me() || m_object->under_fire() || m_object->agent_manager().plan().withdraws(m_object));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorItemToKill
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorItemToKill::CStalkerPropertyEvaluatorItemToKill	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorItemToKill::evaluate	()
{
	return				(!!m_object->item_to_kill());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorItemCanKill
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorItemCanKill::CStalkerPropertyEvaluatorItemCanKill	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorItemCanKill::evaluate	()
{
	return				(m_object->item_can_kill());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorFoundItemToKill
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorFoundItemToKill::CStalkerPropertyEvaluatorFoundItemToKill	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorFoundItemToKill::evaluate	()
{
	return				(m_object->remember_item_to_kill());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorFoundAmmo
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorFoundAmmo::CStalkerPropertyEvaluatorFoundAmmo	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorFoundAmmo::evaluate	()
{
	return				(m_object->remember_ammo());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorReadyToKillSmartCover
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorReadyToKillSmartCover::CStalkerPropertyEvaluatorReadyToKillSmartCover	(CAI_Stalker *object, LPCSTR evaluator_name, u32 min_ammo_count) :
	inherited		(object, evaluator_name, min_ammo_count)
{
}

_value_type CStalkerPropertyEvaluatorReadyToKillSmartCover::evaluate	()
{
//	if (m_object->movement().current_params().cover() && !m_object->movement().current_params().cover()->can_fire())
//		return		(true);

	return			(inherited::evaluate());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorReadyToKill
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorReadyToKill::CStalkerPropertyEvaluatorReadyToKill	(CAI_Stalker *object, LPCSTR evaluator_name, u32 min_ammo_count) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name),
	m_min_ammo_count(min_ammo_count)
{
}

_value_type CStalkerPropertyEvaluatorReadyToKill::evaluate	()
{
	if (!m_object->ready_to_kill())
		return		(false);

	if (!m_min_ammo_count)
		return		(true);

	VERIFY			(m_object->best_weapon());
	CWeapon&		best_weapon = smart_cast<CWeapon&>(*m_object->best_weapon());
	if (best_weapon.GetAmmoElapsed() <= (int)m_min_ammo_count) {
		if (best_weapon.GetAmmoMagSize() <= (int)m_min_ammo_count)
			return	(best_weapon.GetState() != CWeapon::eReload);
		else
			return	(false);
	}

	return			(best_weapon.GetState() != CWeapon::eReload);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorReadyToDetour
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorReadyToDetour::CStalkerPropertyEvaluatorReadyToDetour	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorReadyToDetour::evaluate	()
{
	return				(m_object->ready_to_detour());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorAnomaly
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorAnomaly::CStalkerPropertyEvaluatorAnomaly	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorAnomaly::evaluate	()
{
	if (!m_object->undetected_anomaly())
		return			(false);

	if (!m_object->memory().enemy().selected())
		return			(true);

	return				(!m_object->panic());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorInsideAnomaly
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorInsideAnomaly::CStalkerPropertyEvaluatorInsideAnomaly	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorInsideAnomaly::evaluate	()
{
	if (!m_object->inside_anomaly())
		return			(false);

	if (!m_object->memory().enemy().selected())
		return			(true);

	return				(!m_object->panic());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorPanic
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorPanic::CStalkerPropertyEvaluatorPanic	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited			(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorPanic::evaluate	()
{
	// a throw, a blow and a wound that has stopped him are played to the end, a smart cover is left at once
	if (m_storage->property(eWorldPropertyStartedToThrowGrenade) || m_storage->property(eWorldPropertyStartedToAttackMelee) || m_storage->property(eWorldPropertyStartedToKneel) || m_object->critically_wounded())
		return			(false);

	// at first he only cowers
	if (m_storage->property(eWorldPropertyStartedToCower) || m_object->should_cower())
		return			(false);

	// the squad has broken away, its people go to far covers
	return				((m_object->agent_manager().plan().current_plan() == CAgentPlanManager::ePlanRest) || m_object->panic());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorSmartTerrainTask
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorSmartTerrainTask::CStalkerPropertyEvaluatorSmartTerrainTask	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited			(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorSmartTerrainTask::evaluate	()
{
	if (!ai().get_alife())
		return			(false);

	CSE_ALifeHumanAbstract		*stalker = smart_cast<CSE_ALifeHumanAbstract*>(ai().alife().objects().object(m_object->ID(), true));
	if (!stalker)
		return					(false);

	VERIFY						(stalker);
	stalker->brain().select_task();
	return						(stalker->m_smart_terrain_id != 0xffff);
}


//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorEnemyReached
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorEnemyReached::CStalkerPropertyEvaluatorEnemyReached	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorEnemyReached::evaluate	()
{
	const CEntityAlive			*enemy = object().memory().enemy().selected();
	if (!enemy)
		return					(false);

	ALife::_OBJECT_ID			processor_id = object().agent_manager().enemy().wounded_processor(enemy);
	if (processor_id != object().ID())
		return					(false);

	return						((object().Position().distance_to_sqr(enemy->Position()) <= _sqr(wounded_enemy_reached_distance)));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorPlayerOnThePath
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorPlayerOnThePath::CStalkerPropertyEvaluatorPlayerOnThePath	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorPlayerOnThePath::evaluate	()
{
	const CEntityAlive			*enemy = object().memory().enemy().selected();
	if (!enemy)
		return					(false);

	if (!object().is_relation_enemy(Actor()))
		return					(false);

	if (!m_object->memory().visual().visible_now(Actor()))
		return					(false);

	return						(object().movement().is_object_on_the_way(Actor(),2.f));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorCriticallyWounded
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorCriticallyWounded::CStalkerPropertyEvaluatorCriticallyWounded	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorCriticallyWounded::evaluate	()
{
	return						(
		m_storage->property(eWorldPropertyStartedToKneel) || m_storage->property(eWorldPropertyStartedToCower) || m_storage->property(eWorldPropertyStartedToGrope) ||
		object().critically_wounded() || object().should_cower() || object().should_grope()
	);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldKneel
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldKneel::CStalkerPropertyEvaluatorShouldKneel	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldKneel::evaluate	()
{
	return						(m_storage->property(eWorldPropertyStartedToKneel) || object().should_kneel());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldCower
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldCower::CStalkerPropertyEvaluatorShouldCower	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldCower::evaluate	()
{
	return						(m_storage->property(eWorldPropertyStartedToCower) || object().should_cower());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldGrope
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldGrope::CStalkerPropertyEvaluatorShouldGrope	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldGrope::evaluate	()
{
	return						(m_storage->property(eWorldPropertyStartedToGrope) || object().should_grope());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorEnemyCriticallyWounded
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorEnemyCriticallyWounded::CStalkerPropertyEvaluatorEnemyCriticallyWounded	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited		(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorEnemyCriticallyWounded::evaluate	()
{
	const CEntityAlive			*enemy = object().memory().enemy().selected();
	if (!enemy)
		return					(false);

	if (enemy->stunned())
		return					(true);

	const CAI_Stalker			*enemy_stalker = smart_cast<const CAI_Stalker*>(enemy);
	if (!enemy_stalker)
		return					(false);

	return						(const_cast<CAI_Stalker*>(enemy_stalker)->critically_wounded());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldThrowGrenade
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldThrowGrenade::CStalkerPropertyEvaluatorShouldThrowGrenade	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldThrowGrenade::evaluate	()
{

	if (m_storage->property(eWorldPropertyStartedToThrowGrenade))
		return					(true);

	if (m_storage->property(eWorldPropertyStartedToLaunchGrenade))
		return					(false);

	if (!m_storage->property(eWorldPropertyInCover) && !m_storage->property(eWorldPropertyPositionHolded) && !m_storage->property(eWorldPropertyEnemyDetoured))
		return					(false);

	// he does it himself and does not leave the pose
	const CStalkerCombatActionSmartCover	*action = object().smart_cover_action();
	if (action && action->can_throw_grenade())
		return					(false);

	return						(object().should_throw_grenade());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldJumpOver
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldJumpOver::CStalkerPropertyEvaluatorShouldJumpOver	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldJumpOver::evaluate	()
{
	if (m_storage->property(eWorldPropertyStartedToJumpOver))
		return					(true);

	return						(object().find_hurdle());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldAttackMelee
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldAttackMelee::CStalkerPropertyEvaluatorShouldAttackMelee	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldAttackMelee::evaluate	()
{
	if (m_storage->property(eWorldPropertyStartedToAttackMelee))
		return					(true);

	if (m_storage->property(eWorldPropertyStartedToThrowGrenade) || m_storage->property(eWorldPropertyStartedToJumpOver) || object().critically_wounded())
		return					(false);

	return						(object().should_attack_melee());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldAttackClose
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldAttackClose::CStalkerPropertyEvaluatorShouldAttackClose	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldAttackClose::evaluate	()
{
	if (m_storage->property(eWorldPropertyStartedToAttackClose))
		return					(true);

	if (m_storage->property(eWorldPropertyStartedToThrowGrenade) || m_storage->property(eWorldPropertyStartedToJumpOver) || m_storage->property(eWorldPropertyStartedToAttackMelee) || m_storage->property(eWorldPropertyStartedToLaunchGrenade) || object().critically_wounded())
		return					(false);

	// while he gets up his chance is over
	if (m_storage->property(eWorldPropertyStartedToLieDown) || m_storage->property(eWorldPropertyStartedToHeal))
		return					(false);

	return						(object().should_attack_close());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldLaunchGrenade
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldLaunchGrenade::CStalkerPropertyEvaluatorShouldLaunchGrenade	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldLaunchGrenade::evaluate	()
{
	if (m_storage->property(eWorldPropertyStartedToLaunchGrenade))
		return					(true);

	if (m_storage->property(eWorldPropertyStartedToThrowGrenade) || m_storage->property(eWorldPropertyStartedToJumpOver) || m_storage->property(eWorldPropertyStartedToAttackMelee) || m_storage->property(eWorldPropertyStartedToAttackClose) || object().critically_wounded())
		return					(false);

	// it is not worth getting up
	if (m_storage->property(eWorldPropertyStartedToLieDown))
		return					(false);

	return						(object().should_launch_grenade());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldHelpWounded
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldHelpWounded::CStalkerPropertyEvaluatorShouldHelpWounded	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldHelpWounded::evaluate	()
{
	return						(object().agent_manager().plan().helper() == &object());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldSearchBody
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldSearchBody::CStalkerPropertyEvaluatorShouldSearchBody	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldSearchBody::evaluate	()
{
	return						(object().should_search_body());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldDragWounded
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldDragWounded::CStalkerPropertyEvaluatorShouldDragWounded	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldDragWounded::evaluate	()
{
	const CAgentPlanManager		&plan = object().agent_manager().plan();
	return						((plan.helper() == &object()) && plan.drag_cover());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldHeal
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldHeal::CStalkerPropertyEvaluatorShouldHeal	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldHeal::evaluate	()
{
	if (m_storage->property(eWorldPropertyStartedToHeal))
		return					(!object().healing_disturbed());

	if (
		m_storage->property(eWorldPropertyStartedToThrowGrenade) ||
		m_storage->property(eWorldPropertyStartedToLaunchGrenade) ||
		m_storage->property(eWorldPropertyStartedToJumpOver) ||
		m_storage->property(eWorldPropertyStartedToAttackMelee) ||
		m_storage->property(eWorldPropertyStartedToKneel) ||
		m_storage->property(eWorldPropertyStartedToCower)
	)
		return					(false);

	// in his cover, there where he has fled to, or behind the first corner on his way : he may flee till the end of the fight
	bool const					arrived = m_storage->property(eWorldPropertyInCover) || (object().retreating() && object().movement().path_completed());
	if (!arrived && !object().retreating())
		return					(false);

	// the one who has the enemy before him fires at him
	const CEntityAlive			*enemy = object().memory().enemy().selected();
	return						((!enemy || !object().memory().visual().visible_now(enemy)) && object().should_heal() && (arrived || !object().exposed()));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorInSmartCover
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorInSmartCover::CStalkerPropertyEvaluatorInSmartCover	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name),
	m_last_time					(0)
{
}

_value_type CStalkerPropertyEvaluatorInSmartCover::evaluate	()
{
	const CEntityAlive			*enemy = object().memory().enemy().selected();
	if (!enemy)
		return					(false);

	// he ends what he has begun, and the one who has just left a pose does not take another one at once
	static u32 const			s_pause = 1500;
	const CStalkerCombatActionSmartCover	*action = object().smart_cover_action();
	if (action) {
		m_last_time				= Device.dwTimeGlobal;
		if (action->stays())
			return				(true);
	}
	else if (m_last_time && (Device.dwTimeGlobal < m_last_time + s_pause))
		return					(false);

	if (!m_storage->property(eWorldPropertyInCover) || !object().current_best_cover())
		return					(false);

	CMemoryInfo					mem_object = object().memory().memory(enemy);
	return						(mem_object.m_object && object().best_loophole(*object().current_best_cover(),mem_object.m_object_params.m_position));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorTooFarToKillEnemy
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorTooFarToKillEnemy::CStalkerPropertyEvaluatorTooFarToKillEnemy	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorTooFarToKillEnemy::evaluate	()
{
	if (!object().memory().enemy().selected())
		return					(false);

	if (!object().best_weapon())
		return					(false);

	CMemoryInfo					mem_object = object().memory().memory(object().memory().enemy().selected());
	return						(object().too_far_to_kill_enemy(mem_object.m_object_params.m_position));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorLowCover
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorLowCover::CStalkerPropertyEvaluatorLowCover	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited					(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorLowCover::evaluate	()
{
	return						(false);

}
