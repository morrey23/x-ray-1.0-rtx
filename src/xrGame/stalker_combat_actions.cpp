////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_actions.cpp
//	Created 	: 25.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker combat action classes
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_combat_actions.h"
#include "xr_level_controller.h"
#include "ai/stalker/ai_stalker.h"
#include "script_game_object.h"
#include "stalker_decision_space.h"
#include "inventory.h"
#include "explosive.h"
#include "cover_evaluators.h"
#include "cover_point.h"
#include "cover_manager.h" 
#include "grenade.h"
#include "stalker_movement_restriction.h"
#include "movement_manager_space.h"
#include "detail_path_manager_space.h"
#include "memory_manager.h"
#include "enemy_manager.h"
#include "visual_memory_manager.h"
#include "sight_manager.h"
#include "ai_object_location.h"
#include "stalker_movement_manager.h"
#include "sound_player.h"
#include "stalker_planner.h"
#include "agent_member_manager.h"
#include "agent_location_manager.h"
#include "agent_plan_manager.h"
#include "danger_cover_location.h"
#include "ai/stalker/ai_stalker_space.h"
#include "weapon.h"
#include "danger_manager.h"
#include "detail_path_manager.h"
#include "weaponmagazinedwgrenade.h"
#include "stalker_animation_manager.h"
#include "hit_memory_manager.h"
#include "memory_space.h"
#include "PHMovementControl.h"
#include "CharacterPhysicsSupport.h"
#include "actor.h"
#include "ActorEffector.h"
#include "motion_room.h"
#include "../Include/xrRender/KinematicsAnimated.h"

#define DISABLE_COVER_BEFORE_DETOUR


const float TEMP_DANGER_DISTANCE	= 5.f;
const u32	TEMP_DANGER_INTERVAL	= 120000;

const float	CLOSE_MOVE_DISTANCE		= -10.f;
const float	RUN_TO_COVER_DISTANCE	= 2.f;		// nearer than that he walks

// the sudden attack
const float	RUN_TO_ENEMY_DISTANCE	= 15.f;		// nearer than that he walks
const float	WALK_TO_ENEMY_DISTANCE	= 8.f;		// nearer than that he crouches
const float	SURE_SHOT_DISTANCE		= 4.f;		// of the worst shot
const u32	APPROACH_INTERVAL		= 1500;		// between two searches for a dark way, they cost rays
const float	MIN_DROP_BACK_STEP		= 4.f;		// into the dark, when he has been noticed
const float	MAX_DROP_BACK_STEP		= 15.f;
const u32	MAX_DROP_BACK_TIME		= 12000;	// he is still seen after that, or can not come there, there is nothing left but to fire
const u32	MAX_DROP_BACK_COUNT		= 2;		// the third time he fires

const u32	CROUCH_LOOK_OUT_DELTA	= 5000;
const u32	MAX_LOOK_OUT_TIME		= 4000;		// there is no way to the place, he looks out from where he is
const u32	LOOK_AT_WALL_TIME		= 3000;		// that hides the enemy, then he looks where somebody may come from
const u32	SUPPRESSED_STAY_TIME	= 1000;		// under bullets that pass near him, before he looks for another place
const float	NEAR_STAY_TIME			= 1200.f;	// he fires at the one who comes too near for his weapon, then goes away, of a man of the middle rank

const float	STUNNED_ENEMY_DISTANCE	= 4.f;		// so near he comes to him
const u32	STUNNED_ENEMY_TIME		= 1000;		// if he does not come to himself sooner
const float	MIN_CROUCH_DISTANCE		= 8.f;		// an enemy who is nearer is met standing
const float	MAX_WALK_VALUE			= .6f;		// who thinks of covers more than that always runs to them, a novice walks sometimes
const float	UNDER_FIRE_RUN_FACTOR	= 2.f;		// so many times more often people run to a cover under fire
const float	HIDE_AFTER_HIT_TIME		= 5000.f;	// behind a cover, of a man of the middle rank

// a sniper
const float	CREEP_DISTANCE			= 6.f;
const u32	WATCH_TIME				= 20000;	// at least, before he looks for another place where he may see the enemy

// beasts
const float	STAND_AND_FIRE_TIME		= 1500.f;	// before he backs away again, of a man of the middle rank
const float	AFRAID_STAND_FACTOR		= .3f;		// of it, when he is afraid of the beast
const u32	LOOK_AROUND_TIME		= 6000;		// at least, before he goes to look for a beast that he does not see
const u32	WAIT_FOR_MONSTER_FACTOR	= 3;		// the one who does not hunt lets it come so many times longer

extern const float MIN_SUITABLE_ENEMY_DISTANCE;

using namespace StalkerSpace;
using namespace StalkerDecisionSpace;

typedef CStalkerActionBase::_edge_value_type _edge_value_type;

#ifdef _DEBUG
//#	define SILENT_COMBAT
#endif

//////////////////////////////////////////////////////////////////////////
// CStalkerActionGetItemToKill
//////////////////////////////////////////////////////////////////////////

CStalkerActionGetItemToKill::CStalkerActionGetItemToKill	(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object,action_name)
{
}

void CStalkerActionGetItemToKill::initialize	()
{
	inherited::initialize	();

	object().sound().remove_active_sounds(u32(eStalkerSoundMaskNoHumming));

	object().sight().setup	(CSightAction(object().m_best_found_item_to_kill ? &object().m_best_found_item_to_kill->object() : 0,true));

	object().movement().set_mental_state		(eMentalStateDanger);
}

void CStalkerActionGetItemToKill::finalize	()
{
	inherited::finalize		();

	object().sight().clear	();
	object().sight().setup	(CSightAction(SightManager::eSightTypePathDirection,false));

	if (!object().g_Alive())
		return;

	object().sound().set_sound_mask(0);
}

void CStalkerActionGetItemToKill::execute	()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute		();

	if (!object().m_best_found_item_to_kill)
		return;

	object().movement().set_level_dest_vertex	(object().m_best_found_item_to_kill->object().ai_location().level_vertex_id());
	object().movement().set_desired_position	(&object().m_best_found_item_to_kill->object().Position());
	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_body_state			(object().movement().body_state() == eBodyStateCrouch ? eBodyStateCrouch : eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeWalk);
	object().set_goal							(eObjectActionIdle);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionMakeItemKilling
//////////////////////////////////////////////////////////////////////////

CStalkerActionMakeItemKilling::CStalkerActionMakeItemKilling	(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object,action_name)
{
}

void CStalkerActionMakeItemKilling::initialize	()
{
	inherited::initialize			();

	object().sound().remove_active_sounds	(u32(eStalkerSoundMaskNoHumming));

	object().sight().clear	();
	object().sight().add_action(eSightActionTypeWatchItem,xr_new<CSightControlAction>(1.f,3000,CSightAction(SightManager::eSightTypePathDirection)));
	object().sight().add_action(eSightActionTypeWatchEnemy,xr_new<CSightControlAction>(1.f,3000,CSightAction(SightManager::eSightTypePosition,object().memory().enemy().selected()->Position(),false)));

	object().movement().set_mental_state		(eMentalStateDanger);
}

void CStalkerActionMakeItemKilling::finalize	()
{
	inherited::finalize				();

	object().sight().clear			();
	object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection,false));

	if (!object().g_Alive())
		return;

	object().sound().set_sound_mask		(0);
}

void CStalkerActionMakeItemKilling::execute	()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute				();

	if (!object().m_best_found_ammo)
		return;

	object().movement().set_level_dest_vertex	(object().m_best_found_ammo->object().ai_location().level_vertex_id());
	object().movement().set_desired_position	(&object().m_best_found_ammo->object().Position());
	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeWalk);
	object().sight().action	(eSightActionTypeWatchEnemy).set_vector3d(object().memory().enemy().selected()->Position());
	object().set_goal				(eObjectActionIdle);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionRetreatFromEnemy
//////////////////////////////////////////////////////////////////////////

CStalkerActionRetreatFromEnemy::CStalkerActionRetreatFromEnemy	(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object,action_name),
	m_cover					(0)
{
}

void CStalkerActionRetreatFromEnemy::initialize	()
{
	inherited::initialize	();

	m_cover					= 0;
	if (in_order())
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundBackup);

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_nearest_accessible_position	();
	object().movement().set_movement_type		(eMovementTypeRun);
	object().brain().affect_cover				(false);

	m_storage->set_property						(eWorldPropertyInCover,false);
	m_storage->set_property						(eWorldPropertyLookedOut,false);
	m_storage->set_property						(eWorldPropertyPositionHolded,false);
	m_storage->set_property						(eWorldPropertyEnemyDetoured,false);
}

void CStalkerActionRetreatFromEnemy::finalize	()
{
	inherited::finalize		();

	if (!object().g_Alive())
		return;

	object().sound().set_sound_mask(0);
	// the cover that he has left is near the enemy, he takes one where he is
	object().best_cover_invalidate	();
}

// he does not flee, the squad has broken away after a raid
bool CStalkerActionRetreatFromEnemy::in_order		() const
{
	return								(object().agent_manager().plan().current_plan() == CAgentPlanManager::ePlanRest);
}

void CStalkerActionRetreatFromEnemy::execute		()
{
	static const u32					flee_time = 2500, burst_time = 1300;

	inherited::execute		();

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy)
		return;

	CMemoryInfo							mem_object = object().memory().memory(enemy);
	if (!mem_object.m_object)
		return;

	bool const							goes = m_cover && object().hardly_stands() && (object().Position().distance_to(m_cover->position()) > 1.f);
	if (!goes)
		m_cover							= object().find_retreat_cover(mem_object.m_object_params.m_position);
	const CCoverPoint					*point = m_cover;
	if (point) {
		object().movement().set_level_dest_vertex	(point->level_vertex_id());
		object().movement().set_desired_position	(&point->position());
	}

	// the one who hardly stands needs his weapon on the way too, and nobody outruns a beast
	bool const							human_being = enemy->human_being();
	bool const							burst = !human_being && object().ready_to_kill() && ((Device.dwTimeGlobal - start_level_time())%(flee_time + burst_time) >= flee_time);
	bool const							armed = in_order() || object().hardly_stands() || burst;
	if (!object().movement().path_completed()) {
		object().movement().set_body_state			(eBodyStateStand);
		object().movement().set_movement_type		(eMovementTypeRun);
		object().movement().set_mental_state		(eMentalStateDanger);
		EWay const						way = armed && point ? go_from_enemy(point->position()) : eWayFree;
		if (!armed)
			sprint									();
		else if ((way == eWayFire) && fire_make_sense())
			fire									();
		else
			aim_ready								();
		if (way == eWayFree)
			object().sight().setup					(CSightAction(SightManager::eSightTypePathDirection,false));
	}
	else {
		// there is nowhere to run any more, and nobody crouches before a beast
		object().movement().set_mental_state		(eMentalStateDanger);
		object().movement().set_body_state			(human_being ? eBodyStateCrouch : eBodyStateStand);
		if (object().memory().visual().visible_now(enemy)) {
			fire								();
			object().sight().setup				(CSightAction(enemy,true,true));
		}
		else {
			aim_ready							();
			if (object().agent_manager().plan().watches_back(&object()))
				look_around						(mem_object.m_object_params.m_position);
			else
				object().sight().setup			(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));
		}
	}

#ifndef SILENT_COMBAT
	if (!in_order())
		play_panic_sound					();
#endif
}

_edge_value_type CStalkerActionRetreatFromEnemy::weight	(const CSConditionState &condition0, const CSConditionState &condition1) const
{
	return								(_edge_value_type(100));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionGetReadyToKill
//////////////////////////////////////////////////////////////////////////

CStalkerActionGetReadyToKill::CStalkerActionGetReadyToKill(bool affect_properties, CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
	m_affect_properties		= affect_properties;
	m_reload_cover			= 0;
	m_reload_cover_time		= 0;
}

void CStalkerActionGetReadyToKill::initialize	()
{
	inherited::initialize								();

	m_reload_cover										= 0;
	m_reload_cover_time									= 0;

	m_body_state										= object().movement().body_state();
//	m_movement_type										= Random.randI(2) ? eMovementTypeRun : eMovementTypeWalk;
//	m_movement_type										= eMovementTypeRun;

	// he has fired it all off in the open, that is no place to reload in; the one who runs to a cover already does not stop
	const CEntityAlive									*enemy = object().memory().enemy().selected();
	if (m_affect_properties && m_storage->property(eWorldPropertyInCover) && enemy && enemy->human_being() && object().enemies_see_me())
		object().best_cover_invalidate					();

	object().movement().set_desired_direction			(0);
	object().movement().set_path_type					(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type			(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state				(eMentalStateDanger);
	object().movement().set_body_state					(m_body_state);
//	object().movement().set_movement_type				(eMovementTypeRun);
//	object().sight().setup								(CSightAction(SightManager::eSightTypePathDirection));
	if (m_affect_properties) {
		m_storage->set_property							(eWorldPropertyInCover,false);
		m_storage->set_property							(eWorldPropertyLookedOut,false);
		m_storage->set_property							(eWorldPropertyPositionHolded,false);
		m_storage->set_property							(eWorldPropertyEnemyDetoured,false);

		m_enable_enemy_change							= object().memory().enemy().enable_enemy_change();
		object().memory().enemy().enable_enemy_change	(false);
	}
}

void CStalkerActionGetReadyToKill::finalize		()
{
	inherited::finalize					();

	if (m_affect_properties)
		object().memory().enemy().enable_enemy_change	(m_enable_enemy_change);
}

void CStalkerActionGetReadyToKill::execute		()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();

	if (!object().m_best_item_to_kill)
		return;

	if (!object().memory().enemy().selected())
		return;

	if (object().movement().detail().distance_to_target() > CLOSE_MOVE_DISTANCE)
		object().movement().set_body_state		(eBodyStateStand);
//	else {
//		object().movement().set_movement_type	(m_movement_type);
//	}

	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());
	Fvector								position = mem_object.m_object_params.m_position;

	const CCoverPoint					*point = object().best_cover(position);
	if (m_reload_cover)
		point							= m_reload_cover;
	if (point) {
		object().movement().set_level_dest_vertex	(point->level_vertex_id());
		object().movement().set_desired_position	(&point->position());
//		object().movement().set_movement_type		(eMovementTypeRun);
		if (object().movement().path_completed() || object().Position().distance_to(point->position()) < 1.f) {
//			object().movement().set_body_state		(eBodyStateCrouch);
			object().brain().affect_cover			(true);
		}
		else {
//			object().movement().set_body_state		(eBodyStateStand);
			object().brain().affect_cover			(false);
		}

		// one sight for an update, every new one begins anew
		if (go_from_enemy(point->position()) == eWayFree) {
			bool const						run = object().movement().detail().distance_to_target() >= 2.f;
			object().movement().set_movement_type	(run ? eMovementTypeRun : eMovementTypeWalk);
			if (run)
				object().sight().setup		(CSightAction(SightManager::eSightTypePathDirection));
			else if (object().movement().path_completed() && mem_object.m_object)
				object().sight().setup		(CSightAction(SightManager::eSightTypePosition,position,true));
			else
				object().sight().setup		(CSightAction(SightManager::eSightTypeCurrentDirection));
		}
	}
	else {
		object().brain().affect_cover				(true);
		object().movement().set_movement_type		(eMovementTypeStand);
//		object().movement().set_body_state			(eBodyStateCrouch);
		object().movement().set_nearest_accessible_position	();
		if (mem_object.m_object)
			object().sight().setup					(CSightAction(SightManager::eSightTypePosition,position,true));
	}

	// He reloads on his knee where nobody sees him. Whoever sees him there kills him before he is ready : he goes on, out of the sight of the enemy, and loads on the way
	static const u32					s_reload_cover_interval = 1500;
	CWeapon								*weapon = smart_cast<CWeapon*>(object().best_weapon());
	bool const							arrived = !point || (object().movement().path_completed() && (object().Position().distance_to(point->position()) < 1.f));
	if (arrived && object().memory().enemy().selected()->human_being() && weapon && (weapon->GetState() == CWeapon::eReload)) {
		if (object().enemies_see_me() && (Device.dwTimeGlobal > m_reload_cover_time + s_reload_cover_interval)) {
			m_reload_cover				= object().find_retreat_cover(position);
			m_reload_cover_time			= Device.dwTimeGlobal;
			Msg							("PROBE_RELOAD %d rank %d is seen while he reloads %.1f m from the enemy, goes on for %.1f m",object().ID(),object().Rank(),object().Position().distance_to(position),m_reload_cover ? object().Position().distance_to(m_reload_cover->position()) : -1.f); // PROBE
		}
		if (!m_reload_cover || (object().Position().distance_to(m_reload_cover->position()) < 1.f)) {
			object().movement().set_movement_type	(eMovementTypeStand);
			object().movement().set_body_state		(eBodyStateCrouch);
		}
	}

	// a few cartridges are better than none when the enemy is here, see CWeaponShotgun::Action
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (weapon && (weapon->GetState() == CWeapon::eReload) && weapon->GetAmmoElapsed() && object().shotgunner() && object().memory().visual().visible_now(enemy) && !object().too_far_to_kill_enemy(enemy->Position()))
		object().inventory().Action		(kWPN_FIRE,CMD_START);

//	if (object().memory().visual().visible_now(object().memory().enemy().selected()))
//		object().sight().setup	(CSightAction(object().memory().enemy().selected(),true));
//	else
//		object().sight().setup	(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));

//	if ((point && !point->position().similar(object().Position(),.5f)) || !object().movement().path_completed())
//		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection));

	if (m_affect_properties)
		aim_ready						();
	else
		aim_ready_force_full			();

	if (object().movement().path_completed())
		object().best_cover_can_try_advance	();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionKillEnemy
//////////////////////////////////////////////////////////////////////////

CStalkerActionKillEnemy::CStalkerActionKillEnemy(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
}

void CStalkerActionKillEnemy::initialize		()
{
	inherited::initialize				();
	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_nearest_accessible_position		();
	object().movement().set_mental_state		(eMentalStateDanger);
//	object().movement().set_body_state			(m_storage->property(eWorldPropertyUseCrouchToLookOut) ? eBodyStateCrouch : eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeStand);
	m_storage->set_property						(eWorldPropertyLookedOut,false);
	m_storage->set_property						(eWorldPropertyPositionHolded,false);
	m_storage->set_property						(eWorldPropertyEnemyDetoured,false);
#ifndef SILENT_COMBAT
	play_attack_sound							();
#endif
	object().brain().affect_cover				(true);

	const CEntityAlive							*enemy = object().memory().enemy().selected();
	if (!enemy->human_being()) {
		set_inertia_time						(iFloor(object().rank_delay()*STAND_AND_FIRE_TIME*(object().afraid_of_monster() ? AFRAID_STAND_FACTOR : 1.f)));
		return;
	}

	// how long he stays in one place, a novice does not think of a cover for a long time
	set_inertia_time							(iFloor(::Random.randF(1000.f,2500.f)/object().rank_cover()));

	// there is nothing before him, he makes himself small
	bool const									crouch =
		(object().Position().distance_to(enemy->Position()) >= MIN_CROUCH_DISTANCE) &&
		smart_cover::can_fire_crouched(object().Position(),enemy->Position(),&object());
	object().movement().set_body_state			(crouch ? eBodyStateCrouch : eBodyStateStand);
}

void CStalkerActionKillEnemy::finalize			()
{
	inherited::finalize					();
}

void CStalkerActionKillEnemy::execute			()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();

	if (fire_at_thing())
		return;
	
	object().sight().setup		(CSightAction(object().memory().enemy().selected(),true,true));

//	u32									min_queue_size, max_queue_size, min_queue_interval, max_queue_interval;
//	float								distance = object().memory().enemy().selected()->Position().distance_to(object().Position());
//	select_queue_params					(distance,min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
//	object().CObjectHandler::set_goal	(eObjectActionFire1,object().best_weapon(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
	if (object().good_shot(start_level_time()))
		fire							();
	else
		aim_ready						();

	const CEntityAlive				*enemy = object().memory().enemy().selected();
	if (!enemy || approach(*enemy))
		return;

	// bullets pass near him, he goes down on his knee
	bool const						suppressed = object().suppressed();
	if (suppressed)
		object().movement().set_body_state	(eBodyStateCrouch);

	// they fire at each other, it is time to hide, for the one who has been hit here at once
	bool const						hit = object().memory().hit().last_hit_time() > start_level_time();
	bool const						too_far = enemy->human_being() && object().too_far_to_kill_enemy(enemy->Position()) && !object().agent_manager().plan().covers(&object());
	bool const						comes_closer = enemy->human_being() && object().comes_closer(enemy->Position());
	bool const						too_near = object().keeps_away(enemy->Position()) && (Device.dwTimeGlobal > start_level_time() + iFloor(object().rank_delay()*NEAR_STAY_TIME));
	bool const						can_leave = object().grenadier() || too_far || too_near || (completed() && !object().agent_manager().plan().covers(&object())) || (suppressed && (Device.dwTimeGlobal > start_level_time() + SUPPRESSED_STAY_TIME));
	bool const						fired_enough = object().shotgunner() && (object().shot_count() >= object().max_close_shot_count());
	if (enemy->human_being() && (hit || fired_enough || object().should_change_place() || (can_leave && object().enemies_see_me()))) {
		object().best_cover_invalidate	();
		return;
	}

	CMemoryInfo						mem_object = object().memory().memory(enemy);

	// a friend is in the way : he goes to another place himself, the enemy may not see him and then there is no need to hide
	if ((object().movement().movement_type() == eMovementTypeStand) && object().fire_blocked()) {
		object().best_cover_invalidate	();
		const CCoverPoint			*point = mem_object.m_object ? object().best_cover(mem_object.m_object_params.m_position) : 0;
		if (point) {
			object().movement().set_level_dest_vertex	(point->level_vertex_id());
			object().movement().set_desired_position	(&point->position());
			object().movement().set_movement_type		(eMovementTypeWalk);
		}
		return;
	}

	// nobody has noticed him, he steals up
	if (comes_closer)
		object().best_cover_can_try_advance	();

	if (completed() || comes_closer) {
		if (mem_object.m_object) {
			object().best_cover		(mem_object.m_object_params.m_position);
		}
	}
}

// a stunned man is an easy prey : he runs up to him and fires on the way, a novice, a machine gunner and a sniper fire from where they are
bool CStalkerActionKillEnemy::approach			(const CEntityAlive &enemy)
{
	const CInventoryItem			*weapon = object().best_weapon();
	CMemoryInfo						mem_object = object().memory().memory(&enemy);
	u32 const						level_vertex_id = mem_object.m_object_params.m_level_vertex_id;
	if	(
			!enemy.stunned(STUNNED_ENEMY_TIME) || (object().rank_delay() > 1.f) || object().under_fire() || object().outmatched() ||
			!weapon || (weapon->object().ef_weapon_type() >= 10) ||
			!mem_object.m_object || !ai().level_graph().valid_vertex_id(level_vertex_id)
		)
	{
		if (object().movement().movement_type() == eMovementTypeRun) {
			object().movement().set_nearest_accessible_position	();
			object().movement().set_movement_type	(eMovementTypeStand);
		}
		return						(false);
	}

	object().movement().set_body_state			(eBodyStateStand);
	if (object().Position().distance_to(enemy.Position()) <= STUNNED_ENEMY_DISTANCE) {
		object().movement().set_nearest_accessible_position	();
		object().movement().set_movement_type	(eMovementTypeStand);
		return						(true);
	}

	// the others see his chance too
	if ((object().movement().movement_type() != eMovementTypeRun) && (object().agent_manager().member().combat_members().size() > 1))
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundAttackAlliesSingleEnemy);

	// he leaves his cover
	m_storage->set_property			(eWorldPropertyInCover,false);
	object().brain().affect_cover	(false);
	object().movement().set_nearest_accessible_position	(ai().level_graph().vertex_position(level_vertex_id),level_vertex_id);
	object().movement().set_movement_type		(eMovementTypeRun);
	return							(true);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionTakeCover
//////////////////////////////////////////////////////////////////////////

CStalkerActionTakeCover::CStalkerActionTakeCover(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
}

void CStalkerActionTakeCover::initialize		()
{
	inherited::initialize						();

	m_body_state								= object().movement().body_state();
	// an experienced man runs with his face to the enemy and fires from the hip, a novice walks
	bool const									can_run = object().agent_manager().plan().can_run(&object());
	// and so does the one whose weapon is made for it
	m_min_run_value								= can_run || (object().range_style().m_line == eLineFront) ? 0.f : ::Random.randF(MAX_WALK_VALUE);

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(m_body_state);
	object().movement().set_movement_type		(eMovementTypeWalk);
	m_storage->set_property						(eWorldPropertyLookedOut,false);
	m_storage->set_property						(eWorldPropertyPositionHolded,false);
	m_storage->set_property						(eWorldPropertyEnemyDetoured,false);

#ifndef SILENT_COMBAT
	if (can_run)
		// the others have to know that he runs
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundBackup);
	else if (object().memory().enemy().selected()->human_being()) {
		if (object().Position().distance_to_sqr(object().memory().enemy().selected()->Position()) < _sqr(10.f))
			if (object().memory().visual().visible_now(object().memory().enemy().selected()) && object().agent_manager().member().group_behaviour())
				object().agent_manager().member().cry_noninfo_phrase	(&object(),eStalkerSoundBackup);
	}
#endif
}

void CStalkerActionTakeCover::finalize		()
{
	inherited::finalize					();
}

void CStalkerActionTakeCover::execute		()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();

	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	bool const							under_fire = object().under_fire();
	bool const							run = m_min_run_value < object().rank_cover()*(under_fire ? UNDER_FIRE_RUN_FACTOR : 1.f);
	bool const							near_cover = object().movement().detail().distance_to_target() <= RUN_TO_COVER_DISTANCE;
	// a sniper whom nobody has noticed creeps the last metres, and so does the one who hides from a strong enemy
	bool const							creep = (object().sniper() || object().avoids_enemy()) && !object().enemies_see_me() && !under_fire && (object().movement().detail().distance_to_target() <= CREEP_DISTANCE);
	object().movement().set_body_state			(creep ? eBodyStateCrouch : eBodyStateStand);
	object().movement().set_movement_type		(run && !creep && (under_fire || !near_cover || object().enemies_see_me()) ? eMovementTypeRun : eMovementTypeWalk);

	Fvector								position = mem_object.m_object_params.m_position;
	const CCoverPoint					*point = object().best_cover(position);
	if (point) {
		object().movement().set_level_dest_vertex	(point->level_vertex_id());
		object().movement().set_desired_position	(&point->position());
		if (object().movement().path_completed() && object().Position().distance_to(point->position()) < 1.f)
			object().brain().affect_cover			(true);
		else
			object().brain().affect_cover			(false);
	}
	else {
		// there is nowhere to go, and he must not run after his own place
		object().movement().set_body_state			(under_fire ? eBodyStateCrouch : eBodyStateStand);
		object().movement().set_movement_type		(eMovementTypeStand);
		object().movement().set_nearest_accessible_position	();
		object().brain().affect_cover				(true);
	}
	bool const							human_being = object().memory().enemy().selected()->human_being();
	EWay const							way = point && (human_being || object().afraid_of_monster()) ? go_from_enemy(point->position()) : eWayFree;

//.	Add fire here
//	if (object().memory().visual().visible_now(object().memory().enemy().selected()) && object().can_kill_enemy())
//	if (object().memory().visual().visible_now(object().memory().enemy().selected()))
	if ((way != eWayGo) && (fire_make_sense() || hears_monster()) && object().good_shot(start_level_time())) {
		fire								();
	}
	else {
		aim_ready							();
	}

	if (!point || object().movement().path_completed()) {// && (object().memory().enemy().selected()->Position().distance_to_sqr(object().Position()) >= 10.f))
		object().best_cover_can_try_advance	();
		m_storage->set_property			(eWorldPropertyInCover,true);
	}

	if (way != eWayFree)
		return;

	if (object().memory().visual().visible_now(object().memory().enemy().selected()))
		object().sight().setup		(CSightAction(object().memory().enemy().selected(),true,true));
	else if (human_being || hears_monster())
		object().sight().setup		(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));
	else
		look_around					(mem_object.m_object_params.m_position);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionLookOut
//////////////////////////////////////////////////////////////////////////

CStalkerActionLookOut::CStalkerActionLookOut(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
	m_crouch_look_out_random.seed				(u32(CPU::QPC() & 0xffffffff));
	m_last_change_time							= 0;
	m_place										= 0;
}

void CStalkerActionLookOut::initialize		()
{
	inherited::initialize						();

	m_place										= 0;

	bool const									human_being = object().memory().enemy().selected()->human_being();
	if (!human_being || (Device.dwTimeGlobal >= m_last_change_time + CROUCH_LOOK_OUT_DELTA)) {
		// nobody crouches before a beast
		m_storage->set_property					(eWorldPropertyUseCrouchToLookOut,	human_being && !!m_crouch_look_out_random.random(2));
		m_last_change_time						= Device.dwTimeGlobal;
	}

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);

	object().movement().set_body_state			(m_storage->property(eWorldPropertyUseCrouchToLookOut) ? eBodyStateCrouch : eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeWalk);
	object().movement().set_nearest_accessible_position	();

	if (object().ready_to_detour())
		aim_ready								();
	else {
		aim_ready_force_full					();
		object().movement().set_movement_type	(eMovementTypeStand);
	}

	set_inertia_time							(1000);
	object().brain().affect_cover				(true);
}

float current_cover						(CAI_Stalker *object)
{
	Fvector								position, direction;
	position							= object->eye_matrix.c;
	direction							= object->eye_matrix.k;
	collide::rq_result					ray_query_result;
	BOOL								result = Level().ObjectSpace.RayPick(
		position,
		direction,
		10.f,
		collide::rqtStatic,
		ray_query_result,
		NULL
	);

	if (!result)
		return							(100.f);

	return								(ray_query_result.range);
}

// he has been hit not long ago and does not show himself
static bool hides_after_hit				(const CAI_Stalker &object)
{
	u32 const							last_hit_time = object.memory().hit().last_hit_time();
	return								(last_hit_time && (Device.dwTimeGlobal < last_hit_time + iFloor(object.rank_delay()*object.wound_delay()*HIDE_AFTER_HIT_TIME)));
}

void CStalkerActionLookOut::finalize		()
{
	inherited::finalize					();
}

void CStalkerActionLookOut::execute		()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();
	
	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));

	Fvector								position = mem_object.m_object_params.m_position;
	bool const							human_being = object().memory().enemy().selected()->human_being();
	if (human_being) {
		// he has been hit here, the place does not hide him
		if (object().memory().hit().last_hit_time() > start_level_time()) {
			object().best_cover_invalidate	();
			return;
		}

		bool const						wait = hides_after_hit(object()) || object().suppressed();
		if (wait)
			object().movement().set_body_state	(eBodyStateCrouch);
		bool const						run = object().enemies_see_me() && (object().movement().detail().distance_to_target() > RUN_TO_COVER_DISTANCE);
		object().movement().set_movement_type	(wait || !object().ready_to_detour() ? eMovementTypeStand : (run ? eMovementTypeRun : eMovementTypeWalk));
		if (wait) {
			object().best_cover			(position);
			return;
		}
	}

	// a beast comes itself, nobody goes out to it, to one who is too strong or too far, and a sniper has chosen the place where he sits
	if (!human_being || object().outmatched() || object().waits_for_enemy() || object().too_far_to_kill_enemy(position) || (current_cover(m_object) >= 3.f)) {
		object().movement().set_nearest_accessible_position	();
		m_storage->set_property			(eWorldPropertyLookedOut,true);
		return;
	}

	// Comrades do not go out to the same place. He chooses it once : a step away from the near one it is the best again, and he would go there and back for ever
	bool const							arrived = m_place && object().movement().path_completed() && ((object().Position().distance_to(m_place->position()) < 1.f) || (Device.dwTimeGlobal > start_level_time() + MAX_LOOK_OUT_TIME));
	if (!m_place) {
		object().m_ce_close->setup		(position,0.f,170.f,10.f);
		m_place							= ai().cover_manager().best_cover(object().Position(),10.f,*object().m_ce_close,CStalkerMovementRestrictor(m_object,true,false));
		if (!m_place || m_place->position().similar(object().Position())) {
			object().m_ce_close->setup	(position,0.f,170.f,10.f);
			m_place						= ai().cover_manager().best_cover(object().Position(),30.f,*object().m_ce_close,CStalkerMovementRestrictor(m_object,true,false));
		}
	}

	if (m_place && !arrived) {
		object().movement().set_level_dest_vertex	(m_place->level_vertex_id());
		object().movement().set_desired_position	(&m_place->position());
	}
	else {
		object().movement().set_nearest_accessible_position	();
		m_storage->set_property			(eWorldPropertyLookedOut,true);
	}

//	if (point && point->position().similar(object().Position(),.5f) && object().movement().path_completed()) {
//		m_storage->set_property			(eWorldPropertyLookedOut,true);
//		object().movement().set_nearest_accessible_position	();
//	}

	if (object().memory().enemy().selected()) {
		CMemoryInfo					mem_object = object().memory().memory(object().memory().enemy().selected());

		if (mem_object.m_object) {
			object().best_cover		(mem_object.m_object_params.m_position);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionHoldPosition
//////////////////////////////////////////////////////////////////////////

CStalkerActionHoldPosition::CStalkerActionHoldPosition(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
}

void CStalkerActionHoldPosition::initialize		()
{
	inherited::initialize				();
	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_nearest_accessible_position		();
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(m_storage->property(eWorldPropertyUseCrouchToLookOut) ? eBodyStateCrouch : eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeStand);

	aim_ready									();

	if (object().waits_for_enemy()) {
		bool const								crouch = smart_cover::can_fire_crouched(object().Position(),object().memory().memory_position(object().memory().enemy().selected()),&object());
		object().movement().set_body_state		(crouch ? eBodyStateCrouch : eBodyStateStand);
		set_inertia_time						(WATCH_TIME + ::Random32.random(WATCH_TIME));
	}
	else if (object().memory().enemy().selected()->human_being())
		set_inertia_time						(iFloor(object().rank_delay()*::Random.randF(1000.f,3000.f)));
	else
		set_inertia_time						((object().stance() == eStanceAttack ? 1 : WAIT_FOR_MONSTER_FACTOR)*(LOOK_AROUND_TIME + ::Random32.random(LOOK_AROUND_TIME/2)));
	object().brain().affect_cover				(true);
}

void CStalkerActionHoldPosition::finalize		()
{
	inherited::finalize					();
}

void CStalkerActionHoldPosition::execute		()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();
	
	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	if (fire_at_thing())
		return;

	bool const							human_being = object().memory().enemy().selected()->human_being();
	bool const							waits = object().waits_for_enemy();
	if ((completed() && waits && !object().lies_in_wait()) || object().should_change_place()) {
		object().best_cover_invalidate	();
		return;
	}

	bool const							too_far = human_being && object().too_far_to_kill_enemy(mem_object.m_object_params.m_position);
	if (completed() && human_being && object().comes_closer(mem_object.m_object_params.m_position))
		object().best_cover_can_try_advance	();

	if (human_being && !object().agent_manager().plan().watches_back(&object())) {
		if (!waits && !too_far && (current_cover(m_object) < 3.f))
			m_storage->set_property		(eWorldPropertyLookedOut,false);

		float						yaw, pitch;
		Fvector().sub				(mem_object.m_object_params.m_position,object().Position()).getHP(yaw,pitch);
		if ((Device.dwTimeGlobal > start_level_time() + LOOK_AT_WALL_TIME) && closed(yaw) && !object().memory().visual().visible_now(object().memory().enemy().selected()))
			look_around				(mem_object.m_object_params.m_position);
		else
			object().sight().setup	(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));
	}
	else if (hears_monster())
		object().sight().setup	(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));
	else
		// somebody may come from any side, a bloodsucker does not show itself
		look_around				(mem_object.m_object_params.m_position);

	bool const							suppressed = object().suppressed();
	// the one who is afraid does not go to look for it
	if (completed() && !suppressed && !object().afraid_of_monster() && object().agent_manager().plan().can_detour(&object())) {
		m_storage->set_property			(eWorldPropertyPositionHolded,true);
		m_storage->set_property			(eWorldPropertyInCover,false);
		// nobody goes round a beast
		if (!human_being)
			m_storage->set_property		(eWorldPropertyEnemyDetoured,true);
	}

	if (suppressed)
		object().movement().set_body_state	(eBodyStateCrouch);

	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (!suppressed && (plan.need_covering_fire() || plan.covers(&object()) || plan.suppresses(&object())) && fire_make_sense() && object().good_shot(start_level_time())) {
		object().agent_manager().member().cry_noninfo_phrase	(&object(),eStalkerSoundNeedBackup);
		fire						();
	}
	else if (hears_monster())
		fire						();
	else {
		aim_ready					();
	}

	if (object().memory().enemy().selected()) {
		CMemoryInfo					mem_object = object().memory().memory(object().memory().enemy().selected());

		if (mem_object.m_object) {
			object().best_cover		(mem_object.m_object_params.m_position);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionDetourEnemy
//////////////////////////////////////////////////////////////////////////

CStalkerActionDetourEnemy::CStalkerActionDetourEnemy(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
}

void CStalkerActionDetourEnemy::initialize		()
{
	inherited::initialize						();

	// an experienced man steals up to the enemy, a novice runs all the way
	m_movement_type								= ::Random.randF() < object().rank_cover() ? eMovementTypeWalk : eMovementTypeRun;

	object().agent_manager().member().member	(&object()).detour	(true);
	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);

	// he says it before he goes, on the way he keeps silent
	CAgentPlanManager::EPlan const				plan = object().agent_manager().plan().current_plan();
	bool const									aloud = (plan == CAgentPlanManager::ePlanPincer) || (m_movement_type == eMovementTypeRun);
	if (aloud && object().memory().enemy().selected()->human_being() && object().agent_manager().member().group_behaviour())
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundDetour);

	aim_ready									();

#ifdef DISABLE_COVER_BEFORE_DETOUR
	if (/**(Random.randF(1.f) < .8f) && /**/object().agent_manager().member().member(m_object).cover())	
		object().agent_manager().location().add	(
			xr_new<CDangerCoverLocation>(
				object().agent_manager().member().member(m_object).cover(),
				Device.dwTimeGlobal,
				TEMP_DANGER_INTERVAL,
				TEMP_DANGER_DISTANCE
				,object().agent_manager().member().mask(&object())
			)
		);
#endif

	object().agent_manager().member().member(m_object).cover(0);
}

void CStalkerActionDetourEnemy::finalize		()
{
	inherited::finalize					();
	
	if (object().g_Alive())
		object().agent_manager().member().member(&object()).detour	(false);
}

void CStalkerActionDetourEnemy::execute			()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();

	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	// he has been hit on the way, an ordinary fight begins anew
	if (object().memory().hit().last_hit_time() > start_level_time()) {
		m_storage->set_property				(eWorldPropertyLookedOut,false);
		m_storage->set_property				(eWorldPropertyPositionHolded,false);
		return;
	}

	// when a pair looks for the enemy one looks where they go and the other to where he was, at a corner the other looks behind
	CAgentPlanManager::ESector const	sector = object().agent_manager().plan().sector(&object());
	bool const							stands = object().movement().path_completed();
	if ((sector == CAgentPlanManager::eSectorAhead) && !stands)
		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection));
	else if ((sector == CAgentPlanManager::eSectorBack) && stands)
		look_around						(mem_object.m_object_params.m_position);
	else
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));
	if (freeze(*object().memory().enemy().selected()))
		return;

	if (object().movement().path_completed()) {
		if (detour(mem_object.m_object_params.m_position)) {
			// in a raid they fire at once
			bool const						strike = object().agent_manager().plan().current_plan() == CAgentPlanManager::ePlanStrike;
			m_storage->set_property			(eWorldPropertyEnemyDetoured,true);
			m_storage->set_property			(eWorldPropertyUseSuddenness,(m_movement_type == eMovementTypeWalk) && !strike);
		}
	}
	else {
		// he stands until the first path is built
		bool const							near_cover =
			(object().movement().movement_type() != eMovementTypeStand) &&
			(object().Position().distance_to(object().movement().desired_position()) < RUN_TO_COVER_DISTANCE);
		// far from him the fire of the others is louder than his steps
		float const							enemy_distance = object().Position().distance_to(mem_object.m_object_params.m_position);
		bool const							steal_up = (m_movement_type == eMovementTypeWalk) && (near_cover || (enemy_distance < RUN_TO_ENEMY_DISTANCE)) && !enemy_see_me();
		object().movement().set_body_state		(steal_up && (near_cover || (enemy_distance < WALK_TO_ENEMY_DISTANCE)) ? eBodyStateCrouch : eBodyStateStand);
		object().movement().set_movement_type	(steal_up ? eMovementTypeWalk : eMovementTypeRun);
	}
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionPostCombatWait
//////////////////////////////////////////////////////////////////////////

CStalkerActionPostCombatWait::CStalkerActionPostCombatWait	(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object, action_name)
{
}

void CStalkerActionPostCombatWait::initialize		()
{
	inherited::initialize	();
	
	object().movement().set_movement_type	(eMovementTypeStand);

	// the last of them has fallen
	CAgentMemberManager		&member = object().agent_manager().member();
	const CEntityAlive		*last_enemy = object().memory().enemy().last_enemy();
	bool const				finished = std::none_of(member.members().begin(),member.members().end(),[](const CMemberOrder *order) { return !!order->object().memory().enemy().selected(); });
	if (finished && last_enemy && last_enemy->human_being() && !last_enemy->g_Alive() && member.group_behaviour())
		member.cry_noninfo_phrase	(&object(),eStalkerSoundPostCombat);
	
	EObjectAction			action = eObjectActionAimReady1;
	if (m_storage->property(eWorldPropertyKilledWounded))
		action				= eObjectActionIdle;

	if (object().inventory().ActiveItem() && object().best_weapon() && (object().inventory().ActiveItem()->object().ID() == object().best_weapon()->object().ID()))
		object().set_goal	(action,object().best_weapon());
	else {
		if (object().inventory().m_slots[1].m_pIItem) {
			CWeaponMagazined				*temp = smart_cast<CWeaponMagazined*>(object().inventory().m_slots[1].m_pIItem);
			if (object().inventory().ActiveItem() && temp && (object().inventory().ActiveItem()->object().ID() == temp->ID()))
				object().set_goal			(action,object().inventory().m_slots[1].m_pIItem);
		}
	}

	if (m_storage->property(eWorldPropertyKilledWounded))
		return;

	if (object().memory().enemy().last_enemy() && object().memory().visual().visible_now(object().memory().enemy().last_enemy()))
		object().sight().setup				(CSightAction(object().memory().enemy().last_enemy(),true,true));
}

void CStalkerActionPostCombatWait::execute			()
{
	inherited::execute		();

	// for a moment he looks at the one whom he has killed, then around himself
	const CEntityAlive						*enemy = object().memory().enemy().last_enemy();
	if (!enemy || m_storage->property(eWorldPropertyKilledWounded) || (Device.dwTimeGlobal < start_level_time() + 1000))
		return;

	look_around								(enemy->Position());
}

void CStalkerActionPostCombatWait::finalize			()
{
	inherited::finalize		();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionGetDistance
//////////////////////////////////////////////////////////////////////////

CStalkerActionGetDistance::CStalkerActionGetDistance	(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object, action_name)
{
}

void CStalkerActionGetDistance::initialize				()
{
	inherited::initialize	();
	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);
}

void CStalkerActionGetDistance::execute					()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute		();

	if (!object().memory().enemy().selected())
		return;

	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	Fvector								position = mem_object.m_object_params.m_position;

	if (object().inventory().ActiveItem() && object().best_weapon() && (object().inventory().ActiveItem()->object().ID() == object().best_weapon()->object().ID()))
		aim_ready						();

	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,position,true));

	if (!object().movement().path_completed() && (Device.dwTimeGlobal >= (mem_object.m_level_time + 1000)))
		return;
	
	object().m_ce_best_by_time->setup	(position,10.f,object().ffGetRange(),10.f);
	const CCoverPoint					*point = ai().cover_manager().best_cover(object().Position(),10.f,*object().m_ce_best_by_time,CStalkerMovementRestrictor(m_object,true));
	if (!point) {
		object().m_ce_best_by_time->setup(position,10.f,object().ffGetRange(),10.f);
		point							= ai().cover_manager().best_cover(object().Position(),30.f,*object().m_ce_best_by_time,CStalkerMovementRestrictor(m_object,true));
	}

	if (point) {
		object().movement().set_level_dest_vertex	(point->level_vertex_id());
		object().movement().set_desired_position	(&point->position());
	}
	else
		object().movement().set_nearest_accessible_position	();
}

void CStalkerActionGetDistance::finalize				()
{
	inherited::finalize		();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionHideFromGrenade
//////////////////////////////////////////////////////////////////////////

static u32 &PROBE_escape_time(u16 id) { static xr_map<u16,u32> times; return times[id]; } // PROBE

CStalkerActionHideFromGrenade::CStalkerActionHideFromGrenade	(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object, action_name),
	m_state					(eStateRun),
	m_confusion_end_time	(0),
	m_start_vertex_id		(u32(-1)),
	m_lie_end_time			(0)
{
}

void CStalkerActionHideFromGrenade::initialize				()
{
	static const u32					confusion_interval = 5000;	// he is lost once, a jump on the way and another grenade do not count

	inherited::initialize	();

	m_storage->set_property						(eWorldPropertyUseSuddenness,false);

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);
	m_grenade_position.set						(flt_max,flt_max,flt_max);
	m_state										= eStateRun;

	if (Device.dwTimeGlobal > m_confusion_end_time + confusion_interval) {
		// the one who cowers has had his fright then, the one who freezes stands so till it goes off
		bool const						freezes = object().grenade_mistake(object().grenade()) == eGrenadeMistakeFreeze;
		bool const						frightened = !freezes && object().frighten(eFrightGrenade);
		float const						confusion = freezes ? _max(object().grenade_time(),0.f) : object().rank_confusion();
		m_confusion_end_time			= Device.dwTimeGlobal + (frightened ? 0 : iFloor(1000.f*confusion));
		m_start_position				= object().Position();
		m_start_vertex_id				= object().ai_location().level_vertex_id();
		// those who are lost come to themselves when they hear it
		if (!frightened && object().agent_manager().member().group_behaviour() && !object().hears_grenade_alarm() && !object().sound().active_sound_type(u32(eStalkerSoundMaskGrenadeAlarm)) && (::Random.randF() < object().rank_grenade()))
			object().sound().play		(eStalkerSoundGrenadeAlarm);
		PROBE_escape_time(object().ID()) = Device.dwTimeGlobal; // PROBE
	}

	m_storage->set_property						(eWorldPropertyInCover,false);
	m_storage->set_property						(eWorldPropertyLookedOut,false);
	m_storage->set_property						(eWorldPropertyPositionHolded,false);
	m_storage->set_property						(eWorldPropertyEnemyDetoured,false);
}

void CStalkerActionHideFromGrenade::execute					()
{
	static const float					same_distance = 1.5f;	// it has rolled a little
	static const float					near_distance = .3f;
	static const float					fall_time = .4f;		// at the very last moment, a step farther from it is worth more
	static const u32					min_run_time = 600;		// first of all he runs
	static const u32					return_time = 1500;		// he has run

	inherited::execute		();

	if ((m_state == eStateGetUp) && !m_storage->property(eWorldPropertyStartedToLieDown)) {
		unbind_global_selector			();
		m_state							= eStateRun;
	}

	if (!object().grenade())
		return;

	if (!object().believes_in_grenade()) {
		forget_grenade					();
		return;
	}

	if (m_state == eStateReturn) {
		come_back						();
		return;
	}

	if (m_state != eStateRun)
		return;

	if (Device.dwTimeGlobal < m_confusion_end_time) {
		if (object().hears_grenade_alarm())
			m_confusion_end_time		= Device.dwTimeGlobal;
		else {
			hesitate					();
			return;
		}
	}

	Fvector const						position = object().grenade_position();
	bool const							moved = position.distance_to(m_grenade_position) > same_distance;
	const CCoverPoint					*cover = object().agent_manager().member().member(&object()).cover();
	if (moved || !cover) {
		m_grenade_position				= position;
		cover							= object().find_escape_cover(position);
	}
	if (moved) // PROBE
		Msg("PROBE_ESCAPE %d rank %d runs %.2f s after he has seen it, knows %.2f, was lost for %.2f s, thinks that %.1f s are left, grenade at %.1f m, will lie at %.1f m, cover %d at %.1f m, speed %.1f, can sprint %d, enemy %d",object().ID(),object().Rank(),float(Device.dwTimeGlobal - PROBE_escape_time(object().ID()))/1000.f,object().rank_grenade(),object().rank_confusion(),object().grenade_time(),object().grenade()->Position().distance_to(object().Position()),position.distance_to(object().Position()),cover != 0,cover ? cover->position().distance_to(object().Position()) : 0.f,object().movement().speed(),object().animation().can_sprint(),object().memory().enemy().selected() != 0); // PROBE

	// a roll ends a little beside it
	bool const							arrived = object().movement().path_completed() || (cover && (cover->position().distance_to(object().Position()) < near_distance));

	if ((object().grenade_mistake(object().grenade()) == eGrenadeMistakeReturn) && ((arrived && !moved) || (Device.dwTimeGlobal > m_confusion_end_time + return_time))) {
		m_state							= eStateReturn;
		return;
	}

	// nothing hides him, but it does not reach him here
	bool const							far_enough = !cover && (object().Position().distance_to(position) > object().grenade_radius());
	if (far_enough) {
		if (object().memory().enemy().selected())
			forget_grenade				();
		else
			hide						();
		return;
	}

	if (cover || moved || arrived) {
		CCoverPoint const				place = cover ? *cover : object().find_escape_place(position);
		object().movement().set_level_dest_vertex	(place.level_vertex_id());
		object().movement().set_desired_position	(&place.position());
	}

	if (arrived) {
		hide							();
		return;
	}

	// he does not come there any more
	float const							time = object().grenade_time();
	bool const							has_run = Device.dwTimeGlobal > m_confusion_end_time + min_run_time;
	bool const							late = has_run && (time < fall_time) && (!cover || (object().movement().detail().distance_to_target() > time*object().movement().sprint_speed()));
	if (!late || !fall())
		sprint							();
}

void CStalkerActionHideFromGrenade::finalize				()
{
	inherited::finalize		();

	unbind_global_selector				();
	m_storage->set_property				(eWorldPropertyStartedToLieDown,false);

	// the cover that he has left is near the grenade, he takes one where he is
	if (object().g_Alive())
		object().best_cover_invalidate	();
}

// a novice looks at it and does not know what to do, one freezes, another ducks
void CStalkerActionHideFromGrenade::hesitate				()
{
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().movement().set_body_state			(object().ID() % 2 ? eBodyStateCrouch : eBodyStateStand);
	object().sight().setup						(CSightAction(SightManager::eSightTypePosition,object().grenade()->Position(),true));
	object().CObjectHandler::set_goal			(eObjectActionIdle,object().best_weapon());
}

// he sits with his back to it and his head down till it goes off
void CStalkerActionHideFromGrenade::hide					()
{
	static const float					head_angle = PI_DIV_6;
	static const float					last_time = 1.f;		// he does not raise his head before it goes off, whoever comes

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (enemy && (object().grenade_time() > last_time) && (object().enemy_near() || object().memory().visual().visible_now(enemy) || object().enemies_see_me())) {
		forget_grenade					();
		return;
	}

	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().movement().set_body_state			(eBodyStateCrouch);

	float								yaw, pitch;
	Fvector().sub						(object().Position(),m_grenade_position).getHP(yaw,pitch);
	object().sight().setup						(CSightAction(SightManager::eSightTypeDirection,Fvector().setHP(yaw,-head_angle),true));
	object().sight().turning_in_place			(true);
	object().CObjectHandler::set_goal			(eObjectActionIdle,object().best_weapon());
}

// he goes to where he was as if it had gone off already
void CStalkerActionHideFromGrenade::come_back				()
{
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);
	object().movement().set_nearest_accessible_position	(m_start_position,m_start_vertex_id);
	object().sight().setup						(CSightAction(SightManager::eSightTypePathDirection,true,true));
	object().CObjectHandler::set_goal			(eObjectActionIdle,object().best_weapon());

	if (object().Position().distance_to(m_start_position) < 1.f)
		forget_grenade					();
}

// The end of the motion of the one who is hit in the belly : he bends and falls on his face, there is no other fall on the face that is so fast
static LPCSTR const	s_drop_motion				= "idle_to_wounded_3";
static LPCSTR const	s_get_up_motion				= "loophole_9_jump_1";
static const float	s_drop_start_time			= .55f;
static const float	s_drop_finish_time			= 1.17f;	// he lies
static const float	s_drop_end_time				= 1.85f;	// and does not move any more, at its very end the motion would begin again
static const float	s_drop_speed				= 1.4f;		// of the motion, till he lies
static const float	s_drop_accrue				= 8.f;
static const float	s_drop_distance				= 1.f;		// he has run
static const float	s_get_up_speed				= 1.3f;

// how far he has been carried at this time of the motion
static float drop_way								(float time)
{
	float const							left = 1.f - clampr((time - s_drop_start_time)/(s_drop_finish_time - s_drop_start_time),0.f,1.f);
	return								(s_drop_distance*(1.f - _sqr(left)));
}

bool CStalkerActionHideFromGrenade::fall					()
{
	static const float					max_floor_difference = .15f;

	IKinematicsAnimated					&animated = *smart_cast<IKinematicsAnimated*>(object().Visual());
	Fvector const						direction = Fvector().setHP(-object().movement().m_body.current.yaw,0.f);
	MotionID const						motion = animated.ID_Cycle_Safe(s_drop_motion);
	if (!motion || !animated.ID_Cycle_Safe(s_get_up_motion))
		return							(false);

	Fvector const						start = object().Position();
	motion_room::request				wish;
	motion_room::place					place;
	wish.m_object						= &object();
	wish.m_position						= start;
	wish.m_direction					= direction;
	wish.m_motions.push_back			(motion);
	wish.m_start_time					= s_drop_start_time;
	wish.m_finish_time					= s_drop_finish_time;
	wish.m_ways.push_back				([&](float time) { return Fvector().mad(start,direction,drop_way(time)); });
	wish.m_max_floor_difference			= max_floor_difference;
	if (!motion_room::find_place(wish,place))
		return							(false);

	Msg									("PROBE_ESCAPE %d rank %d falls on his face, grenade at %.1f m, thinks that %.1f s are left",object().ID(),object().Rank(),object().grenade()->Position().distance_to(object().Position()),object().grenade_time()); // PROBE
	m_state								= eStateFall;
	m_storage->set_property				(eWorldPropertyStartedToLieDown,true);
	m_fall_start						= start;
	m_fall_direction					= direction;
	m_lie_end_time						= Device.dwTimeGlobal + ::Random.randI(1500,2500);

	object().movement().set_nearest_accessible_position	();
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().movement().set_body_state			(eBodyStateCrouch);
	object().sight().setup						(CSightAction(SightManager::eSightTypeDirection,direction,true));

	object().animation().remove_bone_callbacks	();
	bind_global_selector				(true);
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerActionHideFromGrenade::update_animation));
	return								(true);
}

void CStalkerActionHideFromGrenade::get_up					()
{
	if ((m_state == eStateFall) && (Device.dwTimeGlobal > m_lie_end_time))
		m_state							= eStateGetUp;
}

MotionID CStalkerActionHideFromGrenade::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(smart_cast<IKinematicsAnimated*>(object().Visual())->ID_Cycle_Safe(m_state == eStateGetUp ? s_get_up_motion : s_drop_motion));
}

void CStalkerActionHideFromGrenade::on_animation_end		()
{
	if (m_state == eStateGetUp)
		m_storage->set_property			(eWorldPropertyStartedToLieDown,false);
}

void CStalkerActionHideFromGrenade::update_animation		(CBlend *blend)
{
	if (!blend)
		return;

	if (m_state == eStateGetUp) {
		tune_blends						(*blend,0.f,flt_max,blend->blendAccrue,s_get_up_speed);
		return;
	}

	tune_blends							(*blend,s_drop_start_time,s_drop_end_time,s_drop_accrue,blend->timeCurrent < s_drop_finish_time ? s_drop_speed : 1.f);

	// a body that has come to rest does not carry him
	if (blend->timeCurrent >= s_drop_finish_time)
		return;

	CPHMovementControl					&movement = *object().character_physics_support()->movement();
	Fvector								place = Fvector().mad(m_fall_start,m_fall_direction,drop_way(blend->timeCurrent));
	place.y								= object().Position().y;
	movement.EnableCharacter			();
	movement.SetPosition				(place);
}

// he fights on as if it were not there, only the places near it are dangerous
void CStalkerActionHideFromGrenade::forget_grenade			()
{
	Msg									("PROBE_ESCAPE %d rank %d forgets the grenade at %.1f m, believes in it %d, thinks that %.1f s are left",object().ID(),object().Rank(),object().grenade()->Position().distance_to(object().Position()),object().believes_in_grenade(),object().grenade_time()); // PROBE
	object().memory().danger().ignore	(smart_cast<const CGameObject*>(object().grenade()));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionSuddenAttack
//////////////////////////////////////////////////////////////////////////

CStalkerActionSuddenAttack::CStalkerActionSuddenAttack		(CAI_Stalker *object, LPCSTR action_name) :
	inherited				(object, action_name)
{
}

void CStalkerActionSuddenAttack::initialize					()
{
	inherited::initialize	();

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);

	// the one who has gone round the enemy for that has chosen already
	bool const									detoured = m_storage->property(eWorldPropertyEnemyDetoured);
	bool const									steal_up = detoured || (::Random.randF() < object().rank_cover());
	m_movement_type								= steal_up ? eMovementTypeWalk : eMovementTypeRun;
	object().movement().set_movement_type		(m_movement_type);
	m_approach_cover							= 0;
	m_approach_distance							= flt_max;
	m_approach_time								= 0;
	m_dark_cover								= 0;
	m_drop_back_time							= 0;
	m_drop_back_count							= 0;

	// he does not go straight, the enemy must not meet his eyes. In a raid everybody goes round
	bool const									raid = object().agent_manager().plan().current_plan() == CAgentPlanManager::ePlanRaid;
	object().agent_manager().member().member	(&object()).detour	((steal_up || raid) && !detoured);

	if (!object().memory().enemy().selected())
		return;

	aim_ready				();
}

void CStalkerActionSuddenAttack::finalize					()
{
	inherited::finalize		();

	if (object().g_Alive())
		object().agent_manager().member().member(&object()).detour	(false);
}

// straight to the enemy, but the one who steals up and sees him goes from one dark place to the next till he is near
void CStalkerActionSuddenAttack::approach					(const Fvector &enemy_position, u32 enemy_level_vertex_id)
{
	static const float					min_gain = 1.5f;
	static const float					arrived_distance = 1.5f;	// he does not stop between two places

	float const							distance = object().Position().distance_to(enemy_position);
	if (m_approach_cover && ((distance < WALK_TO_ENEMY_DISTANCE) || (object().Position().distance_to(m_approach_cover->position()) < arrived_distance)))
		m_approach_cover				= 0;

	bool const							can_choose = object().steals_up() && object().memory().visual().visible_now(object().memory().enemy().selected());
	if (!m_approach_cover && can_choose && (distance >= WALK_TO_ENEMY_DISTANCE) && (Device.dwTimeGlobal >= m_approach_time + APPROACH_INTERVAL)) {
		m_approach_time					= Device.dwTimeGlobal;
		m_approach_cover				= object().find_approach_cover(enemy_position,_min(distance,m_approach_distance) - min_gain);
		if (m_approach_cover)
			m_approach_distance			= m_approach_cover->position().distance_to(enemy_position);
		Msg								("PROBE_STEAL %d rank %d %.1f m off goes on %s, he is seen here %.2f, there %.2f",object().ID(),object().Rank(),distance,m_approach_cover ? "from place to place" : "straight",object().visible_part(object().Position(),enemy_position),m_approach_cover ? object().visible_part(m_approach_cover->position(),enemy_position) : -1.f); // PROBE
	}

	if (m_approach_cover) {
		object().movement().set_level_dest_vertex	(m_approach_cover->level_vertex_id());
		object().movement().set_desired_position	(&m_approach_cover->position());
		return;
	}

	object().movement().set_desired_position	(0);
	if (object().movement().accessible(enemy_level_vertex_id))
		object().movement().set_level_dest_vertex	(enemy_level_vertex_id);
	else
		object().movement().set_nearest_accessible_position	(ai().level_graph().vertex_position(enemy_level_vertex_id),enemy_level_vertex_id);
}

// He has been noticed far from the enemy and nobody has hit him yet : an experienced one does not fire, he runs back into the dark, sits there till they lose him
// and comes again from another side. False if there is nothing of it
bool CStalkerActionSuddenAttack::drop_back					(const CEntityAlive &enemy, const Fvector &enemy_position)
{
	static const float					arrived_distance = 1.f;

	if (!m_dark_cover) {
		if ((m_drop_back_count == MAX_DROP_BACK_COUNT) || !object().should_drop_back(enemy))
			return						(false);

		m_dark_cover					= object().find_dark_cover(enemy_position,MIN_DROP_BACK_STEP,MAX_DROP_BACK_STEP);
		if (!m_dark_cover)
			return						(false);

		m_drop_back_time				= Device.dwTimeGlobal;
		++m_drop_back_count;
		Msg								("PROBE_STEAL %d rank %d is noticed %.1f m off and drops back %.1f m, he is seen here %.2f, there %.2f",object().ID(),object().Rank(),object().Position().distance_to(enemy_position),object().Position().distance_to(m_dark_cover->position()),object().visible_part(object().Position(),enemy_position),object().visible_part(m_dark_cover->position(),enemy_position)); // PROBE
	}

	if (object().under_fire() || (Device.dwTimeGlobal >= m_drop_back_time + MAX_DROP_BACK_TIME))
		return							(false);

	if (object().Position().distance_to(m_dark_cover->position()) > arrived_distance) {
		object().movement().set_level_dest_vertex	(m_dark_cover->level_vertex_id());
		object().movement().set_desired_position	(&m_dark_cover->position());
		object().movement().set_body_state		(eBodyStateStand);
		object().movement().set_movement_type	(eMovementTypeRun);
		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection));
		return							(true);
	}

	object().movement().set_nearest_accessible_position	();
	object().movement().set_body_state	(eBodyStateCrouch);
	object().movement().set_movement_type	(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,enemy_position,true));

	u32 const							last_time_seen = enemy.visual_memory() ? enemy.visual_memory()->visible_object_time_last_seen(&object()) : u32(-1);
	if (enemy_see_me() || ((last_time_seen != u32(-1)) && (Device.dwTimeGlobal < last_time_seen + iFloor(object().stealth_style().m_hide_time))))
		return							(true);

	m_dark_cover						= 0;
	object().movement().set_movement_type	(eMovementTypeWalk);
	object().agent_manager().member().member	(&object()).detour	(true);
	Msg									("PROBE_STEAL %d rank %d has been lost and comes from another side",object().ID(),object().Rank()); // PROBE
	return								(true);
}

// the one who shoots well does not go nearer than he needs, there he would be noticed and lose what he has gained
float CStalkerActionSuddenAttack::sure_shot_distance		() const
{
	return								(SURE_SHOT_DISTANCE + _max(object().range().m_min - SURE_SHOT_DISTANCE,0.f)*_sqr(object().rank_cover()));
}

void CStalkerActionSuddenAttack::execute					()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute		();

	// comrades give him away, but not the one who has gone round the enemy : they draw the fire
	if ((object().agent_manager().member().combat_members().size() > 1) && !m_storage->property(eWorldPropertyEnemyDetoured) && !object().agent_manager().plan().can_steal_up(&object()))
		m_storage->set_property	(eWorldPropertyUseSuddenness,false);

	if (!object().memory().enemy().selected())
		return;

	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());

	if (!mem_object.m_object)
		return;

	bool const							hit = object().memory().hit().last_hit_time() > start_level_time();
	if (!hit && (m_dark_cover || enemy_see_me()) && drop_back(*object().memory().enemy().selected(),mem_object.m_object_params.m_position))
		return;

	// he has been noticed, an ordinary fight begins anew
	if (hit || m_dark_cover || enemy_see_me()) {
		Msg						("PROBE_STEAL %d rank %d gives it up %.1f m off : %s",object().ID(),object().Rank(),object().Position().distance_to(mem_object.m_object_params.m_position),hit ? "he is hit" : "he is noticed"); // PROBE
		m_storage->set_property	(eWorldPropertyUseSuddenness,	false);
		m_storage->set_property	(eWorldPropertyLookedOut,		false);
		m_storage->set_property	(eWorldPropertyPositionHolded,	false);
		m_storage->set_property	(eWorldPropertyEnemyDetoured,	false);
		return;
	}

	bool								visible_now = object().memory().visual().visible_now(object().memory().enemy().selected());
	if (visible_now)
		object().sight().setup			(CSightAction(object().memory().enemy().selected(),true));
	else
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));

	CMemberOrder						&order = object().agent_manager().member().member(&object());
	float const							distance = object().Position().distance_to(mem_object.m_object_params.m_position);
	bool const							sure = visible_now && (distance < (order.detour() ? SURE_SHOT_DISTANCE : sure_shot_distance()));
	if (!sure && freeze(*object().memory().enemy().selected())) {
		// it is better to go on where the other one does not look
		if ((distance >= WALK_TO_ENEMY_DISTANCE) && object().watched_by(*object().memory().enemy().selected()))
			order.detour				(true);
		m_approach_cover				= 0;
		return;
	}

	if (order.detour() && detour(mem_object.m_object_params.m_position))
		order.detour					(false);

	if (!order.detour())
		approach						(mem_object.m_object_params.m_position,mem_object.m_object_params.m_level_vertex_id);
	else {
		// from there he begins anew
		m_approach_cover				= 0;
		m_approach_distance				= flt_max;
	}

	if (order.detour() && object().agent_manager().plan().in_place(&object())) {
		// he waits for the others
	}
	else if (sure) {
		object().movement().set_body_state				(eBodyStateCrouch);
		object().movement().set_movement_type			(eMovementTypeStand);

		// when the enemy is within reach he strikes instead, that is another action
		if (object().should_attack_melee())
			m_storage->set_property	(eWorldPropertyUseSuddenness,	false);
		else
			fire					();
	}
	else if (distance >= (m_movement_type == eMovementTypeWalk ? 2.f*RUN_TO_ENEMY_DISTANCE : RUN_TO_ENEMY_DISTANCE)) {
		object().movement().set_body_state				(eBodyStateStand);
		object().movement().set_movement_type			(eMovementTypeRun);
		// here nobody hears how he loads his weapon, beside the enemy he does not touch it
		aim_ready_force_full							();
	}
	else {
		if (distance >= WALK_TO_ENEMY_DISTANCE) {
			object().movement().set_body_state			(eBodyStateStand);
			object().movement().set_movement_type		(eMovementTypeWalk);
			aim_ready									();
		}
		else {
			object().movement().set_body_state			(eBodyStateCrouch);
			object().movement().set_movement_type		(m_movement_type);
			aim_ready									();
		}
	}

	// he can come no nearer
	if (!order.detour() && !m_approach_cover && object().movement().path_completed())
		m_storage->set_property	(eWorldPropertyUseSuddenness,	false);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionKillEnemyIfPlayerOnThePath
//////////////////////////////////////////////////////////////////////////

CStalkerActionKillEnemyIfPlayerOnThePath::CStalkerActionKillEnemyIfPlayerOnThePath(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
}

void CStalkerActionKillEnemyIfPlayerOnThePath::initialize		()
{
	inherited::initialize				();
	
	object().movement().set_mental_state	(eMentalStateDanger);
	object().movement().set_movement_type	(eMovementTypeStand);
	object().movement().force_update		(true);

	m_storage->set_property					(eWorldPropertyInCover,false);
	m_storage->set_property					(eWorldPropertyLookedOut,false);
	m_storage->set_property					(eWorldPropertyPositionHolded,false);
	m_storage->set_property					(eWorldPropertyEnemyDetoured,false);

	play_attack_sound					();

	object().brain().affect_cover		(true);
}

void CStalkerActionKillEnemyIfPlayerOnThePath::finalize			()
{
	inherited::finalize					();

	object().movement().force_update	(false);
}

void CStalkerActionKillEnemyIfPlayerOnThePath::execute			()
{
#ifdef TEST_MENTAL_STATE
	VERIFY					((start_level_time() == Device.dwTimeGlobal) || (object().movement().mental_state() == eMentalStateDanger));
#endif // TEST_MENTAL_STATE

	inherited::execute					();
	
	object().sight().setup				(CSightAction(object().memory().enemy().selected(),true,true));

	fire								();

	CMemoryInfo							mem_object = object().memory().memory(object().memory().enemy().selected());
	Fvector								position = mem_object.m_object_params.m_position;
	const CCoverPoint					*point = object().best_cover(position);
	if (point) {
		object().movement().set_level_dest_vertex	(point->level_vertex_id());
		object().movement().set_desired_position	(&point->position());
	}
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionCriticalHit
//////////////////////////////////////////////////////////////////////////

CStalkerActionCriticalHit::CStalkerActionCriticalHit		(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object,action_name)
{
}

void CStalkerActionCriticalHit::initialize					()
{
	inherited::initialize					();
	
	object().brain().affect_cover			(false);
	object().movement().set_movement_type	(eMovementTypeStand);
	object().movement().set_mental_state	(eMentalStateDanger);

	if (object().memory().enemy().selected()) {
		u32									min_queue_size, max_queue_size, min_queue_interval, max_queue_interval;
		float								distance = object().memory().enemy().selected()->Position().distance_to(object().Position());
		select_queue_params					(distance,min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
		object().CObjectHandler::set_goal	(eObjectActionIdle,object().best_weapon(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
	}
	else
		object().CObjectHandler::set_goal	(eObjectActionIdle,object().best_weapon());

	object().sight().setup					(CSightAction(SightManager::eSightTypeCurrentDirection,true,true));
	object().sound().play					(eStalkerSoundInjuring);
}

void CStalkerActionCriticalHit::finalize					()
{
	inherited::finalize						();
	m_storage->set_property					(eWorldPropertyCriticallyWounded,false);
}

void CStalkerActionCriticalHit::execute						()
{
	inherited::execute						();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionThrowGrenade
//////////////////////////////////////////////////////////////////////////

CStalkerCombatActionThrowGrenade::CStalkerCombatActionThrowGrenade(CAI_Stalker *object, LPCSTR action_name) :
	inherited(object, action_name)
{
}

void CStalkerCombatActionThrowGrenade::initialize()
{
	inherited::initialize();

	object().movement().set_mental_state(eMentalStateDanger);

	const CInventoryItem					*grenade = object().inventory().m_slots[3].m_pIItem;
	VERIFY(grenade);
	m_grenade_id = grenade->object().ID();

	m_smoke = smart_cast<const CExplosive*>(grenade)->IsSmoke();
	m_target = object().throw_target();
	if (m_smoke)
		object().agent_manager().plan().on_smoke_thrown();

	object().movement().set_movement_type(eMovementTypeStand);
	object().movement().set_body_state(eBodyStateStand);
	object().agent_manager().member().cry_info_phrase(&object(), eStalkerSoundThrowGrenade);
	m_storage->set_property(eWorldPropertyStartedToThrowGrenade, true);
}

void CStalkerCombatActionThrowGrenade::finalize()
{
	inherited::finalize();

	m_storage->set_property(eWorldPropertyStartedToThrowGrenade, false);
}

void CStalkerCombatActionThrowGrenade::execute()
{
	inherited::execute();

	const CInventoryItem					*grenade = object().inventory().m_slots[3].m_pIItem;
	if (!grenade || grenade->object().ID() != m_grenade_id) {
		object().on_throw_completed();
		m_storage->set_property(eWorldPropertyStartedToThrowGrenade, false);
		return;
	}

	const CEntityAlive						*enemy = object().memory().enemy().selected();
	if (!enemy) {
		m_storage->set_property(eWorldPropertyStartedToThrowGrenade, false);
		return;
	}

	CMemoryInfo								mem_object = object().memory().memory(enemy);
	if (!mem_object.m_object) {
		m_storage->set_property(eWorldPropertyStartedToThrowGrenade, false);
		return;
	}

	Fvector	enemy_position;
	if (m_smoke) {
		enemy_position = m_target;
		object().sight().setup(CSightAction(SightManager::eSightTypePosition, m_target, true));
	}
	else if (object().memory().visual().visible_now(enemy)) {
		enemy_position = enemy->Position();
		object().sight().setup(CSightAction(enemy, true, true));
	}
	else {
		enemy_position = m_target;
		object().sight().setup(CSightAction(SightManager::eSightTypePosition, m_target, true));
	}

	// somebody has come there and the grenade is not in his hand yet
	if (!m_smoke && (object().inventory().ActiveItem() != grenade) && object().can_kill_member_by_throw(*smart_cast<const CGrenade*>(grenade), enemy_position)) {
		m_storage->set_property(eWorldPropertyStartedToThrowGrenade, false);
		return;
	}

	Fvector const enemy_direction = Fvector().sub(enemy_position, object().Position()).normalize_safe();
	Fvector const head_direction = Fvector().setHP(-object().movement().m_head.current.yaw, -object().movement().m_head.current.pitch);
	float const cos_alpha = head_direction.dotproduct(enemy_direction);

	if (_abs(acosf(cos_alpha)) >= PI_DIV_8)
		return;

	object().throw_target(enemy_position, m_smoke ? 0 : const_cast<CEntityAlive*>(enemy));

	u32										min_queue_size, max_queue_size, min_queue_interval, max_queue_interval;
	float									distance = enemy->Position().distance_to(object().Position());
	select_queue_params(distance, min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
	object().CObjectHandler::set_goal(eObjectActionFire1, &grenade->object(), min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionLaunchGrenade
//////////////////////////////////////////////////////////////////////////

static const u32	s_max_launch_time			= 20000;	// a rocket is loaded for long
static const float	s_max_launch_pitch			= PI_DIV_4;	// he does not bend back more, the grenade flies as steep as it needs
static const u32	s_max_friend_wait_time		= 3000;		// till a friend goes out of the way
static const u32	s_max_fire_time				= 1500;		// something has come before the barrel at the last moment
static const u32	s_search_target_interval	= 500;

CStalkerCombatActionLaunchGrenade::CStalkerCombatActionLaunchGrenade	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_state								(eStatePrepare),
	m_state_start_time					(0),
	m_next_search_time					(0),
	m_count								(0),
	m_launched_count					(0),
	m_ammo_elapsed						(0)
{
}

void CStalkerCombatActionLaunchGrenade::initialize	()
{
	inherited::initialize				();

	CWeapon								*weapon = object().grenade_launcher();
	u32 const							max_count = weapon ? object().launch_style(*weapon).m_max_count : 0;
	object().launch().m_weapon			= weapon;
	m_count								= max_count > 1 ? ::Random.randI(2,max_count + 1) : max_count;
	m_launched_count					= 0;
	m_storage->set_property				(eWorldPropertyStartedToLaunchGrenade,true);

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().brain().affect_cover		(true);
	set_state							(eStatePrepare);
}

void CStalkerCombatActionLaunchGrenade::finalize		()
{
	inherited::finalize					();

	// the shot has given him away, a rifleman goes on somewhere else
	bool const							leaves = m_launched_count && object().launch().m_weapon && smart_cast<CWeaponMagazinedWGrenade*>(object().launch().m_weapon);
	object().launch().m_weapon			= 0;
	object().launch().m_fires			= false;
	m_storage->set_property				(eWorldPropertyStartedToLaunchGrenade,	false);
	m_storage->set_property				(eWorldPropertyInCover,					false);
	m_storage->set_property				(eWorldPropertyLookedOut,				false);
	m_storage->set_property				(eWorldPropertyPositionHolded,			false);
	m_storage->set_property				(eWorldPropertyEnemyDetoured,			false);
	if (!object().g_Alive())
		return;

	object().on_launch_completed		(m_launched_count);
	if (leaves)
		object().best_cover_invalidate	();
	object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionLaunchGrenade::set_state	(EState state)
{
	static LPCSTR const names[] = {"prepares","goes","aims","fires","waits"}; CAI_Stalker::CLaunch const &launch = object().launch(); if (launch.m_weapon) Msg("PROBE_LAUNCHER %d %s with %s, target %.1f m off, %s, %s arc, place %.1f m off, loaded %d of %d",object().ID(),names[state],*launch.m_weapon->cNameSect(),launch.m_target.distance_to(object().Position()),launch.m_crouch ? "on a knee" : "standing",launch.m_steep ? "steep" : "flat",launch.m_place.distance_to(object().Position()),launch.m_weapon->GetAmmoElapsed(),m_count); // PROBE
	m_state								= state;
	m_state_start_time					= Device.dwTimeGlobal;
	m_next_search_time					= Device.dwTimeGlobal;
	object().launch().m_fires			= (state == eStateFire);
	if (state == eStateFire)
		m_ammo_elapsed					= object().launch().m_weapon->GetAmmoElapsed();

	bool const							go = (state == eStateGo);
	bool const							arc = object().launch().m_weapon && object().launch_style(*object().launch().m_weapon).m_arc;
	object().movement().set_body_state	((state == eStatePrepare) || (go && arc) || object().launch().m_crouch ? eBodyStateCrouch : eBodyStateStand);
	object().movement().set_movement_type	(go ? eMovementTypeWalk : eMovementTypeStand);
	if (go) {
		object().movement().set_level_dest_vertex	(object().launch().m_level_vertex_id);
		object().movement().set_desired_position	(&object().launch().m_place);
	}
	else
		object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionLaunchGrenade::finish		()
{
	object().launch().m_fires			= false;
	m_storage->set_property				(eWorldPropertyStartedToLaunchGrenade,false);
	if (object().memory().enemy().selected())
		aim_ready						();
}

bool CStalkerCombatActionLaunchGrenade::loaded		() const
{
	const CWeapon						*weapon = object().launch().m_weapon;
	if (!weapon || (object().inventory().ActiveItem() != weapon) || (weapon->GetState() != CWeapon::eIdle) || weapon->IsPending())
		return							(false);

	if (const CWeaponMagazinedWGrenade *launcher = smart_cast<const CWeaponMagazinedWGrenade*>(weapon))
		return							(launcher->grenade_mode() && launcher->GetGrenadeElapsed());

	// he does not begin with less than he means to launch
	return								(weapon->GetAmmoElapsed() >= _min(int(m_count - m_launched_count),weapon->GetSuitableAmmoTotal()));
}

void CStalkerCombatActionLaunchGrenade::set_weapon_goal	()
{
	CInventoryItem						*weapon = object().launch().m_weapon;
	bool const							fires = object().launch().m_fires;
	if (smart_cast<CWeaponMagazinedWGrenade*>(weapon))
		object().CObjectHandler::set_goal	(fires ? eObjectActionFire2 : eObjectActionAimReady2,weapon,1,1,300,300);
	else
		object().CObjectHandler::set_goal	(fires ? eObjectActionFire1 : ((m_state == eStatePrepare) && !loaded() ? eObjectActionAimForceFull1 : eObjectActionAimReady1),weapon,1,1,300,300);
}

bool CStalkerCombatActionLaunchGrenade::can_go_on	() const
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy || !enemy->g_Alive() || (Device.dwTimeGlobal > start_level_time() + s_max_launch_time) || (object().grenade_launcher() != object().launch().m_weapon))
		return							(false);

	// the others go in
	if (!object().agent_manager().plan().can_launch_grenade())
		return							(false);

	const SLaunchStyle					&style = object().launch_style(*object().launch().m_weapon);
	if (object().memory().visual().visible_now(enemy) && (object().Position().distance_to_sqr(enemy->Position()) < _sqr(object().launch_min_distance(*object().launch().m_weapon))))
		return							(false);

	// he is seen before he has begun, a rocket needs an open place
	return								(!style.m_arc || !enemy->human_being() || m_launched_count || !object().enemies_see_me());
}

bool CStalkerCombatActionLaunchGrenade::aim			()
{
	float								yaw, pitch;
	object().launch_direction(object().launch_position()).getHP	(yaw,pitch);
	object().sight().setup				(CSightAction(SightManager::eSightTypeDirection,Fvector().setHP(yaw,_min(pitch,s_max_launch_pitch)),true));
	object().sight().turning_in_place	(true);

	float const							aim_time = object().rank_delay()*object().launch_style(*object().launch().m_weapon).m_aim_time;
	return								((Device.dwTimeGlobal > m_state_start_time + iFloor(aim_time)) && (angle_difference(object().movement().m_head.current.yaw,-yaw) < PI_DIV_8/2.f));
}

void CStalkerCombatActionLaunchGrenade::execute		()
{
	inherited::execute					();

	CAI_Stalker::CLaunch				&launch = object().launch();
	bool const							in_hands = launch.m_weapon && (object().inventory().ActiveItem() == launch.m_weapon);

	if ((m_state == eStateFire) && in_hands && (launch.m_weapon->GetAmmoElapsed() < m_ammo_elapsed)) {
		++m_launched_count;
		Msg("PROBE_LAUNCHER %d has fired %d of %d at %.1f %.1f %.1f, %.1f m",object().ID(),m_launched_count,m_count,VPUSH(launch.m_target),launch.m_target.distance_to(object().Position())); // PROBE
		object().on_grenade_launched	();
		if ((m_launched_count == m_count) || !launch.m_weapon->GetAmmoElapsed()) {
			finish						();
			return;
		}
		// the next one falls near by, he looks for its target anew
		set_state						(eStateWait);
	}

	if (!can_go_on()) {
		Msg("PROBE_LAUNCHER %d gives it up in the state %d",object().ID(),m_state); // PROBE
		finish							();
		return;
	}

	if ((m_state == eStateAim) || (m_state == eStateFire)) {
		bool const						aimed = aim();
		if (aimed && (m_state == eStateAim)) {
			// a friend has come there, or something is before the barrel
			bool const					blocked = object().launch_blocked();
			if (blocked) Msg("PROBE_LAUNCHER %d holds: a friend or a thing is in the way to the target %.1f m off",object().ID(),launch.m_target.distance_to(object().Position())); // PROBE
			set_state					(blocked ? eStateWait : eStateFire);
		}
		else if ((m_state == eStateFire) && (Device.dwTimeGlobal >= m_state_start_time + s_max_fire_time))
			set_state					(eStateWait);
	}
	else if (m_state == eStateWait) {
		if (Device.dwTimeGlobal >= m_next_search_time) {
			m_next_search_time			= Device.dwTimeGlobal + s_search_target_interval;
			if (object().find_launch(*launch.m_weapon))
				set_state				(eStateGo);
		}
		if ((m_state == eStateWait) && (Device.dwTimeGlobal >= m_state_start_time + s_max_friend_wait_time)) {
			finish						();
			return;
		}
	}
	else {
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,launch.m_target,true));
		if (m_state == eStatePrepare) {
			// the enemy may be somewhere else now
			if (loaded()) {
				object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundThrowGrenade);
				set_state				(eStateWait);
			}
		}
		else if (object().movement().path_completed() && (object().Position().distance_to_sqr(launch.m_place) < _sqr(.5f)))
			set_state					(eStateAim);
	}

	set_weapon_goal						();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionAttackClose
//////////////////////////////////////////////////////////////////////////

static const u32	s_max_close_attack_time		= 9000;
static const u32	s_max_unseen_time			= 1500;		// he is there, and the enemy is not
static const float	s_max_enemy_step			= 1.5f;		// the enemy has moved, he needs another place
static const float	s_step_aside				= 2.f;		// after a shot, at least
static const float	s_walk_distance				= 2.5f;		// nearer than that he walks, with his face to the enemy

CStalkerCombatActionAttackClose::CStalkerCombatActionAttackClose	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_last_seen_time					(0),
	m_shot_count						(0),
	m_left_shot_count					(0),
	m_fired								(false)
{
}

void CStalkerCombatActionAttackClose::initialize	()
{
	inherited::initialize				();

	m_last_seen_time					= Device.dwTimeGlobal;
	m_shot_count						= object().shot_count();
	m_fired								= false;
	m_left_shot_count					= object().max_close_shot_count();
	// a master fires once or twice
	if (m_left_shot_count == 2)
		m_left_shot_count				= ::Random.randI(1,3);

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);
	object().brain().affect_cover		(false);

	m_storage->set_property				(eWorldPropertyStartedToAttackClose,	true);
	m_storage->set_property				(eWorldPropertyInCover,			false);
	m_storage->set_property				(eWorldPropertyLookedOut,		false);
	m_storage->set_property				(eWorldPropertyPositionHolded,	false);
	m_storage->set_property				(eWorldPropertyEnemyDetoured,	false);

	m_place								= object().Position();
	choose_place						(0.f);
	// the experienced keeps silent while nobody sees him
	if (object().enemies_see_me() || (object().max_close_shot_count() == u32(-1)))
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundAttackAlliesSingleEnemy);
	Msg									("PROBE_SHOTGUN %d rank %d attacks from %.1f m, place %.1f m off, distracted %d, plan %d, shots %d",object().ID(),object().Rank(),m_enemy_position.distance_to(object().Position()),m_place.distance_to(object().Position()),object().enemy_distracted(),int(object().agent_manager().plan().current_plan()),m_left_shot_count); // PROBE
}

void CStalkerCombatActionAttackClose::finalize		()
{
	inherited::finalize					();

	m_storage->set_property				(eWorldPropertyStartedToAttackClose,false);
	if (!object().g_Alive())
		return;

	object().on_close_attack_completed	();
	object().movement().set_nearest_accessible_position	();
}

// he hides, the shot has given him away
void CStalkerCombatActionAttackClose::finish		()
{
	Msg									("PROBE_SHOTGUN %d ends the attack after %.1f s, fired %d, ready %d, suppressed %d",object().ID(),float(Device.dwTimeGlobal - start_level_time())/1000.f,m_fired,object().ready_to_kill(),object().suppressed()); // PROBE
	m_storage->set_property				(eWorldPropertyStartedToAttackClose,false);
	if (m_fired || object().enemies_see_me())
		object().best_cover_invalidate	();
	if (object().memory().enemy().selected())
		aim_ready						();
}

bool CStalkerCombatActionAttackClose::arrived		() const
{
	return								(object().movement().path_completed() && (object().Position().distance_to_sqr(m_place) < _sqr(.7f)));
}

bool CStalkerCombatActionAttackClose::can_go_on		() const
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy || !enemy->g_Alive() || !object().ready_to_kill() || !m_left_shot_count || object().suppressed() || object().limps())
		return							(false);

	if (Device.dwTimeGlobal > start_level_time() + s_max_close_attack_time)
		return							(false);

	if (arrived() && (Device.dwTimeGlobal > m_last_seen_time + s_max_unseen_time))
		return							(false);

	// he has been hit on the way, only a novice runs on
	bool const							hit = object().memory().hit().last_hit_time() > start_level_time();
	return								(!hit || !object().too_far_to_kill_enemy(m_enemy_position) || (object().max_close_shot_count() == u32(-1)));
}

// if there is no better one he keeps that he has
void CStalkerCombatActionAttackClose::choose_place	(float min_step)
{
	const CEntityAlive					&enemy = *object().memory().enemy().selected();
	m_enemy_position					= object().memory().memory_position(&enemy);

	const CCoverPoint					*place = object().find_close_cover(enemy,min_step);
	if (!place)
		return;

	m_place								= place->position();
	object().movement().set_level_dest_vertex	(place->level_vertex_id());
	object().movement().set_desired_position	(&m_place);
}

void CStalkerCombatActionAttackClose::execute		()
{
	inherited::execute					();

	// a new cover begins to count them anew
	bool const							fired = object().shot_count() > m_shot_count;
	if (fired) {
		m_fired							= true;
		m_left_shot_count				-= _min(object().shot_count() - m_shot_count,m_left_shot_count);
	}
	m_shot_count						= object().shot_count();

	if (!can_go_on()) {
		finish							();
		return;
	}

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	Fvector const						enemy_position = object().memory().memory_position(enemy);
	bool const							visible = object().memory().visual().visible_now(enemy);
	if (visible)
		m_last_seen_time				= Device.dwTimeGlobal;

	if (enemy_position.distance_to_sqr(m_enemy_position) > _sqr(s_max_enemy_step))
		choose_place					(0.f);
	else if (arrived() && (fired || object().fire_blocked()))
		choose_place					(s_step_aside);

	bool const							near_place = object().Position().distance_to_sqr(m_place) < _sqr(s_walk_distance);
	object().movement().set_movement_type	(arrived() ? eMovementTypeStand : (near_place ? eMovementTypeWalk : eMovementTypeRun));

	if (visible)
		object().sight().setup			(CSightAction(enemy,true,true));
	else
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,enemy_position,true));

	if (visible && fire_make_sense() && object().good_shot(start_level_time()))
		fire							();
	else
		aim_ready						();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionGlobalAnimation
//////////////////////////////////////////////////////////////////////////

CStalkerCombatActionGlobalAnimation::CStalkerCombatActionGlobalAnimation	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name)
{
}

void CStalkerCombatActionGlobalAnimation::on_animation_end	()
{
}

void CStalkerCombatActionGlobalAnimation::get_up		()
{
}

bool CStalkerCombatActionGlobalAnimation::update_started	(CActionPlannerActionScript<CAI_Stalker> &planner)
{
	CPropertyStorage const				&storage = planner.CScriptActionPlanner::m_storage;
	bool const							moves = storage.property(eWorldPropertyStartedToJumpOver) || storage.property(eWorldPropertyStartedToKickThing);
	if ((moves && planner.object().animation().global_selector()) || storage.property(eWorldPropertyStartedToClimb)) {
		planner.current_action().execute	();
		return							(true);
	}

	if (!storage.property(eWorldPropertyStartedToLieDown) || !planner.initialized())
		return							(false);

	planner.solve						();
	if (planner.solution().front() != planner.current_action_id())
		smart_cast<CStalkerCombatActionGlobalAnimation*>(&planner.current_action())->get_up	();
	planner.current_action().execute	();
	return								(true);
}

// every part of the body has a blend of its own
void CStalkerCombatActionGlobalAnimation::tune_blends	(const CBlend &blend, float start_time, float finish_time, float accrue, float speed)
{
	struct tune : public IterateBlendsCallback {
		MotionID						m_motion;
		float							m_start_time;
		float							m_finish_time;
		float							m_accrue;
		float							m_speed;

		virtual void operator()			(CBlend &blend)
		{
			if (blend.motionID != m_motion)
				return;

			clamp						(blend.timeCurrent,m_start_time,m_finish_time);
			blend.blendAccrue			= m_accrue;
			blend.speed					= m_speed;
		}
	}									tune;
	tune.m_motion						= blend.motionID;
	tune.m_start_time					= start_time;
	tune.m_finish_time					= finish_time;
	tune.m_accrue						= accrue;
	tune.m_speed						= speed;
	smart_cast<IKinematicsAnimated*>(object().Visual())->LL_IterateBlends(tune);
}

// the body has been turned, the former animation must not be mixed in
void CStalkerCombatActionGlobalAnimation::drop_former_blends	(const CBlend &blend)
{
	struct drop : public IterateBlendsCallback {
		MotionID						m_motion;

		virtual void operator()			(CBlend &blend)
		{
			if (blend.motionID == m_motion)
				blend.blendAmount		= blend.blendPower;
			else if (blend.blend_state() == CBlend::eFalloff)
				blend.blendAmount		= 0.f;
		}
	}									drop;
	drop.m_motion						= blend.motionID;
	smart_cast<IKinematicsAnimated*>(object().Visual())->LL_IterateBlends(drop);
}

void CStalkerCombatActionGlobalAnimation::bind_global_selector	(bool hand_usage)
{
	CStalkerAnimationManager			&animation = object().animation();
	animation.global_selector			(CStalkerAnimationManager::AnimationSelector(this,&CStalkerCombatActionGlobalAnimation::select_animation));
	animation.global_callback			(CStalkerAnimationManager::AnimationCallback(this,&CStalkerCombatActionGlobalAnimation::on_animation_end));
	animation.global_hand_usage			(hand_usage);
}

void CStalkerCombatActionGlobalAnimation::unbind_global_selector	()
{
	CStalkerAnimationManager			&animation = object().animation();
	if (!animation.global_selector())
		return;

	animation.global_selector			(CStalkerAnimationManager::AnimationSelector());
	animation.global_callback			(CStalkerAnimationManager::AnimationCallback());
	animation.global_modifier			(CStalkerAnimationManager::AnimationModifier());
	animation.global_hand_usage			(false);

	object().sight().bone_aiming		();
	object().sight().enable				(true);
	animation.remove_bone_callbacks		();
	if (!object().g_Alive())
		return;

	animation.assign_bone_callbacks		();
	object().movement().m_head.current	= object().movement().m_body.current;
}

void CStalkerCombatActionGlobalAnimation::stop_fighting	()
{
	object().movement().set_desired_direction	(0);
	object().movement().set_nearest_accessible_position	();
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypeCurrentDirection,true,true));
	object().CObjectHandler::set_goal	(eObjectActionIdle,object().best_weapon());
	object().brain().affect_cover		(false);

	m_storage->set_property				(eWorldPropertyInCover,			false);
	m_storage->set_property				(eWorldPropertyLookedOut,		false);
	m_storage->set_property				(eWorldPropertyPositionHolded,	false);
	m_storage->set_property				(eWorldPropertyEnemyDetoured,	false);
}

static const float	s_kneel_distance			= .65f;		// so far before him his hands work
static const float	s_wounded_moved_distance	= 1.f;		// he has crawled away from the place that the other one has chosen
static const float	s_wounded_reached_distance	= 1.6f;

// if there is a wall or a crate on that side he takes another one
void CStalkerCombatActionGlobalAnimation::go_beside	(const CGameObject &body, const Fvector &side, Fvector &position)
{
	static const float					side_angles[] = { 0.f, PI_DIV_4, -PI_DIV_4, PI_DIV_2, -PI_DIV_2, PI };

	if (position.distance_to(body.Position()) > s_wounded_moved_distance) {
		float							yaw, pitch;
		side.getHP						(yaw,pitch);

		bool							movement_controller;
		motion_room::request			wish;
		motion_room::place				place;
		for (float angle : side_angles) {
			Fvector const				way = Fvector().mad(body.Position(),Fvector().setHP(yaw + angle,0.f),s_kneel_distance);
			wish.m_ways.push_back		([way](float) { return way; });
		}
		wish.m_object					= &object();
		wish.m_ignore_object			= &body;
		wish.m_position					= wish.m_ways.front()(0.f);
		wish.m_direction				= Fvector().setHP(yaw + PI,0.f);
		wish.m_motions.push_back		(select_animation(movement_controller));
		wish.m_min_time					= 0.f;
		if (wish.m_motions.front().valid())
			motion_room::find_place		(wish,place);
		else
			place.m_way					= 0;
		position						= wish.m_ways[place.m_way](0.f);
	}

	// there may be a wall behind him
	u32									level_vertex_id = ai().level_graph().check_position_in_direction(body.ai_location().level_vertex_id(),body.Position(),position);
	if (!ai().level_graph().valid_vertex_id(level_vertex_id)) {
		position						= body.Position();
		level_vertex_id					= body.ai_location().level_vertex_id();
	}

	object().movement().set_nearest_accessible_position	(position,level_vertex_id);
}

bool CStalkerCombatActionGlobalAnimation::beside	(const CGameObject &body) const
{
	return								(object().movement().path_completed() && (object().Position().distance_to(body.Position()) <= s_wounded_reached_distance));
}

// there are weapons without it
MotionID CStalkerCombatActionGlobalAnimation::check_corps_animation	(u32 slot) const
{
	string64							name;
	sprintf_s							(name,"cr_torso_%d_check_corps_0",slot);
	IKinematicsAnimated					*skeleton = smart_cast<IKinematicsAnimated*>(object().Visual());
	MotionID const						motion = skeleton->ID_Cycle_Safe(name);
	return								(motion ? motion : skeleton->ID_Cycle_Safe("cr_torso_2_check_corps_0"));
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionJumpOver
//////////////////////////////////////////////////////////////////////////

static const float	s_jump_blend_accrue			= 6.f;		// the run up is too short for the usual one
static const float	s_jump_blend_lift			= .12f;		// half way from the run to the jump he goes down sooner than his knees bend

static const u32	s_jump_run_up_time			= 2500;		// he gives it up if he has not jumped by then
static const u32	s_jump_sprint_time			= 1200;		// the one who flees has no time to stand before it
static const float	s_jump_max_turn				= PI_DIV_4;	// he turns the rest on the run
static const u32	s_jump_look_interval		= 100;

CStalkerCombatActionJumpOver::CStalkerCombatActionJumpOver	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_next_look_time					(0)
{
}

void CStalkerCombatActionJumpOver::initialize		()
{
	inherited::initialize				();

	m_hurdle							= object().hurdle();
	m_storage->set_property				(eWorldPropertyStartedToJumpOver,true);

	// he turns to a roll on the run
	set_destination						(m_hurdle.m_motion == smart_cover::hurdle::eMotionRoll ? m_hurdle.m_finish : m_hurdle.m_start);
	object().movement().set_desired_direction	(0);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);
	object().sight().setup				(CSightAction(SightManager::eSightTypePathDirection,true,true));

	// from a pose he jumps at once
	if (m_hurdle.m_description)
		jump							();
}

void CStalkerCombatActionJumpOver::finalize		()
{
	inherited::finalize					();

	if (m_storage->property(eWorldPropertyStartedToJumpOver))
		complete						();

	// he has only run up to it
	if (!object().animation().global_selector())
		return;

	unbind_global_selector				();
	Msg									("PROBE_JUMP %d ends at %.2f %.2f %.2f alive %d",object().ID(),VPUSH(object().Position()),object().g_Alive()); // PROBE
	if (!object().g_Alive())
		return;

	// something has stopped him half way
	Fvector								&position = object().Position();
	position							= position.distance_to_sqr(m_hurdle.m_finish) < position.distance_to_sqr(m_hurdle.m_start) ? m_hurdle.m_finish : m_hurdle.m_start;
	if (!object().wounded())
		object().character_physics_support()->CreateCharacter	();

	set_destination						(position);
}

void CStalkerCombatActionJumpOver::execute		()
{
	inherited::execute					();

	// he does not fire, and the one who flees does not aim
	bool const							flees = object().movement().target_mental_state() == eMentalStatePanic;
	if (object().memory().enemy().selected() && !flees)
		aim_ready						();

	// the body does not follow the head when the turn is small
	object().sight().turning_in_place	(true);
	if (object().animation().global_selector())
		return;

	// he has come to the wall and may be turned along it
	if (object().movement().path_completed())
		object().sight().setup			(CSightAction(SightManager::eSightTypeDirection,direction(),true));

	float								yaw, pitch;
	direction().getHP					(yaw,pitch);
	bool const							turned = angle_difference(object().movement().body_orientation().current.yaw,-yaw) <= s_jump_max_turn;
	if (turned && find_hurdle()) {
		jump							();
		return;
	}

	// it is too near for a roll now
	bool const							late = (m_hurdle.m_motion == smart_cover::hurdle::eMotionRoll) && (turned || object().movement().path_completed());
	// somebody has come in the way or at him
	if (late || (Device.dwTimeGlobal > start_level_time() + (flees ? s_jump_sprint_time : s_jump_run_up_time)) || object().should_attack_melee())
		complete						();
}

MotionID CStalkerCombatActionJumpOver::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(m_hurdle.motion(*smart_cast<IKinematicsAnimated*>(object().Visual())));
}

// from where he is now
bool CStalkerCombatActionJumpOver::find_hurdle		()
{
	smart_cover::hurdle					hurdle;
	bool const							found = m_hurdle.m_motion == smart_cover::hurdle::eMotionRoll ?
		smart_cover::find_roll(object().Position(),m_hurdle.m_finish,object().movement().speed(),&object(),hurdle) :
		smart_cover::find_near_hurdle(object().Position(),direction(),object().jump_speed(),&object(),hurdle);
	if (!found || !smart_cover::fits(hurdle,&object()))
		return							(false);

	m_hurdle							= hurdle;
	return								(true);
}

Fvector CStalkerCombatActionJumpOver::direction		() const
{
	Fvector								result = Fvector().sub(m_hurdle.m_finish,m_hurdle.m_start);
	result.y							= 0.f;
	return								(result.normalize());
}

void CStalkerCombatActionJumpOver::set_destination	(const Fvector &position)
{
	// he may stand where the level graph has no vertex
	u32 const							vertex_id = ai().level_graph().vertex_id(position);
	if (ai().level_graph().valid_vertex_id(vertex_id))
		object().movement().set_nearest_accessible_position	(position,vertex_id);
	else
		object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionJumpOver::jump			()
{
	Msg									("PROBE_JUMP %d rank %d %s starts at %.2f %.2f %.2f to %.2f %.2f %.2f run up %.2f lift %.2f movable %d speed %.1f animation %.2f",object().ID(),object().Rank(),m_hurdle.m_motion == smart_cover::hurdle::eMotionRoll ? "roll" : m_hurdle.m_description ? m_hurdle.m_description->motion_name("jump").c_str() : "jump",VPUSH(m_hurdle.m_start),VPUSH(m_hurdle.m_finish),m_hurdle.m_run_up,m_hurdle.m_lift,m_hurdle.m_movable,m_hurdle.m_speed,m_hurdle.m_animation_speed); // PROBE

	object().movement().set_movement_type		(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypeDirection,direction(),true));

	// he has been with his back to the wall, the animation is turned by as much
	if (m_hurdle.m_description) {
		CStalkerMovementManager			&movement = object().movement();
		float							yaw, pitch;
		direction().getHP				(yaw,pitch);
		movement.m_body.current.yaw		= movement.m_body.target.yaw	= -yaw;
		movement.m_head.current.yaw		= movement.m_head.target.yaw	= -yaw;
	}

	// nothing is pushed aside on the way
	object().character_physics_support()->movement()->DestroyCharacter	();

	object().animation().remove_bone_callbacks	();
	// he holds it with both hands in a roll and does not rise after it
	bool const							rolls = m_hurdle.m_motion == smart_cover::hurdle::eMotionRoll;
	if (rolls)
		object().movement().set_body_state	(eBodyStateCrouch);
	bind_global_selector				(!rolls);
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionJumpOver::move));
}

void CStalkerCombatActionJumpOver::move			(CBlend *blend)
{
	if (!blend)
		return;

	tune_blends							(*blend,m_hurdle.m_start_time,m_hurdle.m_finish_time,s_jump_blend_accrue,m_hurdle.m_animation_speed);
	if (m_hurdle.m_description)
		drop_former_blends				(*blend);

	// the frame ends with this position, whatever the movement manager has put there
	object().NET_Last.p_pos				= m_hurdle.position(*smart_cast<IKinematicsAnimated*>(object().Visual()),blend->timeCurrent);
	if (m_hurdle.m_motion != smart_cover::hurdle::eMotionClimb)
		object().NET_Last.p_pos.y		+= s_jump_blend_lift*4.f*blend->blendAmount*(1.f - blend->blendAmount);

	if (blend->timeCurrent >= m_hurdle.m_finish_time) {
		complete						();
		return;
	}

	// a man, a door or a crate : he stops before it, in the air it is too late
	if ((Device.dwTimeGlobal < m_next_look_time) || m_hurdle.flies(blend->timeCurrent))
		return;

	m_next_look_time					= Device.dwTimeGlobal + s_jump_look_interval;
	if (smart_cover::still_fits(m_hurdle,blend->timeCurrent,&object()))
		return;

	Msg									("PROBE_JUMP %d stops at %.2f of %.2f s, something is in the way",object().ID(),blend->timeCurrent,m_hurdle.m_finish_time); // PROBE
	m_hurdle.m_start					= m_hurdle.position(*smart_cast<IKinematicsAnimated*>(object().Visual()),blend->timeCurrent);
	m_hurdle.m_finish					= m_hurdle.m_start;
	complete							();
}

void CStalkerCombatActionJumpOver::complete		()
{
	m_storage->set_property				(eWorldPropertyStartedToJumpOver,false);
	object().on_jump_completed			();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionAttackMelee
//////////////////////////////////////////////////////////////////////////

static const float	s_shove_probability			= .35f;		// of a shove instead of a blow, when he can not fire
static const float	s_min_blow_speed			= .8f;		// of the animations, for a novice
static const float	s_max_blow_speed			= 1.3f;		// for the most experienced
static const float	s_blow_accrue				= 6.f;		// with a slower one there is no swing before the blow
static const float	s_recover_finish_time		= .7f;		// the weapon is before him again
static const float	s_shove_start_time			= .3f;		// his left hand is at the shoulder
static const float	s_shove_hit_time			= .65f;		// his arm is straight
static const float	s_shove_finish_time			= 1.f;
static const float	s_shove_lift				= .2f;		// up, on the ground the friction stops him half way
static const u32	s_max_blow_time				= 2500;		// longer than the slowest of them, if its end has been lost he does not strike for ever
static const float	s_max_blow_distance			= 2.7f;		// the enemy has gone, there is nobody to strike
static const float	s_blow_impulse				= 100.f;	// for the dead, the living stay where they are
static const float	s_blow_shake				= .5f;		// of the camera
static const float	s_shove_shake				= .3f;
static const u32	s_lock_accel_time			= 700;		// the actor can not run away at once

CStalkerCombatActionAttackMelee::CStalkerCombatActionAttackMelee	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_animation							(eMeleeAnimationBlow),
	m_slot								(0),
	m_enemy_hit							(false),
	m_blow_start_time					(0)
{
}

void CStalkerCombatActionAttackMelee::initialize		()
{
	inherited::initialize				();

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_nearest_accessible_position	();
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().brain().affect_cover		(false);

	m_storage->set_property				(eWorldPropertyInCover,			false);
	m_storage->set_property				(eWorldPropertyLookedOut,		false);
	m_storage->set_property				(eWorldPropertyPositionHolded,	false);
	m_storage->set_property				(eWorldPropertyEnemyDetoured,	false);
}

void CStalkerCombatActionAttackMelee::finalize		()
{
	inherited::finalize					();

	if (!!object().animation().global_selector())
		stop_animation					();

	if (object().g_Alive())
		object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionAttackMelee::execute		()
{
	inherited::execute					();

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (m_storage->property(eWorldPropertyStartedToAttackMelee)) {
		bool const						late = Device.dwTimeGlobal > m_blow_start_time + s_max_blow_time;
		bool const						gone = !enemy || !enemy->g_Alive() || !object().memory().visual().visible_now(enemy) || (object().Position().distance_to_sqr(enemy->Position()) > _sqr(s_max_blow_distance));
		if (late || gone) {
			Msg							("PROBE_MELEE %d breaks off after %d ms, late %d, enemy gone %d, %.1f m, animation %d slot %d, selector %d, blend %d",object().ID(),Device.dwTimeGlobal - m_blow_start_time,late,gone,enemy ? object().Position().distance_to(enemy->Position()) : -1.f,int(m_animation),m_slot,!!object().animation().global_selector(),object().animation().global().blend() != 0); // PROBE
			stop_animation				();
			return;
		}
	}
	else if (!!object().animation().global_selector())
		stop_animation					();

	if (!enemy)
		return;

	// an empty rifle is as good as a loaded one for it
	if (object().best_weapon())
		aim_ready						();
	else {
		CInventoryItem					*weapon = object().melee_weapon();
		object().CObjectHandler::set_goal	(eObjectActionIdle,weapon);
	}

	if (!m_storage->property(eWorldPropertyStartedToAttackMelee)) {
		if (!object().can_start_melee()) {
			approach					();
			return;
		}
		start_animation					();
	}

	object().sight().setup				(CSightAction(enemy,true));
	object().sight().turning_in_place	(true);
}

// he has no ammunition, his hands are all that he has
void CStalkerCombatActionAttackMelee::approach		()
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	CMemoryInfo							mem_object = object().memory().memory(enemy);
	if (!mem_object.m_object)
		return;

	if (object().memory().visual().visible_now(enemy))
		object().sight().setup			(CSightAction(enemy,true));
	else
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,mem_object.m_object_params.m_position,true));

	if (object().enemy_reached(*enemy)) {
		object().movement().set_movement_type	(eMovementTypeStand);
		return;
	}

	u32 const							level_vertex_id = mem_object.m_object_params.m_level_vertex_id;
	object().movement().set_nearest_accessible_position	(ai().level_graph().vertex_position(level_vertex_id),level_vertex_id);
	object().movement().set_movement_type		(eMovementTypeRun);
}

void CStalkerCombatActionAttackMelee::start_animation	()
{
	// the one who can fire needs only room for it
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	bool								shove = enemy->human_being() && (object().ready_to_kill() || (::Random.randF() < s_shove_probability));
	m_slot								= object().melee_slot();

	// a wall may be beside him
	MotionID const						motions[] = { object().melee_animation(eMeleeAnimationBlow,m_slot), object().melee_animation(eMeleeAnimationShove,m_slot) };
	xr_vector<MotionID>					choice(1,motions[shove]);
	if (enemy->human_being())
		choice.push_back				(motions[!shove]);
	shove								= object().find_motion(choice,0.f,enemy) == motions[1];
	m_animation							= shove ? eMeleeAnimationShove : eMeleeAnimationBlow;
	m_enemy_hit							= false;
	m_blow_start_time					= Device.dwTimeGlobal;
	m_storage->set_property				(eWorldPropertyStartedToAttackMelee,true);
	Msg									("PROBE_MELEE %d begins, animation %d slot %d, %s in his hands, %.1f m, ready to fire %d",object().ID(),int(m_animation),m_slot,object().inventory().ActiveItem() ? *object().inventory().ActiveItem()->object().cNameSect() : "nothing",object().Position().distance_to(object().memory().enemy().selected()->Position()),object().ready_to_kill()); // PROBE

	object().movement().set_nearest_accessible_position	();
	object().movement().set_movement_type		(eMovementTypeStand);

	object().animation().remove_bone_callbacks	();
	bind_global_selector				(shove);
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionAttackMelee::update_animation));
}

void CStalkerCombatActionAttackMelee::stop_animation	()
{
	m_storage->set_property				(eWorldPropertyStartedToAttackMelee,false);
	object().on_melee_completed			();
	unbind_global_selector				();
}

MotionID CStalkerCombatActionAttackMelee::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(m_storage->property(eWorldPropertyStartedToAttackMelee) ? object().melee_animation(m_animation,m_slot) : MotionID());
}

void CStalkerCombatActionAttackMelee::update_animation	(CBlend *blend)
{
	if (!blend)
		return;

	// every part of the body has a blend of its own
	struct tune : public IterateBlendsCallback {
		MotionID						m_motion;
		float							m_speed;
		float							m_start_time;

		virtual void operator()			(CBlend &blend)
		{
			if (blend.motionID != m_motion)
				return;

			blend.speed					= m_speed;
			blend.timeCurrent			= _max(blend.timeCurrent,m_start_time);
			blend.blendAccrue			= _max(blend.blendAccrue,s_blow_accrue);
		}
	}									tune;
	bool const							shove = m_animation == eMeleeAnimationShove;
	tune.m_motion						= blend->motionID;
	tune.m_speed						= 1.f/object().rank_delay();
	tune.m_start_time					= shove ? s_shove_start_time : 0.f;
	clamp								(tune.m_speed,s_min_blow_speed,s_max_blow_speed);
	smart_cast<IKinematicsAnimated*>(object().Visual())->LL_IterateBlends(tune);

	if (shove && !m_enemy_hit && (blend->timeCurrent >= s_shove_hit_time))
		hit_enemy						();

	// the blow itself is played to the end
	if ((m_animation != eMeleeAnimationBlow) && (blend->timeCurrent >= (shove ? s_shove_finish_time : s_recover_finish_time)))
		m_storage->set_property			(eWorldPropertyStartedToAttackMelee,false);
}

void CStalkerCombatActionAttackMelee::on_animation_end	()
{
	if (m_animation != eMeleeAnimationBlow)
		return;

	hit_enemy							();
	m_animation							= eMeleeAnimationRecover;
}

void CStalkerCombatActionAttackMelee::hit_enemy		()
{
	m_enemy_hit							= true;

	// he may have jumped back
	CEntityAlive						*enemy = const_cast<CEntityAlive*>(object().memory().enemy().selected());
	if (!enemy || !enemy->g_Alive() || !object().enemy_reached(*enemy))
		return;

	Fvector								direction = Fvector().sub(enemy->Position(),object().Position());
	direction.y							= 0.f;
	direction.normalize_safe			();

	bool const							pushed = m_animation == eMeleeAnimationShove;
	if (pushed)
		shove							(*enemy,direction);
	else
		hit								(*enemy,direction,object().melee_hit_power(),s_blow_impulse,"bip01_head");
	enemy->stun							(object().melee_stun_power(),object().Position());

	if (!m_hit_sound._handle())
		m_hit_sound.create				("affects\\hit_fist",st_Effect,sg_SourceType);
	Fvector								center;
	enemy->Center						(center);
	m_hit_sound.play_no_feedback		(&object(),0,0.f,&center);

	shake								(*enemy,direction,pushed ? s_shove_shake : s_blow_shake);
	if (CActor *actor = smart_cast<CActor*>(enemy))
		actor->lock_accel_for			(s_lock_accel_time);
}

void CStalkerCombatActionAttackMelee::shove			(CEntityAlive &enemy, const Fvector &direction)
{
	Fvector const						push = Fvector().set(direction.x,s_shove_lift,direction.z).normalize();
	if (CAI_Stalker *stalker = smart_cast<CAI_Stalker*>(&enemy))
		stalker->on_shove				(push,object().melee_shove_impulse());
	else
		enemy.character_physics_support()->movement()->ApplyImpulse	(push,object().melee_shove_impulse());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionStunned
//////////////////////////////////////////////////////////////////////////

// the times of the animations, the library has them for people under a psi emitter
static const float	s_fall_crouched_start_time	= .6f;		// he is low already
static const float	s_fall_finish_time			= 2.2f;		// he sits on his heels, both hands are at his head
static const float	s_rise_start_time			= 3.5f;		// the seconds before it he looks at the ground
static const float	s_rise_finish_time			= 6.6f;
static const float	s_rise_speed				= 1.6f;
static const u32	s_sway_count				= 3;

CStalkerCombatActionStunned::CStalkerCombatActionStunned	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_state								(eStateFall),
	m_slot								(0),
	m_sway								(1),
	m_fall_start_time					(0.f)
{
}

void CStalkerCombatActionStunned::initialize		()
{
	inherited::initialize				();

	m_state								= eStateFall;
	m_slot								= object().melee_slot() ? 1 : 0;
	m_sway								= 1 + object().ID()%s_sway_count;
	m_fall_start_time					= object().movement().body_state() == eBodyStateCrouch ? s_fall_crouched_start_time : 0.f;

	stop_fighting						();
	object().sound().play				(eStalkerSoundInjuring);
	m_storage->set_property				(eWorldPropertyStartedToKneel,	true);
	if (!object().seized())
		object().find_motion			(xr_vector<MotionID>(1,motion()),PI_DIV_2);

	object().animation().remove_bone_callbacks	();
	bind_global_selector				();
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionStunned::update_animation));
}

void CStalkerCombatActionStunned::finalize		()
{
	inherited::finalize					();

	m_storage->set_property				(eWorldPropertyStartedToKneel,false);
	unbind_global_selector				();
}

void CStalkerCombatActionStunned::execute		()
{
	inherited::execute					();

	// his model has no such animation, or a scene plays its own
	if (!object().stunned() && (!motion() || (object().awareness() >= 1.f)))
		m_storage->set_property			(eWorldPropertyStartedToKneel,false);
}

MotionID CStalkerCombatActionStunned::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(motion());
}

MotionID CStalkerCombatActionStunned::motion		() const
{
	if (object().seized())
		return							(object().seize_motion());

	static LPCSTR const					names[] = { "idle_0_to_psy_%d_idle_0", "psy_%d_idle_%d", "psy_%d_idle_0_to_idle_0" };

	string64							name;
	sprintf_s							(name,names[m_state],m_slot,m_sway);
	return								(smart_cast<IKinematicsAnimated*>(object().Visual())->ID_Cycle_Safe(name));
}

void CStalkerCombatActionStunned::update_animation	(CBlend *blend)
{
	if (!blend || (blend->motionID != motion()))
		return;

	// when he is free he stays on his knees for a while
	if (object().seized()) {
		m_state							= eStateSway;
		return;
	}

	// every part of the body has a blend of its own
	struct tune : public IterateBlendsCallback {
		MotionID						m_motion;
		float							m_speed;
		float							m_start_time;

		virtual void operator()			(CBlend &blend)
		{
			if (blend.motionID != m_motion)
				return;

			blend.speed					= m_speed;
			blend.timeCurrent			= _max(blend.timeCurrent,m_start_time);
		}
	}									tune;
	tune.m_motion						= blend->motionID;
	tune.m_speed						= m_state == eStateRise ? s_rise_speed : 1.f;
	tune.m_start_time					= m_state == eStateFall ? m_fall_start_time : (m_state == eStateRise ? s_rise_start_time : 0.f);
	smart_cast<IKinematicsAnimated*>(object().Visual())->LL_IterateBlends(tune);

	if (m_state == eStateRise) {
		if (blend->timeCurrent >= s_rise_finish_time)
			m_storage->set_property		(eWorldPropertyStartedToKneel,false);
		return;
	}

	if ((m_state == eStateFall) && (blend->timeCurrent < s_fall_finish_time))
		return;

	m_state								= object().stunned() ? eStateSway : eStateRise;
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionBlinded
//////////////////////////////////////////////////////////////////////////

static const u32	s_grope_time				= 3000;		// some of the motions are longer
static const u32	s_grope_motion_count		= 3;

CStalkerCombatActionBlinded::CStalkerCombatActionBlinded	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name)
{
}

void CStalkerCombatActionBlinded::initialize		()
{
	inherited::initialize				();

	Msg									("PROBE_BLINDED %d rank %d gropes, blindness %.2f",object().ID(),object().Rank(),object().blindness()); // PROBE
	stop_fighting						();
	m_storage->set_property				(eWorldPropertyStartedToGrope,	true);

	xr_vector<MotionID>					motions;
	u32 const							first = ::Random.randI(s_grope_motion_count);
	for (u32 i = 0; i < s_grope_motion_count; ++i) {
		string64						name;
		sprintf_s						(name,"norm_2_dazzle_light_%d",(first + i)%s_grope_motion_count);
		motions.push_back				(smart_cast<IKinematicsAnimated*>(object().Visual())->ID_Cycle_Safe(name));
	}
	m_motion							= object().find_motion(motions,PI_DIV_2);

	object().animation().remove_bone_callbacks	();
	bind_global_selector				(true);
}

void CStalkerCombatActionBlinded::finalize		()
{
	inherited::finalize					();

	m_storage->set_property				(eWorldPropertyStartedToGrope,false);
	unbind_global_selector				();
}

void CStalkerCombatActionBlinded::execute		()
{
	inherited::execute					();

	// his model has no such animation, the smoke has gone, or somebody is upon him
	if (!m_motion || !object().blinded() || object().enemy_near() || (Device.dwTimeGlobal > start_level_time() + s_grope_time))
		m_storage->set_property			(eWorldPropertyStartedToGrope,false);
}

MotionID CStalkerCombatActionBlinded::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(m_storage->property(eWorldPropertyStartedToGrope) ? m_motion : MotionID());
}

void CStalkerCombatActionBlinded::on_animation_end	()
{
	m_storage->set_property				(eWorldPropertyStartedToGrope,false);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionFrightened
//////////////////////////////////////////////////////////////////////////

static const float	s_squat_rank_fright			= .7f;
static LPCSTR const	s_squat_motion				= "norm_panic_stand_0";
static LPCSTR const	s_cower_motions[]			= { "ispug_0", "ispug_1", "ispug_3" };	// of the states

CStalkerCombatActionFrightened::CStalkerCombatActionFrightened	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_state								(eStateCower),
	m_squats							(false)
{
}

void CStalkerCombatActionFrightened::initialize	()
{
	inherited::initialize				();

	m_state								= eStateCower;
	m_squats							= (object().movement().body_state() == eBodyStateCrouch) || (object().rank_fright() > s_squat_rank_fright);

	stop_fighting						();

	// one of the two needs less room than the other
	IKinematicsAnimated					&animated = *smart_cast<IKinematicsAnimated*>(object().Visual());
	MotionID const						squat = animated.ID_Cycle_Safe(s_squat_motion), cower = animated.ID_Cycle_Safe(s_cower_motions[eStateCower]);
	xr_vector<MotionID>					motions(1,m_squats ? squat : cower);
	motions.push_back					(m_squats ? cower : squat);
	m_squats							= object().find_motion(motions,PI_DIV_2) == squat;
	if (m_squats)
		object().movement().set_body_state	(eBodyStateCrouch);
	if (object().memory().enemy().selected())
		play_panic_sound				();
	m_storage->set_property				(eWorldPropertyStartedToCower,	true);

	object().animation().remove_bone_callbacks	();
	bind_global_selector				(true);
}

void CStalkerCombatActionFrightened::finalize	()
{
	inherited::finalize					();

	Msg									("PROBE_FRIGHT %d rank %d reason %d : %s for %d ms",object().ID(),object().Rank(),int(object().fright()),m_squats ? "squatted" : "cowered",Device.dwTimeGlobal - start_level_time()); // PROBE
	m_storage->set_property				(eWorldPropertyStartedToCower,false);
	unbind_global_selector				();
}

void CStalkerCombatActionFrightened::execute	()
{
	inherited::execute					();

	// his model has no such animation
	if (!motion())
		object().calm_down				();

	if (object().frightened() || (m_state == eStateRise))
		return;

	// before a grenade or an enemy nobody gets up slowly
	bool const							hurries = object().enemy_near() || (object().fright() == eFrightGrenade);
	if ((m_state == eStateHold) && !m_squats && !hurries)
		m_state							= eStateRise;
	else
		m_storage->set_property			(eWorldPropertyStartedToCower,false);
}

MotionID CStalkerCombatActionFrightened::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(m_storage->property(eWorldPropertyStartedToCower) ? motion() : MotionID());
}

MotionID CStalkerCombatActionFrightened::motion	() const
{
	return								(smart_cast<IKinematicsAnimated*>(object().Visual())->ID_Cycle_Safe(m_squats ? s_squat_motion : s_cower_motions[m_state]));
}

void CStalkerCombatActionFrightened::on_animation_end	()
{
	switch (m_state) {
		case eStateCower	: m_state = eStateHold;	break;
		case eStateRise		: m_storage->set_property(eWorldPropertyStartedToCower,false);	break;
	}
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionHelpWounded
//////////////////////////////////////////////////////////////////////////

static const float	s_medkit_speed				= 1.8f;		// of the motion, without a medkit it is played as it is
static const float	s_medkit_given_time			= 1.8f;		// of the motion, his hand has been at the wounded
static const float	s_bare_hands_probability	= .35f;		// that it helps without a medkit, for the most experienced

CStalkerCombatActionHelpWounded::CStalkerCombatActionHelpWounded	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_slot								(0)
{
}

void CStalkerCombatActionHelpWounded::initialize		()
{
	inherited::initialize				();

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().brain().affect_cover		(false);

	m_storage->set_property				(eWorldPropertyInCover,			false);
	m_storage->set_property				(eWorldPropertyLookedOut,		false);
	m_storage->set_property				(eWorldPropertyPositionHolded,	false);
	m_storage->set_property				(eWorldPropertyEnemyDetoured,	false);

	m_position							= object().Position();
}

void CStalkerCombatActionHelpWounded::finalize		()
{
	inherited::finalize					();

	unbind_global_selector				();
	if (object().g_Alive())
		object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionHelpWounded::execute		()
{
	inherited::execute					();

	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (!object().memory().enemy().selected() || (plan.helper() != &object()))
		return;

	const CAI_Stalker					&wounded = *plan.helped();
	if (!object().animation().global_selector()) {
		if (!beside(wounded)) {
			approach					(wounded);
			return;
		}
		start_animation					();
	}

	aim_ready							();
	object().movement().set_body_state			(eBodyStateCrouch);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,wounded.Position(),true));
	object().sight().turning_in_place	(true);
}

MotionID CStalkerCombatActionHelpWounded::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(check_corps_animation(m_slot));
}

void CStalkerCombatActionHelpWounded::start_animation	()
{
	m_slot								= object().melee_slot();
	object().animation().remove_bone_callbacks	();
	bind_global_selector				(true);
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionHelpWounded::update_animation));

	// he speaks about it
	if (medkit())
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundHelpWounded);
}

void CStalkerCombatActionHelpWounded::update_animation	(CBlend *blend)
{
	CAgentPlanManager					&plan = object().agent_manager().plan();
	if (!blend || (plan.helper() != &object()))
		return;

	// every part of the body has a blend of its own
	struct tune : public IterateBlendsCallback {
		MotionID						m_motion;
		float							m_speed;

		virtual void operator()			(CBlend &blend)
		{
			if (blend.motionID == m_motion)
				blend.speed				= m_speed;
		}
	}									tune;
	CInventoryItem						*medkit = this->medkit();
	tune.m_motion						= blend->motionID;
	tune.m_speed						= medkit ? s_medkit_speed : 1.f;
	smart_cast<IKinematicsAnimated*>(object().Visual())->LL_IterateBlends(tune);

	// bullets pass near them or the enemy comes up : he leaves him the medkit
	if (!medkit || (blend->timeCurrent < s_medkit_given_time) || (fis_zero(object().suppression()) && !object().under_fire()))
		return;

	Msg("PROBE_HELP %s leaves a medkit to %s, suppression %.2f under fire %d, health %.2f",*object().cName(),*plan.helped()->cName(),object().suppression(),object().under_fire(),plan.helped()->GetfHealth()); // PROBE
	medkit->object().DestroyObject		();
	plan.helped()->on_medkit_given		();
	plan.on_help_completed				();
}

void CStalkerCombatActionHelpWounded::on_animation_end	()
{
	CAgentPlanManager					&plan = object().agent_manager().plan();
	if (plan.helper() != &object())
		return;

	CInventoryItem						*medkit = this->medkit();
	bool const							helps = medkit || (::Random.randF() < s_bare_hands_probability*object().rank_cover());
	Msg("PROBE_HELP %s %s %s, medkit %d, health %.2f",*object().cName(),helps ? "gets up" : "could not help",*plan.helped()->cName(),!!medkit,plan.helped()->GetfHealth()); // PROBE
	if (medkit)
		medkit->object().DestroyObject	();
	if (helps) {
		plan.helped()->recover			();
		object().agent_manager().member().cry_info_phrase	(plan.helped(),eStalkerSoundThanks);
	}
	plan.on_help_completed				();
}

CInventoryItem *CStalkerCombatActionHelpWounded::medkit	() const
{
	CInventoryItem						*medkit = object().medkit();
	return								(medkit ? medkit : object().agent_manager().plan().helped()->medkit());
}

// the wounded lies between him and the enemy, his back looks to the safe side
void CStalkerCombatActionHelpWounded::approach		(const CAI_Stalker &wounded)
{
	m_slot								= object().melee_slot();
	go_beside							(wounded,Fvector().sub(wounded.Position(),object().memory().memory_position(object().memory().enemy().selected())),m_position);
	object().movement().set_body_state			(eBodyStateStand);
	object().movement().set_movement_type		(eMovementTypeRun);
	object().sight().setup				(CSightAction(SightManager::eSightTypePathDirection));

	if (fire_make_sense())
		fire							();
	else
		aim_ready						();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionHeal
//////////////////////////////////////////////////////////////////////////

CStalkerCombatActionHeal::CStalkerCombatActionHeal	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name)
{
}

void CStalkerCombatActionHeal::initialize		()
{
	inherited::initialize				();

	object().movement().set_desired_direction	(0);
	object().movement().set_nearest_accessible_position	();
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_body_state			(eBodyStateCrouch);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypeCurrentDirection,true));
	object().CObjectHandler::set_goal	(eObjectActionIdle,object().best_weapon());
	object().brain().affect_cover		(true);

	start_animation						();
}

void CStalkerCombatActionHeal::finalize		()
{
	inherited::finalize					();

	unbind_global_selector				();
	if (m_storage->property(eWorldPropertyStartedToHeal) && object().g_Alive())
		object().on_healing_broken		();
	m_storage->set_property				(eWorldPropertyStartedToHeal,false);
}

void CStalkerCombatActionHeal::execute		()
{
	inherited::execute					();

	// after a bandage comes a medkit
	if (!m_storage->property(eWorldPropertyStartedToHeal))
		start_animation					();
}

void CStalkerCombatActionHeal::start_animation	()
{
	m_motion							= object().healing_motion();
	if (!m_motion)
		return;

	m_storage->set_property				(eWorldPropertyStartedToHeal,true);
	object().animation().remove_bone_callbacks	();
	object().animation().global().make_inactual	();
	bind_global_selector				(true);
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(&object(),&CAI_Stalker::update_healing_motion));
	object().on_healing_started			();
}

MotionID CStalkerCombatActionHeal::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(m_motion);
}

void CStalkerCombatActionHeal::on_animation_end	()
{
	object().on_healing_completed		();
	m_storage->set_property				(eWorldPropertyStartedToHeal,false);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionSearchBody
//////////////////////////////////////////////////////////////////////////

CStalkerCombatActionSearchBody::CStalkerCombatActionSearchBody	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_slot								(0)
{
}

void CStalkerCombatActionSearchBody::initialize		()
{
	inherited::initialize				();

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().CObjectHandler::set_goal	(eObjectActionIdle,object().best_weapon());

	m_position							= object().Position();
}

void CStalkerCombatActionSearchBody::finalize		()
{
	inherited::finalize					();

	unbind_global_selector				();
	if (!object().g_Alive())
		return;

	object().movement().set_nearest_accessible_position	();
	object().movement().set_body_state			(eBodyStateStand);
}

void CStalkerCombatActionSearchBody::execute		()
{
	inherited::execute					();

	const CAI_Stalker					*body = object().body_to_search();
	if (!body)
		return;

	if (!object().animation().global_selector()) {
		m_slot							= object().melee_slot();
		if (!beside(*body)) {
			go_beside					(*body,Fvector().sub(object().Position(),body->Position()),m_position);
			object().movement().set_body_state		(eBodyStateStand);
			object().movement().set_movement_type	(eMovementTypeWalk);
			object().sight().setup		(CSightAction(SightManager::eSightTypePathDirection));
			return;
		}
		object().animation().remove_bone_callbacks	();
		bind_global_selector			(true);
	}

	object().movement().set_body_state			(eBodyStateCrouch);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,body->Position(),true));
	object().sight().turning_in_place	(true);
}

MotionID CStalkerCombatActionSearchBody::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(check_corps_animation(m_slot));
}

void CStalkerCombatActionSearchBody::on_animation_end	()
{
	object().on_search_completed		();
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionSmartCover
//////////////////////////////////////////////////////////////////////////

static const float	s_wait_enemy_in_smart_cover_time	= 30000.f;
static const float	s_wait_enemy_rank_factor			= .7f;		// a master waits nine seconds
static const float	s_come_closer_time					= 10000.f;	// the same, of the most experienced with a shotgun
static const float	s_hide_after_member_death_time		= 4000.f;	// of a man of the middle rank
static const u32	s_enemy_lost_time					= 1000;		// nobody has seen him for so long
static const u32	s_enter_time						= 2500;
static const u32	s_walk_time							= 1700;		// of it he goes to the place with his feet
static const float	s_max_slide							= .3f;		// nearer than that he is moved there, it is not seen
static const float	s_slide_speed						= .5f;
static const float	s_enter_speed						= 1.5f;
static const float	s_same_place_distance				= .5f;
static const u32	s_step_time							= 1500;		// something has stopped him
static const float	s_step_speed						= 1.6f;
static const float	s_step_precision					= .05f;
static const u32	s_seen_time							= 700;		// he has not hidden at once
static const float	s_open_side_distance				= 8.f;		// he does not wait when the one who sees him is so near
static const u32	s_stand_up_time						= 500;		// without attack_in, attack_idle is mixed in that long
static const u32	s_enemy_found_time					= 3000;		// he has seen him so long ago and knows where to fire
static const u32	s_enemy_forgotten_time				= 10000;	// and does not fire where he was then
static const float	s_look_chance						= .25f;		// or he comes out to fire at once
static const float	s_look_for_lost_chance				= .75f;
static const float	s_blind_fire_rank_factor			= .7f;		// a novice fires blindly in three cases of four, a master in one of three
static const u32	s_blind_fire_known_time				= 10000;	// he has seen or heard the enemy so long ago
static const float	s_blind_fire_friend_radius			= 5.f;		// round the enemy
static const float	s_blind_fire_min_distance			= 2.5f;		// to a wall before the barrel
static const float	s_reload_min_speed					= .7f;		// a shotgun is loaded by one cartridge, its time is short
static const float	s_reload_max_speed					= 1.3f;
static const float	s_throw_mix_time					= .05f;		// so long before its end one motion of a throw goes over to another, seconds

static const float	s_machine_gun_idle_factor			= .3f;		// a machine gunner makes short pauses
static const float	s_machine_gun_fire_factor			= 3.f;		// and long bursts
static const u32	s_sniper_wait_time					= 4000;
static const float	s_near_lying_distance				= 20.f;		// it is time to get up

// a machine gun fires till the belt is nearly empty, a shotgun is loaded by one cartridge whenever there is time
static bool need_reload								(const CWeapon &weapon)
{
	float const							part = weapon.ef_weapon_type() == 10 ? .1f : (weapon.ef_weapon_type() == 9 ? .67f : .34f);
	return								(weapon.GetAmmoElapsed() <= iFloor(part*float(weapon.GetAmmoMagSize())));
}

static bool enemy_seen_lately						(const CAI_Stalker &object, u32 time)
{
	const CEntityAlive					*enemy = object.memory().enemy().selected();
	u32 const							last_time_seen = enemy ? object.memory().visual().visible_object_time_last_seen(enemy) : u32(-1);
	return								((last_time_seen != u32(-1)) && (Device.dwTimeGlobal < last_time_seen + time));
}

CStalkerCombatActionSmartCover::CStalkerCombatActionSmartCover	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_state								(eStateEnter),
	m_state_start_time					(0),
	m_state_end_time					(0),
	m_last_shot_count					(0),
	m_blind_fire_time					(0)
{
}

void CStalkerCombatActionSmartCover::initialize		()
{
	inherited::initialize				();

	m_loophole							= smart_cover::loophole();
	object().movement().set_desired_direction	(0);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().movement().set_movement_type		(eMovementTypeStand);
	object().movement().set_nearest_accessible_position	();
	object().brain().affect_cover		(true);
}

void CStalkerCombatActionSmartCover::finalize		()
{
	inherited::finalize					();

	Msg									("PROBE_POSE %d leaves after %.1f s in state %d",object().ID(),float(Device.dwTimeGlobal - start_level_time())/1000.f,m_state); // PROBE
	unbind_global_selector				();
	m_storage->set_property				(eWorldPropertyStartedToLieDown,false);
	if (!object().g_Alive())
		return;

	object().movement().set_nearest_accessible_position	();
	// he gives the place up, or he would go into it again as soon as the enemy makes a step back
	if (object().enemy_near())
		object().best_cover_invalidate	();
}

void CStalkerCombatActionSmartCover::execute		()
{
	inherited::execute					();

	if (m_state == eStateGetUp) {
		if (m_storage->property(eWorldPropertyStartedToLieDown))
			return;

		// he is on his feet and may take another place
		m_loophole						= smart_cover::loophole();
		set_state						(eStateEnter);
	}

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	const CCoverPoint					*cover = object().current_best_cover();
	if (!enemy || !cover)
		return;

	CMemoryInfo							mem_object = object().memory().memory(enemy);
	if (!mem_object.m_object)
		return;

	const smart_cover::loophole			*loophole = object().best_loophole(*cover,mem_object.m_object_params.m_position);
	if (!loophole)
		return;

	// the place is found anew with every step of the enemy, a little beside the last one : he would enter his pose again and again and tremble there
	bool const							other_place = (loophole->m_description != m_loophole.m_description) || (loophole->m_position.distance_to(m_loophole.m_position) > s_same_place_distance);
	if (!m_loophole.m_description || (other_place && !stays())) {
		if (m_storage->property(eWorldPropertyStartedToLieDown)) {
			get_up						();
			return;
		}

		m_loophole						= *loophole;
		object().movement().set_body_state	(m_loophole.m_description->m_crouch ? eBodyStateCrouch : eBodyStateStand);
		set_state						(eStateEnter);
	}

	// a wall that does not hide him is no cover, he must not stay with his back to the enemy or let him come close;
	// and it is no use to lean out when the enemy has moved behind the edge of the same wall, or a friend is before the barrel
	// the one who lies is seen, but it is hard to hit him; he only must not let anybody come near
	bool const							lies = !m_loophole.m_description->has_wall();
	bool const							found = lies && !object().sniper() ? object().memory().hit().last_hit_time() > start_level_time() : enemy_see_me();
	bool const							open_side = object().Position().distance_to_sqr(enemy->Position()) < _sqr(s_open_side_distance);
	bool const							hidden = (m_state == eStateEnter) || (m_state == eStateIdle) || (m_state == eStateReload);
	bool const							seen = hidden && (open_side || (Device.dwTimeGlobal > m_state_start_time + s_seen_time)) && found;
	bool const							near_enemy = object().memory().visual().visible_now(enemy) && (object().Position().distance_to_sqr(enemy->Position()) < _sqr(lies ? s_near_lying_distance : MIN_SUITABLE_ENEMY_DISTANCE));
	bool const							blocked = (m_state == eStateFire) && object().fire_blocked();
	bool const							known = (m_state == eStateIdle) && object().should_change_place();
	bool const							no_use = seen || blocked || known || ((m_state == eStateIdle) && !m_loophole.can_fire(mem_object.m_object_params.m_position,&object()));
	if (near_enemy || (no_use && !stays())) {
		Msg								("PROBE_POSE %d gives up after %.1f s in state %d : near %d seen %d blocked %d known %d",object().ID(),float(Device.dwTimeGlobal - start_level_time())/1000.f,m_state,near_enemy,seen,blocked,known); // PROBE
		object().best_cover_invalidate	();
		return;
	}

	if (m_state == eStateEnter)
		enter							();

	CWeapon								*weapon = smart_cast<CWeapon*>(object().best_weapon());
	if ((m_state == eStateIdle) && weapon && !need_reload(*weapon) && can_throw_grenade() && object().should_throw_grenade()) {
		if (smart_cast<const CGrenade*>(object().inventory().ItemFromSlot(GRENADE_SLOT))->IsSmoke())
			object().agent_manager().plan().on_smoke_thrown();
		object().agent_manager().member().cry_info_phrase	(&object(),eStalkerSoundThrowGrenade);
		set_state						(eStateThrowStart);
	}

	if ((m_state == eStateFire) && fire_at_thing())
		return;

	setup_sight							();

	// he fires where the enemy has hidden too, it keeps him there
	if ((m_state == eStateFire) && fire_make_sense() && object().good_shot(m_state_start_time)) {
		CAgentMemberManager				&member = object().agent_manager().member();
		if (member.cover_detouring())
			member.cry_noninfo_phrase	(&object(),eStalkerSoundNeedBackup);
		fire							();
	}
	// friends are thought of as in any fire, but the spread is several times wider now
	else if (m_state == eStateBlind)
		object().CObjectHandler::set_goal	(eObjectActionFire1,object().best_weapon(),4,8,300,600);
	else if ((m_state == eStateReload) || ((m_state == eStateIdle) && weapon && need_reload(*weapon) && (!weapon->GetAmmoElapsed() || object().agent_manager().plan().can_reload(&object()))))
		aim_ready_force_full			();
	else
		aim_ready						();

	if ((m_state != eStateIdle) && (m_state != eStateDetour))
		return;

	// while he hides he may find that there is a better place now
	if ((object().best_cover(mem_object.m_object_params.m_position) != cover) || object().lies_in_wait())
		return;

	u32									last_time_seen = object().memory().visual().visible_object_time_last_seen(enemy);
	bool const							waits = object().waits_for_enemy();
	if ((last_time_seen == u32(-1)) || (waits && (last_time_seen < start_level_time())))
		last_time_seen					= start_level_time();
	// with a shotgun it is no use to wait where he is, and the experienced does not sit behind a wall for long when nobody shows himself.
	// In a squad the plan says who may go
	bool const							alone = (object().agent_manager().member().combat_members().size() < 2) && !waits && !object().limps() && !object().outmatched();
	float								wait_time = s_wait_enemy_in_smart_cover_time;
	if (alone || object().agent_manager().plan().can_detour(&object()))
		wait_time						= object().comes_closer(mem_object.m_object_params.m_position) ? object().rank_cover()*s_come_closer_time : wait_time*(1.f - s_wait_enemy_rank_factor*object().rank_cover());
	if ((m_state != eStateDetour) && (Device.dwTimeGlobal < last_time_seen + iFloor(wait_time)))
		return;

	if (waits) {
		object().best_cover_invalidate	();
		return;
	}

	// he goes round the enemy, or nobody comes and it is time to go and look for him
	m_storage->set_property				(eWorldPropertyLookedOut,		true);
	m_storage->set_property				(eWorldPropertyPositionHolded,	true);
	m_storage->set_property				(eWorldPropertyInCover,			false);
}

// the last inches to the place of the pose, in every frame. He slides farther only if there is no way for his feet
void CStalkerCombatActionSmartCover::settle			() const
{
	if ((m_state != eStateEnter) || !m_loophole.m_description)
		return;

	Fvector								position = object().Position();
	Fvector								step = Fvector().sub(m_loophole.entry_position(),position);
	float const							distance = step.magnitude();
	bool const							late = Device.dwTimeGlobal > m_state_start_time + s_walk_time;
	if (fis_zero(distance) || ((distance > s_max_slide) && !late))
		return;

	step.mul							(_min((late ? s_enter_speed : s_slide_speed)*object().client_update_fdelta()/distance,1.f));
	// a body that has come to rest does not carry him
	object().character_physics_support()->movement()->EnableCharacter	();
	object().character_physics_support()->movement()->SetPosition	(position.add(step));
}

void CStalkerCombatActionSmartCover::enter			()
{
	Fvector const						place = m_loophole.entry_position();
	float const							distance = object().Position().distance_to(place);
	u32 const							vertex_id = ai().level_graph().vertex_id(place);
	bool const							walks =
		(distance > s_max_slide) && (Device.dwTimeGlobal <= m_state_start_time + s_walk_time) &&
		ai().level_graph().valid_vertex_id(vertex_id) && object().movement().restrictions().accessible(vertex_id);
	if (walks) {
		object().movement().set_level_dest_vertex	(vertex_id);
		object().movement().set_desired_position	(&place);
	}
	else
		object().movement().set_nearest_accessible_position	();
	object().movement().set_movement_type	(walks ? eMovementTypeWalk : eMovementTypeStand);

	MonsterSpace::SBoneRotation const	&body = object().movement().body_orientation();
	float								yaw, pitch;
	m_loophole.body_direction().getHP	(yaw,pitch);
	// he has come with his face to the wall, the body does not follow the head when the turn is small
	if (m_loophole.m_description->m_facing)
		object().sight().turning_in_place	(true);

	bool const							entered = (distance < .1f) && (angle_difference(body.current.yaw,-yaw) < PI_DIV_8/2.f);
	if (!entered && (Device.dwTimeGlobal <= m_state_start_time + s_enter_time))
		return;

	object().movement().set_nearest_accessible_position	();
	object().movement().set_movement_type	(eMovementTypeStand);
	set_state							(m_loophole.m_description->has_wall() ? eStateIdle : eStateLieDown);
}

void CStalkerCombatActionSmartCover::get_up			()
{
	if (m_state != eStateGetUp)
		set_state						(eStateGetUp);
}

// the animations of a step and of lying down walk on the spot, he goes out to fire and back himself
void CStalkerCombatActionSmartCover::move			(CBlend *blend)
{
	// a body that has come to rest does not carry him
	CPHMovementControl					&movement = *object().character_physics_support()->movement();
	Fvector								position = object().Position();
	if (movement.IsCharacterEnabled())
		movement.GetPosition			(position);

	// the body feels the floor itself
	bool const							goes_out = (m_state == eStateIdle2Fire) || (m_state == eStateFire);
	Fvector								place = goes_out ? m_loophole.fire_position() : m_loophole.m_position;
	if (m_state == eStateLieDown) {
		float const						time_part = blend && (blend->motionID == motion("in")) ? blend->timeCurrent/blend->timeTotal : 0.f;
		place.lerp						(m_loophole.entry_position(),m_loophole.m_position,m_loophole.m_description->way_part(*smart_cast<IKinematicsAnimated*>(object().Visual()),"in",time_part));
	}
	place.y								= position.y;

	float const							distance = position.distance_to(place);
	bool const							arrived = distance < s_step_precision;
	if (!arrived) {
		movement.EnableCharacter		();
		movement.SetPosition			(Fvector().lerp(position,place,_min(s_step_speed*object().client_update_fdelta()/distance,1.f)));
	}

	bool const							on_the_way = m_loophole.m_description->has_step() && ((m_state == eStateIdle2Fire) || (m_state == eStateFire2Idle));
	if (on_the_way && (arrived || (Device.dwTimeGlobal > m_state_start_time + s_step_time)))
		on_animation_end				();
}

void CStalkerCombatActionSmartCover::update_animation	(CBlend *blend)
{
	if (m_loophole.m_description->has_step() || !m_loophole.m_description->has_wall())
		move							(blend);

	// the callback of the end comes with a delay, the hand would stop before it lets the grenade go
	bool const							throws = (m_state == eStateThrowStart) || (m_state == eStateThrow);
	if (blend && throws && (blend->timeCurrent > blend->timeTotal - s_throw_mix_time)) {
		on_animation_end				();
		return;
	}

	if (!blend || (m_state != eStateReload) || (m_state_end_time <= m_state_start_time))
		return;

	// the weapon knows how long it is, a belt takes longer than a magazine : he does the same twice
	struct tune : public IterateBlendsCallback {
		MotionID						m_motion;
		float							m_speed;

		virtual void operator()			(CBlend &blend)
		{
			if (blend.motionID == m_motion)
				blend.speed				= m_speed;
		}
	}									tune;
	float const							time = float(m_state_end_time - m_state_start_time)/1000.f;
	tune.m_motion						= blend->motionID;
	tune.m_speed						= clampr(floorf(_max(time/blend->timeTotal,1.f) + .5f)*blend->timeTotal/time,s_reload_min_speed,s_reload_max_speed);
	smart_cast<IKinematicsAnimated*>(object().Visual())->LL_IterateBlends(tune);
}

bool CStalkerCombatActionSmartCover::can_throw_grenade	() const
{
	return								(m_loophole.m_description && motion("grenade_1") && smart_cast<const CWeapon*>(object().inventory().ActiveItem()));
}

// the one who lies needs his hands
bool CStalkerCombatActionSmartCover::can_give_sign	() const
{
	return								((m_state == eStateIdle) && m_loophole.m_description->has_wall());
}

Fvector CStalkerCombatActionSmartCover::throw_position	() const
{
	return								(m_loophole.throw_position());
}

bool CStalkerCombatActionSmartCover::destination	(Fvector &result) const
{
	static const float					same_place_distance = 2.5f;	// from the place of the pose to its cover

	if (m_storage->property(eWorldPropertyInCover) || !m_loophole.m_description)
		return							(false);

	const CCoverPoint					*cover = object().current_best_cover();
	if (cover && (cover->position().distance_to_sqr(m_loophole.m_position) > _sqr(same_place_distance))) {
		result							= cover->position();
		return							(true);
	}

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if ((m_state != eStateDetour) || !enemy)
		return							(false);

	const CCoverPoint					*point = object().find_detour_cover(object().memory().memory_position(enemy),object().agent_manager().plan().detour_direction(&object()));
	if (point)
		result							= point->position();
	return								(point != 0);
}

bool CStalkerCombatActionSmartCover::find_hurdle		(smart_cover::hurdle &result) const
{
	bool const							hidden = (m_state == eStateIdle) || (m_state == eStateReload) || (m_state == eStateDetour);
	return								(hidden && smart_cover::find_cover_hurdle(m_loophole,&object(),result));
}

void CStalkerCombatActionSmartCover::throw_grenade	()
{
	CGrenade							*grenade = smart_cast<CGrenade*>(object().inventory().ItemFromSlot(GRENADE_SLOT));
	if (!grenade || !grenade->ThrowFromSlot())
		return;

	object().on_throw_completed			();
	Msg									("PROBE_THROW %d throws a grenade from %s",object().ID(),m_loophole.m_description->motion_name("idle").c_str()); // PROBE
}

bool CStalkerCombatActionSmartCover::fires_blindly	() const
{
	return								((m_state >= eStateIdle2Blind) && (m_state <= eStateBlind2Idle));
}

// a burst towards the place where he knows the enemy to be, it does not let the enemy lean out either
bool CStalkerCombatActionSmartCover::can_fire_blindly	() const
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().best_weapon());
	if (!enemy || !enemy->human_being() || !weapon || object().sniper() || !motion("no_look_in"))
		return							(false);

	// only with an automatic weapon
	if ((weapon->ef_weapon_type() < 6) || (weapon->ef_weapon_type() > 8))
		return							(false);

	CMemoryInfo							mem_object = object().memory().memory(enemy);
	if (!mem_object.m_object || (Device.dwTimeGlobal > mem_object.m_level_time + s_blind_fire_known_time))
		return							(false);

	Fvector const						&position = mem_object.m_object_params.m_position;
	return								(!object().can_kill_member(position,s_blind_fire_friend_radius) && !object().can_kill_member_from(object().Position(),position) && m_loophole.can_fire_blindly(position,&object()));
}

bool CStalkerCombatActionSmartCover::try_to_fire_blindly	()
{
	if ((::Random.randF() <= s_blind_fire_rank_factor*object().rank_cover()) || !can_fire_blindly())
		return							(false);

	set_state							(eStateIdle2Blind);
	return								(true);
}

void CStalkerCombatActionSmartCover::setup_sight	()
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	bool const							looks = (m_state == eStateIdle2Look) || (m_state == eStateLookout) || (m_state == eStateIdle2Fire) || (m_state == eStateFire) || (m_state == eStateIdle2Blind) || (m_state == eStateBlind);
	if (!enemy || !looks) {
		object().sight().setup			(CSightAction(SightManager::eSightTypeDirection,m_loophole.body_direction(),true));
		return;
	}

	if (object().memory().visual().visible_now(enemy))
		object().sight().setup			(CSightAction(enemy,true,true));
	else
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,object().memory().memory(enemy).m_object_params.m_position,true));
}

// A pose is worth the trouble only if he remains in it for a while, and a motion that is cut off looks bad. Only the enemy at hand, a grenade or a bullet drives him out
bool CStalkerCombatActionSmartCover::stays			() const
{
	static u32 const					s_min_time = 4000;

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!m_loophole.m_description || !enemy || !enemy->human_being() || object().enemy_near() || object().grenade() || (object().memory().hit().last_hit_time() > start_level_time()))
		return							(false);

	bool const							rests = (m_state == eStateIdle) || (m_state == eStateFire) || (m_state == eStateLookout) || (m_state == eStateBlind) || (m_state == eStateReload) || (m_state == eStateDetour);
	return								(!rests || object().lies_in_wait() || (Device.dwTimeGlobal < start_level_time() + s_min_time));
}

bool CStalkerCombatActionSmartCover::looked_out		() const
{
	return								((m_state >= eStateIdle2Look) && (m_state <= eStateThrowEnd));
}

// what the others have to know when he stops firing : he reloads, or the enemy has hidden since he leaned out
void CStalkerCombatActionSmartCover::play_hide_sound	()
{
	CAgentMemberManager					&member = object().agent_manager().member();
	if (member.combat_members().size() <= 1)
		return;

	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().best_weapon());
	if (weapon && need_reload(*weapon)) {
		member.cry_info_phrase			(&object(),eStalkerSoundBackup);
		return;
	}

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	u32 const							last_time_seen = enemy ? object().memory().visual().visible_object_time_last_seen(enemy) : u32(-1);
	if ((last_time_seen == u32(-1)) || (last_time_seen < m_state_start_time) || (Device.dwTimeGlobal < last_time_seen + s_enemy_lost_time))
		return;

	member.cry_info_phrase				(&object(),eStalkerSoundEnemyLostWithAllies);
}

void CStalkerCombatActionSmartCover::set_state		(EState state)
{
	bool const							found = (m_state == eStateLook2Idle) && enemy_seen_lately(object(),s_enemy_found_time);
	bool const							ready = found || (m_state == eStateEnter) || (m_state == eStateLieDown) || (m_state == eStateReload);
	m_state								= state;
	m_state_start_time					= Device.dwTimeGlobal;
	m_state_end_time					= Device.dwTimeGlobal;

	if (state == eStateEnter) {
		unbind_global_selector			();
		return;
	}

	bind_global_selector				((state == eStateThrowStart) || (state == eStateThrow) || (state == eStateThrowEnd));
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionSmartCover::update_animation));

	if (state == eStateLieDown) {
		m_storage->set_property			(eWorldPropertyStartedToLieDown,true);
		// the way is taken out of the animation before it is played
		m_loophole.m_description->way_part	(*smart_cast<IKinematicsAnimated*>(object().Visual()),"in",0.f);
		Msg								("PROBE_LIE %d lies down at %.2f %.2f %.2f",object().ID(),VPUSH(m_loophole.m_position)); // PROBE
	}

	bool const							machine_gunner = object().machine_gunner();
	switch (state) {
		case eStateIdle : {
			// the enemy is still there
			float const					stance_factor = object().outmatched() ? 1.7f : (object().stance() == eStanceAttack ? .6f : 1.f);
			m_state_end_time			+= iFloor(object().rank_delay()*object().wound_delay()*stance_factor*(machine_gunner ? s_machine_gun_idle_factor : 1.f)*(ready ? ::Random.randF(300.f,900.f) : ::Random.randF(1500.f,4000.f)));
			m_blind_fire_time			= Device.dwTimeGlobal + ::Random.randI(500,1500);
			break;
		}
		case eStateReload : {
			m_state_end_time			+= smart_cast<const CWeapon*>(object().best_weapon())->MotionTimeLeft();
			break;
		}
		case eStateLookout : {
			m_state_end_time			+= ::Random.randI(1000,2500);
			break;
		}
		case eStateBlind : {
			m_state_end_time			+= iFloor(object().rank_delay()*::Random.randF(500.f,1200.f));
			Msg							("PROBE_BLIND %d rank %d fires blindly from %s, suppression %.2f",object().ID(),object().Rank(),m_loophole.m_description->motion_name("idle").c_str(),object().suppression()); // PROBE
			break;
		}
		case eStateThrow : {
			if (CGrenade *grenade = smart_cast<CGrenade*>(object().inventory().ItemFromSlot(GRENADE_SLOT)))
				grenade->PrepareThrow	();
			break;
		}
		case eStateFire : {
			m_state_end_time			+= iFloor((machine_gunner ? s_machine_gun_fire_factor : 1.f)*float(::Random.randI(2500,6000)));
			// a sniper waits for a good shot, he seldom makes another one before he hides
			if (object().sniper())
				m_state_end_time		+= s_sniper_wait_time;
			m_last_shot_count			= object().shot_count() + (::Random.randI(5) ? 1 : 2);
			break;
		}
	}

	assign_bone_callbacks				();
	setup_sight							();
}

// the spine and the shoulders turn the barrel to the enemy while the legs and the back stay at the wall
void CStalkerCombatActionSmartCover::assign_bone_callbacks	()
{
	CSightManager						&sight = object().sight();
	smart_cover::description const		&description = *m_loophole.m_description;
	object().animation().assign_bone_callbacks	();

	// the animations of a step have no aim at their ends, he walks with the barrel as it is when he fires;
	// without attack_in he just stands up, the bones turn to aim from the pose that he will have then
	bool const							step = description.has_step() && (m_state == eStateFire2Idle);
	if (step || ((m_state == eStateIdle2Fire) && (description.has_step() || !motion("attack_in")))) {
		sight.bone_aiming				(description.motion_name("attack_idle"),CSightManager::animation_frame_end,CSightManager::aiming_weapon);
		return;
	}

	switch (m_state) {
		case eStateIdle2Look :
		case eStateLookout :
		case eStateLook2Idle : {
			// the animations turn the head themselves
			sight.bone_aiming			("",CSightManager::animation_frame_none,CSightManager::aiming_eyes);
			break;
		}
		case eStateIdle2Fire : {
			sight.bone_aiming			(description.motion_name("attack_in"),CSightManager::animation_frame_end,CSightManager::aiming_weapon,true);
			break;
		}
		case eStateFire : {
			sight.bone_aiming			(description.motion_name("attack_idle"),CSightManager::animation_frame_start,CSightManager::aiming_weapon);
			break;
		}
		case eStateIdle2Blind : {
			sight.bone_aiming			(description.motion_name("no_look_in"),CSightManager::animation_frame_end,CSightManager::aiming_weapon,true);
			break;
		}
		case eStateBlind : {
			sight.bone_aiming			(description.motion_name("no_look_idle"),CSightManager::animation_frame_start,CSightManager::aiming_weapon);
			break;
		}
		case eStateFire2Idle :
		case eStateBlind2Idle : {
			// the aim goes away with the animation that hides him
			sight.bone_aiming			("",CSightManager::animation_frame_none,CSightManager::aiming_eyes,true);
			break;
		}
		default : {
			sight.bone_aiming			();
			// the head has been following the enemy, the bones must not turn after it
			object().movement().m_head.current	= object().movement().m_body.current;
		}
	}
}

MotionID CStalkerCombatActionSmartCover::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	update_state						();

	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().best_weapon());
	bool const							shoots = weapon && (weapon->GetState() == CWeapon::eFire);
	LPCSTR								action = "idle";
	switch (m_state) {
		case eStateLieDown		: action = "in";			break;
		case eStateGetUp		: action = "out";			break;
		case eStateReload		: action = "reload";			break;
		case eStateIdle2Look	: action = "look_in";		break;
		case eStateLookout		: action = motion("look_idle") ? "look_idle" : "look";	break;
		case eStateLook2Idle	: action = "look_out";		break;
		case eStateIdle2Fire	: action = "attack_in";		break;
		case eStateFire2Idle	: action = "attack_out";	break;
		case eStateFire			: action = shoots ? "attack_shoot" : "attack_idle";	break;
		case eStateIdle2Blind	: action = "no_look_in";	break;
		case eStateBlind		: action = shoots ? "no_look_shoot" : "no_look_idle";	break;
		case eStateBlind2Idle	: action = "no_look_out";	break;
		case eStateThrowStart	: action = "grenade_0";		break;
		case eStateThrow		: action = "grenade_1";		break;
		case eStateThrowEnd		: action = "grenade_2";		break;
	}

	MotionID const						result = motion(action);
	if (result)
		return							(result);

	// the pose has no animation for this transition, the next state is mixed in instead
	if ((m_state != eStateIdle2Fire) || (Device.dwTimeGlobal > m_state_start_time + s_stand_up_time))
		on_animation_end				();
	return								(motion((m_state == eStateIdle2Fire) || (m_state == eStateFire) ? "attack_idle" : "idle"));
}

MotionID CStalkerCombatActionSmartCover::motion		(LPCSTR action) const
{
	return								(m_loophole.m_description->motion(*smart_cast<IKinematicsAnimated*>(object().Visual()),action));
}

void CStalkerCombatActionSmartCover::on_animation_end	()
{
	switch (m_state) {
		case eStateGetUp		: m_storage->set_property(eWorldPropertyStartedToLieDown,false);	break;
		case eStateIdle2Look	: set_state(eStateLookout);	break;
		case eStateIdle2Fire	: set_state(eStateFire);	break;
		case eStateIdle2Blind	: set_state(eStateBlind);	break;
		case eStateThrowStart	: set_state(eStateThrow);	break;
		case eStateThrow		: throw_grenade(); set_state(eStateThrowEnd);	break;
		case eStateLook2Idle :
		case eStateFire2Idle :
		case eStateBlind2Idle :
		case eStateThrowEnd :
		case eStateLieDown		: set_state(eStateIdle);	break;
		case eStateLookout : {
			// it is repeated till he has looked enough, look is the whole way there and back
			if (!motion("look_idle"))
				set_state				(eStateIdle);
			break;
		}
	}
}

void CStalkerCombatActionSmartCover::update_state	()
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	CWeapon								*weapon = smart_cast<CWeapon*>(object().best_weapon());
	u32 const							last_hit_time = object().memory().hit().last_hit_time();
	bool const							time_is_out = Device.dwTimeGlobal > m_state_end_time;
	CAgentPlanManager const				&plan = object().agent_manager().plan();
	bool const							avenges = plan.avenges(&object(),enemy);
	bool const							frightened = object().frightened() || object().suppressed() || (last_hit_time > m_state_start_time) || (!avenges && (object().last_member_death_time() > m_state_start_time));

	if (m_state == eStateFire) {
		// the experienced stays leaned out as long as nobody knows where he is
		bool const						has_fired = object().experienced_sniper() ? object().should_change_place() : object().sniper() && (object().shot_count() >= m_last_shot_count);
		// a machine gunner lies in wait for him with the barrel on the wall
		bool const						waits = object().machine_gunner() && enemy_seen_lately(object(),s_enemy_forgotten_time);
		if (!enemy || (time_is_out && !waits) || frightened || has_fired || !weapon || !weapon->GetAmmoElapsed()) {
			play_hide_sound				();
			set_state					(eStateFire2Idle);
		}
		return;
	}

	// the one who has seen him hides and comes out with the barrel
	if (m_state == eStateLookout) {
		if (motion("look_idle") && (!enemy || time_is_out || frightened || object().memory().visual().visible_now(enemy)))
			set_state					(eStateLook2Idle);
		return;
	}

	if ((m_state == eStateIdle) || (m_state == eStateReload)) {
		bool const						reloads = weapon && (weapon->GetState() == CWeapon::eReload) && motion("reload");
		if (reloads != (m_state == eStateReload)) {
			set_state					(reloads ? eStateReload : eStateIdle);
			return;
		}
	}

	if (m_state == eStateBlind) {
		if (!enemy || time_is_out || !weapon || !weapon->GetAmmoElapsed() || object().can_kill_member() || (object().pick_distance() < s_blind_fire_min_distance))
			set_state					(eStateBlind2Idle);
		return;
	}

	if ((m_state != eStateIdle) || !enemy || object().lies_in_wait() || (plan.sign(&object()) != CAgentPlanManager::eSignNone))
		return;

	// while his partner loads his weapon he fires all that he has
	bool const							covers = plan.covers(&object()), need_covering_fire = covers || plan.need_covering_fire();
	if (!weapon || (weapon->GetState() == CWeapon::eReload) || (need_reload(*weapon) && (!covers || !weapon->GetAmmoElapsed())))
		return;

	if (object().springs_ambush()) {
		set_state						(eStateIdle2Fire);
		return;
	}

	if (object().frightened() || object().avoids_enemy())
		return;

	if (hides_after_hit(object()) || object().suppressed()) {
		if (Device.dwTimeGlobal < m_blind_fire_time)
			return;

		m_blind_fire_time				= Device.dwTimeGlobal + ::Random.randI(1500,3000);
		try_to_fire_blindly				();
		return;
	}

	// nobody hides for long while a comrade goes round the enemy, his partner needs him or has been killed
	if (!time_is_out && !need_covering_fire && !avenges)
		return;

	u32 const							last_member_death_time = object().last_member_death_time();
	if (!avenges && last_member_death_time && (Device.dwTimeGlobal < last_member_death_time + iFloor(object().rank_delay()*s_hide_after_member_death_time)))
		return;

	if ((plan.current_plan() != CAgentPlanManager::ePlanNone) && plan.can_detour(&object()) && object().ready_to_detour() && !object().memory().visual().visible_now(enemy)) {
		set_state						(eStateDetour);
		return;
	}

	// with a shotgun he does not lean out before an enemy who is far, he waits for the moment to come nearer
	EState const						look = motion("look_in") ? eStateIdle2Look : eStateLookout;
	if (object().comes_closer(object().memory().memory_position(enemy)))
		object().best_cover_can_try_advance	();
	if (object().too_far_to_kill_enemy(object().memory().memory_position(enemy)) && !need_covering_fire) {
		set_state						((motion("look_in") || motion("look")) && !enemy_seen_lately(object(),s_enemy_found_time) && (::Random.randF() < s_look_chance) ? look : eStateIdle);
		return;
	}

	// enough of them fire at this enemy, he waits for his turn or only puts the barrel out, but not a machine gunner
	if (!object().machine_gunner() && !covers && !avenges && !object().agent_manager().member().can_look_out(enemy)) {
		if (!try_to_fire_blindly())
			set_state					(eStateIdle);
		return;
	}

	bool const							can_look = (motion("look_in") || motion("look")) && !need_covering_fire;
	float const							look_chance = !enemy_seen_lately(object(),s_enemy_forgotten_time) ? s_look_for_lost_chance : (object().machine_gunner() ? 0.f : s_look_chance);
	set_state							(can_look && (::Random.randF() < look_chance) ? look : eStateIdle2Fire);
}
