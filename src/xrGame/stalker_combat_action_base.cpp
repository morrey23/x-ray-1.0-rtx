////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_action_base.cpp
//	Created 	: 25.03.2004
//  Modified 	: 12.01.2007
//	Author		: Dmitriy Iassenev
//	Description : Stalker base combat action
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_combat_action_base.h"
#include "ai/stalker/ai_stalker.h"
#include "script_game_object.h"
#include "sound_player.h"
#include "ai/stalker/ai_stalker_space.h"
#include "memory_manager.h"
#include "enemy_manager.h"
#include "visual_memory_manager.h"
#include "stalker_movement_manager.h" 
#include "object_handler.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "agent_enemy_manager.h"
#include "agent_location_manager.h"
#include "agent_plan_manager.h"
#include "cover_point.h"
#include "inventory_item.h"
#include "inventory.h"
#include "weapon.h"
#include "ExplosiveItem.h"
#include "actor.h"
#include "ActorEffector.h"
#include "sight_manager.h"
#include "ai_object_location.h"
#include "ai_space.h"
#include "level_graph.h"

using namespace StalkerSpace;

const float start_fire_angle_difference	= PI_DIV_8;
const float hip_fire_angle_difference	= PI_DIV_4;		// from the hip he fires while he is still turning
const float max_aiming_error			= PI/60.f;		// the weapon must have come to where he aims before he begins, or so near to the enemy, metres
const float max_aiming_miss				= .5f;

extern Fvector get_velocity				(const CEntityAlive &entity);

CStalkerActionCombatBase::CStalkerActionCombatBase	(CAI_Stalker *object, LPCSTR action_name) :
	inherited	(object,action_name)
{
}

void CStalkerActionCombatBase::initialize			()
{
	inherited::initialize		();
	object().sound().remove_active_sounds	(u32(eStalkerSoundMaskNoHumming));

	m_start_position			= object().Position();
	m_turn_value				= ::Random.randF();
	m_enemy_moved_time			= 0;
	m_freeze_start_time			= 0;
	m_freeze_end_time			= 0;
	m_freeze_cover				= 0;
}

void CStalkerActionCombatBase::finalize				()
{
	inherited::finalize			();

	if (!object().g_Alive())
		return;

	object().sound().set_sound_mask	(0);
}

bool CStalkerActionCombatBase::fire_make_sense		() const
{
	return					(object().fire_make_sense());
}

bool CStalkerActionCombatBase::enemy_see_me			() const
{
	return					(object().sees_me(*object().memory().enemy().selected()));
}

bool CStalkerActionCombatBase::hears_monster		() const
{
	static const u32					known_time = 700;

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy || enemy->human_being() || object().memory().visual().visible_now(enemy))
		return							(false);

	CMemoryInfo							mem_object = object().memory().memory(enemy);
	return								(mem_object.m_object && (Device.dwTimeGlobal < mem_object.m_level_time + known_time));
}

void CStalkerActionCombatBase::fire					()
{
	// a launcher is no weapon for a duel, see CStalkerCombatActionLaunchGrenade. A strong enemy who has not noticed him may pass
	if (object().avoids_enemy() || (object().best_weapon() && (object().best_weapon()->object().ef_weapon_type() == 12))) {
		aim_ready						();
		return;
	}

	Fvector								enemy_position = object().memory().enemy().selected()->Position();
	Fvector								object_position = object().Position();
	Fvector								direction = Fvector().sub(enemy_position,object_position);
	float								yaw,pitch;
	direction.getHP						(yaw,pitch);
	const MonsterSpace::SBoneRotation	&current_angles = object().movement().head_orientation();
	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().inventory().ActiveItem());
	bool const							hip_fire = object().hip_fire_mode();
	bool const							fires = weapon && (weapon->GetState() == CWeapon::eFire);
	bool const							aimed = hip_fire || fires || (object().sight().aiming_error() < _max(max_aiming_error,atan2f(max_aiming_miss,direction.magnitude())));
	if (!aimed || (angle_difference(-yaw,current_angles.current.yaw) > (hip_fire ? hip_fire_angle_difference : start_fire_angle_difference))) {
		aim_ready						();
		return;
	}

	u32									min_queue_size, max_queue_size, min_queue_interval, max_queue_interval;
	float								distance = enemy_position.distance_to(object_position);
	// short bursts at one who has hidden, but a comrade who goes round needs all the fire
	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (!object().memory().visual().visible_now(object().memory().enemy().selected()) && !plan.need_covering_fire() && !plan.covers(&object()))
		distance						= flt_max;
	select_queue_params					(distance,min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
	object().CObjectHandler::set_goal	(eObjectActionFire1,object().best_weapon(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
}

bool CStalkerActionCombatBase::fire_at_thing		()
{
	static const float					max_angle = PI_DIV_8/4.f;
	static const u32					min_size = 3, max_size = 6, min_interval = 300, max_interval = 600;

	const CExplosiveItem				*thing = object().target_thing();
	if (!thing)
		return							(false);

	Fvector								center;
	thing->Center						(center);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,center,true));

	float								yaw,pitch;
	Fvector().sub						(center,object().Position()).getHP(yaw,pitch);
	if (angle_difference(-yaw,object().movement().head_orientation().current.yaw) > max_angle)
		aim_ready						();
	else
		object().CObjectHandler::set_goal	(eObjectActionFire1,object().best_weapon(),min_size,max_size,min_interval,max_interval);
	return								(true);
}

// a beast has other bones
void CStalkerActionCombatBase::hit					(const CEntityAlive &enemy, const Fvector &direction, float power, float impulse, LPCSTR bone_name)
{
	IKinematics							*kinematics = smart_cast<IKinematics*>(const_cast<CEntityAlive&>(enemy).Visual());
	u16 const							bone_id = enemy.human_being() ? kinematics->LL_BoneID(bone_name) : BI_NONE;

	NET_Packet							P;
	SHit								HS;
	HS.GenHeader						(GE_HIT,enemy.ID());
	HS.whoID							= object().ID();
	HS.weaponID							= object().ID();
	HS.dir								= direction;
	HS.power							= power;
	HS.boneID							= bone_id != BI_NONE ? bone_id : kinematics->LL_GetBoneRoot();
	HS.p_in_bone_space					= Fvector().set(0.f,0.f,0.f);
	HS.impulse							= impulse;
	HS.hit_type							= ALife::eHitTypeStrike;
	HS.Write_Packet						(P);
	object().u_EventSend				(P);
}

void CStalkerActionCombatBase::shake				(CEntityAlive &enemy, const Fvector &direction, float factor)
{
	if (CActor *actor = smart_cast<CActor*>(&enemy))
		AddHitEffector					(actor,effBigMonsterHit,READ_IF_EXISTS(pSettings,r_string,*object().cNameSect(),"actor_hit_effect",0),direction,factor);
}

// 0 if the last of them has just gone, a motion that is played to the end does not end with him
float CStalkerActionCombatBase::enemy_distance		() const
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	return								(enemy ? enemy->Position().distance_to(object().Position()) : 0.f);
}

void CStalkerActionCombatBase::aim_ready			()
{
	// a grenadier loads all that he can while nobody sees him
	if (object().best_weapon() && (object().best_weapon()->object().ef_weapon_type() == 12) && !object().enemies_see_me()) {
		aim_ready_force_full			();
		return;
	}

	u32									min_queue_size, max_queue_size, min_queue_interval, max_queue_interval;
	select_queue_params					(enemy_distance(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
	object().CObjectHandler::set_goal	(eObjectActionAimReady1,object().best_weapon(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
}

void CStalkerActionCombatBase::aim_ready_force_full	()
{
	u32									min_queue_size, max_queue_size, min_queue_interval, max_queue_interval;
	select_queue_params					(enemy_distance(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
	object().CObjectHandler::set_goal	(eObjectActionAimForceFull1,object().best_weapon(),min_queue_size, max_queue_size, min_queue_interval, max_queue_interval);
}

// one look after another to the sides where nothing is in the way, the experienced are quicker
void CStalkerActionCombatBase::look_around			(const Fvector &enemy_position)
{
	static const float					look_time = 1000.f;		// of a man of the middle rank
	static const float					angles[] = { 0.f, PI_DIV_2, -PI_DIV_2, PI - PI_DIV_4, PI_DIV_4 - PI };

	// each of a pair has a half of the circle, and they stand back to back
	CAgentPlanManager::ESector const	sector = object().agent_manager().plan().sector(&object());
	u32 const							angle_count = sector == CAgentPlanManager::eSectorAll ? sizeof(angles)/sizeof(angles[0]) : 3;

	float								yaw,pitch;
	Fvector().sub						(enemy_position,object().Position()).getHP(yaw,pitch);
	if (sector == CAgentPlanManager::eSectorBack)
		yaw								= angle_normalize(yaw + PI);
	// comrades do not look to the same side
	u32 const							look = object().ID() + (Device.dwTimeGlobal - start_level_time())/iFloor(object().rank_delay()*look_time);
	for (u32 i = 0; i < angle_count; ++i) {
		float const						angle = angle_normalize(yaw + angles[(look + i) % angle_count]);
		if (closed(angle))
			continue;
		yaw								= angle;
		break;
	}
	object().sight().setup				(CSightAction(SightManager::eSightTypeDirection,Fvector().setHP(yaw,0.f),true));
}

// a wall is so near that nobody comes from there
bool CStalkerActionCombatBase::closed				(float angle) const
{
	static const float					closed_value = .3f;

	return								(ai().level_graph().cover_in_direction(angle,object().ai_location().level_vertex_id()) <= closed_value);
}

// The one decision how to go to a place before the enemy : he keeps his face to him.
// Before a near one he steps back or aside and fires from the hip. Before one who is far but has a free line to him he runs back and,
// if nobody covers him, stops running from time to time for a short burst.
// The one who hurries runs, backwards and sideways too; a novice turns his back by mistake
CStalkerActionCombatBase::EWay CStalkerActionCombatBase::go_from_enemy	(const Fvector &destination)
{
	static const u32					run_time = 2500, burst_time = 1500;	// half a second of the latter he turns
	static const float					near_distance = 15.f;
	static const u32					known_time = 2000;			// so long ago he or a comrade has seen or heard the enemy
	static const float					corner_distance = 3.f;		// so near a corner is reached at once
	static const float					behind_cos = -.5f;
	static const float					max_side_cos = .7f;
	static const float					turn_factor = .5f;			// of those who do not think of covers at all

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy)
		return							(eWayFree);

	CMemoryInfo							mem_object = object().memory().memory(enemy);
	if (!mem_object.m_object)
		return							(eWayFree);

	// from the place where he began, or he would change his mind on the way
	Fvector const						&enemy_position = mem_object.m_object_params.m_position;
	Fvector const						way = Fvector().sub(destination,m_start_position);
	Fvector const						to_enemy = Fvector().sub(enemy_position,m_start_position);
	float const							length = way.magnitude();
	float const							distance = _min(to_enemy.magnitude(),enemy_position.distance_to(object().Position()));
	bool const							seen = enemy_see_me();
	bool const							known = seen || (Device.dwTimeGlobal < mem_object.m_level_time + known_time);
	bool const							near_enemy = (known && (distance < near_distance)) || (seen && (distance < length));
	float const							way_cos = way.dotproduct(to_enemy)/_max(length*to_enemy.magnitude(),EPS_L);
	bool const							human_being = enemy->human_being();
	bool const							arrived = object().Position().distance_to(destination) < 1.f;
	bool const							goes_back = human_being && !arrived && (way_cos < 0.f) && (length >= corner_distance);
	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (!near_enemy && !(goes_back && object().exposed())) {
		// something solid stands between them, now he may turn and run
		if (!goes_back || !plan.withdraws(&object()))
			return						(eWayFree);

		object().movement().set_body_state	(eBodyStateStand);
		object().movement().set_movement_type	(eMovementTypeRun);
		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection));
		return							(eWayGo);
	}

	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().best_weapon());
	bool const							empty = weapon && !weapon->GetAmmoElapsed();
	bool const							corner = (length < corner_distance) && !object().best_cover_exposed();
	bool const							covered = plan.covered(&object());
	bool const							hurry = empty || corner || covered || object().hit_lately() || object().suppressed();
	bool const							novice = m_turn_value < turn_factor*(1.f - object().rank_cover());
	bool const							burst =
		!near_enemy && !covered && !novice && object().ready_to_kill() &&
		((Device.dwTimeGlobal - start_level_time())%(run_time + burst_time) >= run_time);
	// from one cover to another past the enemy he runs sideways and fires from the hip
	bool const							dash = human_being && !arrived && !novice && !empty && !object().limps() && (length >= corner_distance) && (_abs(way_cos) < max_side_cos);
	// nobody turns his back to a beast. The one who limps cannot run, there is nothing to turn for
	bool const							run = !burst && !object().limps() && (hurry || dash || !near_enemy || !human_being);
	bool const							turn = human_being && !arrived && !burst && !dash && (novice || (run && (way_cos >= behind_cos)));

	object().movement().set_body_state	(eBodyStateStand);
	object().movement().set_movement_type	(run || turn ? eMovementTypeRun : eMovementTypeWalk);
	if (turn)
		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection));
	else if (object().memory().visual().visible_now(enemy))
		object().sight().setup			(CSightAction(enemy,true,true));
	else if (human_being || hears_monster())
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,enemy_position,true));
	else
		look_around						(enemy_position);
	return								(near_enemy || burst || dash ? eWayFire : eWayGo);
}

// he goes round the enemy from one hidden place to another, true when he is there and the squad attacks
bool CStalkerActionCombatBase::detour				(const Fvector &enemy_position)
{
	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (object().movement().path_completed() && !plan.in_place(&object())) {
		if (plan.waits_for_partner(&object())) {
			object().movement().set_body_state	(eBodyStateCrouch);
			return						(false);
		}

		const CCoverPoint				*point = object().find_detour_cover(enemy_position,plan.detour_direction(&object()));
		if (point) {
			object().agent_manager().location().make_suitable	(&object(),point);
			object().movement().set_level_dest_vertex	(point->level_vertex_id());
			object().movement().set_desired_position	(&point->position());
		}
		else {
			object().movement().set_nearest_accessible_position	();
			object().movement().set_body_state			(eBodyStateCrouch);
			object().movement().set_movement_type		(eMovementTypeStand);
		}
	}
	return								(plan.in_place(&object()) && plan.can_attack());
}

// The one whom he steals up to turns his face to him, or stops and listens : he crouches and stands still, or behind what is at arm's length, and for a while after the other has looked away.
// He does not wait for ever, and after it he chooses his way anew
bool CStalkerActionCombatBase::freeze				(const CEntityAlive &enemy)
{
	static const u32					listen_time = 500;		// after the last step of the enemy
	static const float					min_speed = .5f;
	static const float					max_step = 3.f;			// of the most experienced, to something that hides him
	static const float					arrived_distance = .5f;

	StalkerSpace::SStealthStyle const	style = object().stealth_style();
	if (!object().steals_up() || (style.m_freeze_time <= 0.f)) {
		m_freeze_start_time				= 0;
		return							(false);
	}

	// he has gone round and waits for the others, he stands still already
	if (!m_freeze_start_time && object().agent_manager().plan().in_place(&object()))
		return							(false);

	bool const							moves = object().memory().visual().visible_now(&enemy) && (get_velocity(enemy).magnitude() > min_speed);
	if (moves)
		m_enemy_moved_time				= Device.dwTimeGlobal;

	bool const							listens = !moves && m_enemy_moved_time && (Device.dwTimeGlobal < m_enemy_moved_time + listen_time);
	bool const							watched = object().watched_by(enemy);
	if (watched || listens) {
		if (!m_freeze_start_time) Msg("PROBE_STEAL %d rank %d stands still : %s, %.1f m off, for %.1f s",object().ID(),object().Rank(),watched ? "the enemy looks at him" : "the enemy has stopped",object().Position().distance_to(enemy.Position()),style.m_freeze_time/1000.f); // PROBE
		if (!m_freeze_start_time) {
			m_freeze_start_time			= Device.dwTimeGlobal;
			m_freeze_cover				= object().find_dark_cover(object().memory().memory_position(&enemy),0.f,object().rank_cover()*max_step);
		}
		m_freeze_end_time				= Device.dwTimeGlobal + iFloor(style.m_freeze_time);
	}

	if (!m_freeze_start_time)
		return							(false);

	bool const							waits = Device.dwTimeGlobal < m_freeze_end_time;
	if (waits && (Device.dwTimeGlobal < m_freeze_start_time + iFloor(style.m_patience))) {
		bool const						hides = m_freeze_cover && (object().Position().distance_to(m_freeze_cover->position()) > arrived_distance);
		if (hides) {
			object().movement().set_level_dest_vertex	(m_freeze_cover->level_vertex_id());
			object().movement().set_desired_position	(&m_freeze_cover->position());
		}
		else
			object().movement().set_nearest_accessible_position	();
		object().movement().set_body_state			(eBodyStateCrouch);
		object().movement().set_movement_type		(hides ? eMovementTypeWalk : eMovementTypeStand);
		return							(true);
	}

	object().movement().set_movement_type	(eMovementTypeWalk);
	if (!waits)
		m_freeze_start_time				= 0;
	return								(false);
}

void CStalkerActionCombatBase::select_queue_params	(const float &enemy_distance, u32 &min_queue_size, u32 &max_queue_size, u32 &min_queue_interval, u32 &max_queue_interval) const
{
	int									weapon_type = 6;
	if (object().best_weapon())
		weapon_type = object().best_weapon()->object().ef_weapon_type();

	// a vintorez may fire bursts, but not in his hands
	if (object().sniper() && (object().best_weapon() == object().inventory().ItemFromSlot(RIFLE_SLOT)))
		weapon_type = 11;

	// nobody aims on the run, the bursts are the same as at an enemy who is near, and for an experienced one with a pistol 30 metres are near
	static const float					quick_pistol_factor = .5f;
	bool const							quick_pistol = (weapon_type == 5) && (object().rank_delay() < 1.f);
	float const							distance = object().hip_fire_mode() ? 0.f : (quick_pistol ? quick_pistol_factor : 1.f)*enemy_distance;

	switch (weapon_type) {
		// pistols
	case 5: {
		if (distance > object().pstl_queue_fire_dist_far()) {
			min_queue_size = object().pstl_min_queue_size_far();
			max_queue_size = object().pstl_max_queue_size_far();
			min_queue_interval = object().pstl_min_queue_interval_far();
			max_queue_interval = object().pstl_max_queue_interval_far();
		}
		else
			if (distance > object().pstl_queue_fire_dist_med()) {
				min_queue_size = object().pstl_min_queue_size_medium();
				max_queue_size = object().pstl_max_queue_size_medium();
				min_queue_interval = object().pstl_min_queue_interval_medium();
				max_queue_interval = object().pstl_max_queue_interval_medium();
			}
			else {
				min_queue_size = object().pstl_min_queue_size_close();
				max_queue_size = object().pstl_max_queue_size_close();
				min_queue_interval = object().pstl_min_queue_interval_close();
				max_queue_interval = object().pstl_max_queue_interval_close();
			}

			break;
	}
			// shotguns
	case 9: {
		if (distance > object().shtg_queue_fire_dist_far()) {
			min_queue_size = object().shtg_min_queue_size_far();
			max_queue_size = object().shtg_max_queue_size_far();
			min_queue_interval = object().shtg_min_queue_interval_far();
			max_queue_interval = object().shtg_max_queue_interval_far();
		}
		else
			if (distance > object().shtg_queue_fire_dist_med()) {
				min_queue_size = object().shtg_min_queue_size_medium();
				max_queue_size = object().shtg_max_queue_size_medium();
				min_queue_interval = object().shtg_min_queue_interval_medium();
				max_queue_interval = object().shtg_max_queue_interval_medium();
			}
			else {
				min_queue_size = object().shtg_min_queue_size_close();
				max_queue_size = object().shtg_max_queue_size_close();
				min_queue_interval = object().shtg_min_queue_interval_close();
				max_queue_interval = object().shtg_max_queue_interval_close();
			}

			break;
	}
			// sniper rifles
	case 11:
	case 12: {
		if (distance > object().snp_queue_fire_dist_far()) {
			min_queue_size = object().snp_min_queue_size_far();
			max_queue_size = object().snp_max_queue_size_far();
			min_queue_interval = object().snp_min_queue_interval_far();
			max_queue_interval = object().snp_max_queue_interval_far();
		}
		else
			if (distance > object().snp_queue_fire_dist_med()) {
				min_queue_size = object().snp_min_queue_size_medium();
				max_queue_size = object().snp_max_queue_size_medium();
				min_queue_interval = object().snp_min_queue_interval_medium();
				max_queue_interval = object().snp_max_queue_interval_medium();
			}
			else {
				min_queue_size = object().snp_min_queue_size_close();
				max_queue_size = object().snp_max_queue_size_close();
				min_queue_interval = object().snp_min_queue_interval_close();
				max_queue_interval = object().snp_max_queue_interval_close();
			}

			break;
	}
			 // machine guns
	case 10: {
		if (distance > object().mchg_queue_fire_dist_far()) {
			min_queue_size = object().mchg_min_queue_size_far();
			max_queue_size = object().mchg_max_queue_size_far();
			min_queue_interval = object().mchg_min_queue_interval_far();
			max_queue_interval = object().mchg_max_queue_interval_far();
		}
		else
			if (distance > object().mchg_queue_fire_dist_med()) {
				min_queue_size = object().mchg_min_queue_size_medium();
				max_queue_size = object().mchg_max_queue_size_medium();
				min_queue_interval = object().mchg_min_queue_interval_medium();
				max_queue_interval = object().mchg_max_queue_interval_medium();
			}
			else {
				min_queue_size = object().mchg_min_queue_size_close();
				max_queue_size = object().mchg_max_queue_size_close();
				min_queue_interval = object().mchg_min_queue_interval_close();
				max_queue_interval = object().mchg_max_queue_interval_close();
			}

			break;
	}
			 // automatic rifles
	default: {
		if (distance > object().auto_queue_fire_dist_far()) {
			min_queue_size = object().auto_min_queue_size_far();
			max_queue_size = object().auto_max_queue_size_far();
			min_queue_interval = object().auto_min_queue_interval_far();
			max_queue_interval = object().auto_max_queue_interval_far();
		}
		else
			if (distance > object().auto_queue_fire_dist_med()) {
				min_queue_size = object().auto_min_queue_size_medium();
				max_queue_size = object().auto_max_queue_size_medium();
				min_queue_interval = object().auto_min_queue_interval_medium();
				max_queue_interval = object().auto_max_queue_interval_medium();
			}
			else {
				min_queue_size = object().auto_min_queue_size_close();
				max_queue_size = object().auto_max_queue_size_close();
				min_queue_interval = object().auto_min_queue_interval_close();
				max_queue_interval = object().auto_max_queue_interval_close();
			}
	}
	}

	const CAgentPlanManager				&plan = object().agent_manager().plan();
	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().best_weapon());
	if (quick_pistol)
		min_queue_size = max_queue_size	= 2;
	else if (weapon && (max_queue_size > 2)) {
		// near the enemy a burst has to put him down. At one who is far or has hidden a few rounds are enough to a master, the one who cannot
		// hold the weapon does not take the finger off the trigger. Fire that holds the enemy down is long in any case
		float const						far_factor = .6f*object().clumsiness(*weapon) - .2f;
		float const						factor = distance > object().auto_queue_fire_dist_far() ? _min(far_factor,object().rank_burst()) : object().rank_burst();
		float const						queue_factor = plan.suppresses(&object()) ? _max(factor,1.f) : factor;
		min_queue_size					= _max(iFloor(queue_factor*float(min_queue_size)),2);
		max_queue_size					= _max(iFloor(queue_factor*float(max_queue_size)),3);
	}

	// a machine gunner sees that the enemy is held down, the belt is not endless
	if (plan.suppresses(&object()) && plan.enemy_held_down()) {
		min_queue_size					= _max(min_queue_size/2,u32(1));
		max_queue_size					= _max(max_queue_size/2,u32(1));
	}

	min_queue_interval = iFloor(object().rank_delay()*float(min_queue_interval));
	max_queue_interval = iFloor(object().rank_delay()*float(max_queue_interval));
}

void CStalkerActionCombatBase::play_panic_sound		()
{
	object().agent_manager().member().cry_noninfo_phrase	(
		&object(),
		object().memory().enemy().selected()->human_being() ?
		eStalkerSoundPanicHuman :
		eStalkerSoundPanicMonster
	);
}

void CStalkerActionCombatBase::play_attack_sound	()
{
	if (!object().memory().enemy().selected()->human_being())
		return;

	u32						sound_type = eStalkerSoundAttackNoAllies;
#ifdef DEBUG
	if (object().agent_manager().member().combat_members().empty())
		Msg					(
			"! I am in combat, but there is no combat members at all (including me), npc[%s],team[%d],squad[%d],group[%d]",
			*object().cName(),
			object().g_Team(),
			object().g_Squad(),
			object().g_Group()
		);
#endif // DEBUG

	if (object().agent_manager().member().combat_members().size() > 1) {
		if (object().agent_manager().enemy().enemies().size() > 1)
			sound_type		= eStalkerSoundAttackAlliesSeveralEnemies;
		else
			sound_type		= eStalkerSoundAttackAlliesSingleEnemy;
	}
	else
		sound_type			= eStalkerSoundAttackNoAllies;

	object().agent_manager().member().cry_noninfo_phrase	(&object(),sound_type);
}

void CStalkerActionCombatBase::play_start_search_sound	()
{
#ifdef DEBUG
	if (object().agent_manager().member().combat_members().empty())
		Msg					("! I am in combat, but there is no combat members at all (including me), npc[%s],team[%d],squad[%d],group[%d]",
			*object().cName(),
			object().g_Team(),
			object().g_Squad(),
			object().g_Group()
		);
#endif // DEBUG

	bool					search_with_allies = object().agent_manager().member().combat_members().size() > 1;

	object().agent_manager().member().cry_noninfo_phrase	(
		&object(),
		search_with_allies ?
		eStalkerSoundSearch1WithAllies :
		eStalkerSoundSearch1NoAllies
	);
}
