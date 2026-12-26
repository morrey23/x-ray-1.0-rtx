////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_thing_actions.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stalker actions with the things of the level
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_thing_actions.h"
#include "script_game_object.h"
#include "stalker_decision_space.h"
#include "stalker_movement_manager.h"
#include "stalker_animation_manager.h"
#include "sight_manager.h"
#include "memory_manager.h"
#include "enemy_manager.h"
#include "visual_memory_manager.h"
#include "hit_memory_manager.h"
#include "PHMovementControl.h"
#include "CharacterPhysicsSupport.h"
#include "PhysicsShell.h"
#include "ExplosiveItem.h"
#include "PHWorld.h"
#include "level.h"
#include "../xrEngine/GameMtlLib.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"

using namespace StalkerSpace;
using namespace StalkerDecisionSpace;

typedef CStalkerPropertyEvaluator::_value_type _value_type;

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionKickThing
//////////////////////////////////////////////////////////////////////////

static const float	s_kick_hit_time				= .33f;		// of the motion, his leg is straight : the same as in kick.js
static const float	s_min_kick_speed			= .9f;		// of the motion, for a novice
static const float	s_max_kick_speed			= 1.4f;		// for the most experienced
static const float	s_kick_accrue				= 8.f;		// the swing is short
static const float	s_kick_max_turn				= PI_DIV_8;	// he turns the rest while he swings his leg
static const u32	s_kick_approach_time		= 1500;		// he gives it up if he has not come to it by then
static const u32	s_max_kick_time				= 3000;		// with the approach, if the end of the motion has been lost he does not stand so for ever
static const float	s_kick_min_lift				= .15f;		// of the speed, on the ground the friction would stop it at once
static const float	s_kick_max_lift				= .4f;
static const float	s_roll_max_lift				= .7f;		// of what goes off, it has to come far
static const float	s_thing_min_hit_speed		= 3.f;		// a thing that only rolls hurts nobody
static const float	s_thing_hit_energy			= 2000.f;	// that takes the whole health, a crate of ten kilograms has four hundred
static const float	s_thing_min_hit_power		= .1f;
static const float	s_thing_max_hit_power		= .4f;
static const float	s_thing_body_radius			= .4f;		// of the one whom it hits
static const float	s_thing_body_height			= 1.2f;		// between their centers at most
static const float	s_thing_shake				= .4f;		// of the camera

CStalkerCombatActionKickThing::CStalkerCombatActionKickThing	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_slot								(0),
	m_thing_kicked						(false),
	m_enemy_hit							(false),
	m_thing_speed						(0.f)
{
}

void CStalkerCombatActionKickThing::initialize		()
{
	inherited::initialize				();

	m_thing_kicked						= false;
	m_enemy_hit							= false;
	m_thing_speed						= 0.f;

	stop_fighting						();
	m_storage->set_property				(eWorldPropertyStartedToKickThing,true);
}

void CStalkerCombatActionKickThing::finalize		()
{
	inherited::finalize					();

	if (m_storage->property(eWorldPropertyStartedToKickThing))
		complete						();

	unbind_global_selector				();
	if (object().g_Alive())
		object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionKickThing::execute			()
{
	inherited::execute					();

	if (object().best_weapon())
		aim_ready						();
	object().sight().turning_in_place	(true);

	if (m_thing_kicked) { CPhysicsShellHolder *PROBE_thing = object().thing_to_kick(); static u32 PROBE_time = 0; if (PROBE_thing && (Device.dwTimeGlobal > PROBE_time + 60)) { PROBE_time = Device.dwTimeGlobal; Fvector v; PROBE_thing->PHGetLinearVell(v); const Fvector &p = PROBE_thing->Position(); Msg("PROBE_FLIGHT %d %d : %.2f %.2f %.2f, velocity %.2f %.2f %.2f, up %.2f, active %d, limits", Device.dwTimeGlobal, PROBE_thing->ID(), p.x, p.y, p.z, v.x, v.y, v.z, PROBE_thing->XFORM().j.y, PROBE_thing->PPhysicsShell()->isEnabled()); } } // PROBE
	if (m_thing_kicked && !object().animation().global_selector()) {
		watch							();
		return;
	}

	// it may break at the enemy, then he only ends the motion
	CPhysicsShellHolder					*thing = object().thing_to_kick();
	bool const							kicks = !!object().animation().global_selector();
	if ((!kicks && !thing) || (Device.dwTimeGlobal > start_level_time() + (kicks ? s_max_kick_time : s_kick_approach_time))) {
		complete						();
		return;
	}

	if (!thing)
		return;

	if (!kicks)
		approach						(*thing);
	else if (m_thing_kicked && !m_enemy_hit)
		update_hit						(*thing);
}

void CStalkerCombatActionKickThing::approach			(const CPhysicsShellHolder &thing)
{
	// the enemy has gone, or it has been moved
	if (!object().find_kick(thing,m_kick)) {
		complete						();
		return;
	}

	if (!m_kick.m_place.similar(object().Position())) {
		object().movement().set_nearest_accessible_position	(m_kick.m_place,m_kick.m_level_vertex_id);
		object().movement().set_movement_type		(eMovementTypeRun);
		object().sight().setup			(CSightAction(object().memory().enemy().selected(),true));
		return;
	}

	Fvector								direction = Fvector().sub(thing.Position(),object().Position());
	direction.y							= 0.f;
	direction.normalize_safe			();
	object().movement().set_nearest_accessible_position	();
	object().movement().set_movement_type			(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypeDirection,direction,true));

	float								yaw, pitch;
	direction.getHP						(yaw,pitch);
	if (angle_difference(object().movement().body_orientation().current.yaw,-yaw) <= s_kick_max_turn)
		start_animation					();
}

void CStalkerCombatActionKickThing::start_animation	()
{
	m_slot								= object().melee_slot();
	object().animation().remove_bone_callbacks	();
	bind_global_selector				();
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionKickThing::update_animation));
}

MotionID CStalkerCombatActionKickThing::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;
	return								(object().kick_animation(m_slot));
}

void CStalkerCombatActionKickThing::update_animation	(CBlend *blend)
{
	if (!blend)
		return;

	tune_blends							(*blend,0.f,blend->timeTotal,s_kick_accrue,clampr(1.f/object().rank_delay(),s_min_kick_speed,s_max_kick_speed));

	CPhysicsShellHolder					*thing = object().thing_to_kick();
	if (thing && !m_thing_kicked && (blend->timeCurrent >= s_kick_hit_time))
		kick							(*thing);
}

void CStalkerCombatActionKickThing::on_animation_end	()
{
	const CPhysicsShellHolder			*thing = object().thing_to_kick();
	if (m_thing_kicked && thing)
		object().watch_thing			(*thing);

	Msg									("PROBE_THING %d has kicked %d, thing %d, watches %d",object().ID(),m_thing_kicked,thing != 0,object().thing_to_watch() != 0); // PROBE
	if (object().thing_to_watch())
		unbind_global_selector			();
	else
		complete						();
}

void CStalkerCombatActionKickThing::watch			()
{
	CExplosiveItem						*thing = object().thing_to_watch();
	bool const							hit = object().memory().hit().last_hit_time() > start_level_time();
	if (!thing || hit || object().suppressed()) {
		CExplosiveItem *PROBE_thing = smart_cast<CExplosiveItem*>(object().thing_to_kick()); Msg("PROBE_THING %d stops watching : there %d, hit %d, suppressed %d, burns %d",object().ID(),thing != 0,hit,object().suppressed(),PROBE_thing && PROBE_thing->isActive()); // PROBE
		complete						();
		return;
	}

	if (!m_enemy_hit)
		update_hit						(*thing);

	bool const							fires = fire_at_thing();
	static u32 PROBE_time = 0; if (Device.dwTimeGlobal > PROBE_time + 250) { PROBE_time = Device.dwTimeGlobal; const CEntityAlive *PROBE_enemy = object().memory().enemy().selected(); Msg("PROBE_THING %d watches %d : %.1f m from him, %.1f m from the enemy, ready %d, can %d, fires at it %d", object().ID(), thing->ID(), thing->Position().distance_to(object().Position()), PROBE_enemy ? thing->Position().distance_to(PROBE_enemy->Position()) : -1.f, object().ready_to_kill(), object().can_fire_at_thing(*thing), fires); } // PROBE
	if (fires)
		return;

	Fvector								center;
	thing->Center						(center);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,center,true));
}

void CStalkerCombatActionKickThing::kick				(CPhysicsShellHolder &thing)
{
	// somebody has pushed it aside
	if (!object().reaches_thing(thing)) {
		complete						();
		return;
	}

	// to where the enemy is now, or to where he was
	CAI_Stalker::CKick					kick;
	if (object().find_kick(thing,kick))
		m_kick							= kick;

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	float const							speed = CAI_Stalker::kick_speed(thing);
	float const							time = (enemy ? thing.Position().distance_to_xz(enemy->Position()) : 0.f)/speed;
	float const							max_lift = smart_cast<const CExplosiveItem*>(&thing) ? s_roll_max_lift : s_kick_max_lift;
	float const							lift = clampr(ph_world->Gravity()*time/2.f,s_kick_min_lift*speed,max_lift*speed);

	CPhysicsShell						&shell = *thing.PPhysicsShell();
	shell.Enable						();
	shell.set_LinearVel					(Fvector().mul(m_kick.m_direction,speed).add(Fvector().set(0.f,lift,0.f)));
	play_kick_sound						(thing);

	m_thing_kicked						= true;
	m_thing_speed						= speed;
	Msg									("PROBE_THING %d kicks %s of %.0f kg with %.1f m/s, up %.1f, the enemy %d is %.1f m from it",object().ID(),*thing.cName(),shell.getMass(),speed,lift,enemy ? enemy->ID() : -1,speed*time); // PROBE
}

void CStalkerCombatActionKickThing::play_kick_sound	(const CPhysicsShellHolder &thing)
{
	IKinematics							*kinematics = smart_cast<IKinematics*>(thing.Visual());
	SGameMtlPair						*pair = GMLib.GetMaterialPair(kinematics->LL_GetData(kinematics->LL_GetBoneRoot()).game_mtl_idx,GMLib.GetMaterialIdx("creatures\\human"));
	if (!pair || pair->CollideSounds.empty())
		return;

	CLONE_MTL_SOUND						(m_kick_sound,pair,CollideSounds);
	m_kick_sound.play_at_pos			(&object(),thing.Position());
}

// the damage of the engine is only for heavy things, and it does not know who has sent it
void CStalkerCombatActionKickThing::update_hit		(CPhysicsShellHolder &thing)
{
	Fvector								velocity;
	thing.PHGetLinearVell				(velocity);
	float const							speed = _max(velocity.magnitude(),m_thing_speed);
	m_thing_speed						= velocity.magnitude();

	CEntityAlive						*enemy = const_cast<CEntityAlive*>(object().memory().enemy().selected());
	if (!enemy || !enemy->g_Alive() || (speed < s_thing_min_hit_speed))
		return;

	Fvector								center, enemy_center;
	thing.Center						(center);
	enemy->Center						(enemy_center);
	if ((_abs(center.y - enemy_center.y) > s_thing_body_height) || (center.distance_to_xz(enemy_center) > thing.Radius() + s_thing_body_radius))
		return;

	float const							mass = thing.PPhysicsShell()->getMass();
	float const							power = clampr(mass*_sqr(speed)/2.f/s_thing_hit_energy,s_thing_min_hit_power,s_thing_max_hit_power);
	m_enemy_hit							= true;
	hit									(*enemy,m_kick.m_direction,power,mass*speed,"bip01_spine1");
	shake								(*enemy,m_kick.m_direction,s_thing_shake);
	enemy->stun							(object().melee_stun_power(),object().Position());
	Msg									("PROBE_THING %d hits %d %s with %s, %.1f m/s, power %.2f",object().ID(),enemy->ID(),*enemy->cNameSect(),*thing.cName(),speed,power); // PROBE
}

void CStalkerCombatActionKickThing::complete			()
{
	m_storage->set_property				(eWorldPropertyStartedToKickThing,false);
	object().on_kick_completed			(m_thing_kicked);
}

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionClimb
//////////////////////////////////////////////////////////////////////////

static const float	s_min_climb_speed			= 1.f;		// of the motions, for a novice
static const float	s_max_climb_speed			= 1.4f;		// for the most experienced
static const float	s_climb_max_offset			= .15f;		// from the place that he climbs from, he has come to it then
static const float	s_climb_max_turn			= PI_DIV_8;
static const u32	s_climb_look_interval		= 200;
static const u32	s_max_climb_time			= 3000;		// longer than each of the motions, if the end has been lost he does not hang there for ever
static const float	s_gone_distance				= 30.f;		// so far the beasts have gone
static const u32	s_gone_time					= 15000;	// nor has he seen them for so long, they may only hide

CStalkerCombatActionClimb::CStalkerCombatActionClimb	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_state								(eStateRunUp),
	m_motion_start_time					(0),
	m_can_jump_down						(false)
{
}

void CStalkerCombatActionClimb::initialize		()
{
	CStalkerCombatActionGlobalAnimation::initialize	();

	m_state								= eStateRunUp;
	stop_fighting						();
}

void CStalkerCombatActionClimb::finalize		()
{
	CStalkerCombatActionGlobalAnimation::finalize	();

	bool const							was_up = up();
	m_storage->set_property				(eWorldPropertyStartedToClimb,false);
	if (!was_up || !object().g_Alive()) {
		unbind_global_selector			();
		return;
	}

	// Something has stopped him half way. From the top he goes down himself, his path begins on the floor
	Fvector const						position = object().Position();
	bool const							moves = (m_state == eStateClimb) || (m_state == eStateJumpDown);
	stop_motion							(!moves ? position : position.distance_to_sqr(m_hurdle.m_finish) < position.distance_to_sqr(m_hurdle.m_start) ? m_hurdle.m_finish : m_hurdle.m_start);
	set_destination						(object().ledge().m_start);
	object().on_climb_completed			();
}

// he is not on the floor now
bool CStalkerCombatActionClimb::up				() const
{
	return								((m_state == eStateClimb) || (m_state == eStateStay) || (m_state == eStateJumpDown));
}

void CStalkerCombatActionClimb::execute			()
{
	CStalkerCombatActionGlobalAnimation::execute	();
	object().sight().turning_in_place	(true);

	if ((m_state == eStateClimb) || (m_state == eStateJumpDown)) {
		if (Device.dwTimeGlobal <= m_motion_start_time + s_max_climb_time)
			return;

		complete						();
	}

	if (!!object().animation().global_selector()) {
		stop_motion						(m_hurdle.m_finish);
		if (m_state == eStateDown) {
			m_storage->set_property		(eWorldPropertyStartedToClimb,false);
			set_destination				(m_hurdle.m_finish);
			object().on_climb_completed	();
			return;
		}
	}

	if (m_state == eStateStay)
		stay							();
	else if (m_state == eStateRunUp)
		run_up							();
}

void CStalkerCombatActionClimb::run_up			()
{
	const smart_cover::hurdle			&ledge = object().ledge();
	Fvector								direction = Fvector().sub(ledge.m_finish,ledge.m_start);
	direction.y							= 0.f;
	direction.normalize_safe			();

	set_destination						(ledge.m_start);
	object().movement().set_body_state	(eBodyStateStand);
	if (object().best_weapon())
		aim_ready						();

	bool const							arrived = object().Position().distance_to_xz(ledge.m_start) <= s_climb_max_offset;
	object().movement().set_movement_type	(arrived ? eMovementTypeStand : eMovementTypeRun);
	if (!arrived) {
		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection,true,true));
		return;
	}

	object().sight().setup				(CSightAction(SightManager::eSightTypeDirection,direction,true));
	if (!turned(direction))
		return;

	// somebody may be there already
	m_hurdle							= ledge;
	m_hurdle.m_start					= object().Position();
	if (smart_cover::fits(m_hurdle,&object()))
		start_motion					(eStateClimb);
	else
		object().on_climb_completed		();
}

// they run round him, he fires at them
void CStalkerCombatActionClimb::stay			()
{
	object().movement().set_movement_type	(eMovementTypeStand);
	object().movement().set_body_state		(eBodyStateStand);

	// not on the back of a beast
	if (should_come_down() && can_jump_down()) {
		object().sight().setup			(CSightAction(SightManager::eSightTypeDirection,direction(),true));
		if (object().best_weapon())
			aim_ready					();
		if (turned(direction()))
			start_motion				(eStateJumpDown);
		return;
	}

	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy)
		return;

	if (object().memory().visual().visible_now(enemy))
		object().sight().setup			(CSightAction(enemy,true,true));
	else
		object().sight().setup			(CSightAction(SightManager::eSightTypePosition,object().memory().memory_position(enemy),true));

	if (!object().best_weapon())
		return;

	if (object().good_shot(start_level_time()))
		fire							();
	else
		aim_ready						();
}

bool CStalkerCombatActionClimb::should_come_down	() const
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (!enemy || !enemy->g_Alive() || object().grenade())
		return							(true);

	if (!object().safe_on_ledge())
		return							(true);

	return								(
		!object().memory().visual().visible_now(enemy) &&
		(
			(object().Position().distance_to_sqr(object().memory().memory_position(enemy)) > _sqr(s_gone_distance)) ||
			(Device.dwTimeGlobal > object().memory().visual().visible_object_time_last_seen(enemy) + s_gone_time)
		)
	);
}

bool CStalkerCombatActionClimb::can_jump_down	()
{
	if (Device.dwTimeGlobal < m_next_look_time)
		return							(m_can_jump_down);

	m_next_look_time					= Device.dwTimeGlobal + s_climb_look_interval;
	m_can_jump_down						= smart_cover::find_jump_down(object().Position(),object().ledge().m_start,&object(),m_hurdle) && smart_cover::fits(m_hurdle,&object());
	return								(m_can_jump_down);
}

bool CStalkerCombatActionClimb::turned			(const Fvector &direction) const
{
	float								yaw, pitch;
	direction.getHP						(yaw,pitch);
	return								(angle_difference(object().movement().body_orientation().current.yaw,-yaw) <= s_climb_max_turn);
}

void CStalkerCombatActionClimb::start_motion	(EState state)
{
	m_state								= state;
	m_motion_start_time					= Device.dwTimeGlobal;
	m_hurdle.m_animation_speed			= clampr(1.f/object().rank_delay(),s_min_climb_speed,s_max_climb_speed);
	m_storage->set_property				(eWorldPropertyStartedToClimb,true);
	jump								();
	Msg									("PROBE_THING %d %s, %.2f m",object().ID(),state == eStateClimb ? "climbs" : "jumps down",_abs(m_hurdle.m_finish.y - m_hurdle.m_start.y)); // PROBE
}

// he stands on his own feet again
void CStalkerCombatActionClimb::stop_motion		(const Fvector &position)
{
	unbind_global_selector				();
	object().Position()					= position;
	if (!object().wounded())
		object().character_physics_support()->CreateCharacterSafe	();
}

// the motion is over, he is still in it
void CStalkerCombatActionClimb::complete		()
{
	// before he has left the floor something may have stopped him
	if (m_state == eStateClimb)
		m_state							= m_hurdle.m_finish.similar(m_hurdle.m_start) ? eStateDown : eStateStay;
	else if (m_state == eStateJumpDown)
		m_state							= eStateDown;
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldKickThing
//////////////////////////////////////////////////////////////////////////

// every motion of the whole body is ended first
static bool is_busy						(CAI_Stalker &object, const CPropertyStorage &storage)
{
	return								(
		object.critically_wounded() ||
		!!object.animation().global_selector() ||
		storage.property(eWorldPropertyStartedToThrowGrenade) ||
		storage.property(eWorldPropertyStartedToLaunchGrenade) ||
		storage.property(eWorldPropertyStartedToJumpOver) ||
		storage.property(eWorldPropertyStartedToAttackMelee) ||
		storage.property(eWorldPropertyStartedToKneel) ||
		storage.property(eWorldPropertyStartedToCower) ||
		storage.property(eWorldPropertyStartedToHeal) ||
		storage.property(eWorldPropertyStartedToLieDown)
	);
}

CStalkerPropertyEvaluatorShouldKickThing::CStalkerPropertyEvaluatorShouldKickThing	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited							(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldKickThing::evaluate	()
{
	if (object().critically_wounded())
		return							(false);

	if (m_storage->property(eWorldPropertyStartedToKickThing))
		return							(true);

	return								(!is_busy(object(),*m_storage) && object().should_kick_thing());
}

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldClimb
//////////////////////////////////////////////////////////////////////////

CStalkerPropertyEvaluatorShouldClimb::CStalkerPropertyEvaluatorShouldClimb	(CAI_Stalker *object, LPCSTR evaluator_name) :
	inherited							(object ? object->lua_game_object() : 0,evaluator_name)
{
}

_value_type CStalkerPropertyEvaluatorShouldClimb::evaluate	()
{
	return								(!is_busy(object(),*m_storage) && object().find_ledge());
}
