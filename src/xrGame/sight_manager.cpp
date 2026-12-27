////////////////////////////////////////////////////////////////////////////
//	Module 		: sight_manager.cpp
//	Created 	: 27.12.2003
//  Modified 	: 27.12.2003
//	Author		: Dmitriy Iassenev
//	Description : Sight manager
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "sight_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "stalker_movement_manager.h"
#include "profiler.h"
#include "aimers_weapon.h"
#include "aimers_bone.h"
#include "stalker_animation_manager.h"
#include "weapon.h"
#include "memory_manager.h"
#include "memory_space.h"
#include "enemy_manager.h"

using MonsterSpace::SBoneRotation;

//												head  shoulder  spine
static Fvector const	s_danger_factors	= {  .0f,	.50f,	.50f  };
static Fvector const	s_free_factors		= { .25f,	.25f,	.50f  };
static float const		s_factor_lerp_speed	= 1.f;

static float const		s_min_aim_height	= .4f;		// of an enemy who lies, metres
static float const		s_max_aim_height	= 1.6f;		// of the head of the one who stands

//#define SIGHT_DEBUG

CSightManager::CSightManager		(CAI_Stalker *object) :
	inherited					(object),
	m_enabled					(true),
	m_transition				(1.f),
	m_by_animation				(false),
	m_turning_in_place			(false),
	m_aiming_type				(aiming_none)
{
}

void CSightManager::Load			(LPCSTR section)
{
}

void CSightManager::reinit			()
{
	inherited::reinit			();
	m_enabled					= true;
	m_turning_in_place			= false;
	m_transition				= 1.f;
	m_bone_speed.set			(0.f, 0.f, 0.f);
	m_body_speed.set			(0.f, 0.f);
	m_head_speed.set			(0.f, 0.f);
	m_last_head_target.set		(0.f, 0.f);
	m_aim_height				= s_max_aim_height;

	m_last_target.m_spine.m_rotation	= Fidentity;
	m_last_target.m_shoulder.m_rotation	= Fidentity;
	m_last_target.m_head.m_rotation		= Fidentity;

	m_current.m_spine.m_rotation	= Fidentity;
	m_current.m_shoulder.m_rotation	= Fidentity;
	m_current.m_head.m_rotation		= Fidentity;

	VERIFY							(_valid(s_free_factors));
	m_current.m_head.m_factor		= s_free_factors.x;
	m_current.m_shoulder.m_factor	= s_free_factors.y;
	m_current.m_spine.m_factor		= s_free_factors.z;
}

void CSightManager::reload			(LPCSTR section)
{
	m_max_left_angle			= deg2rad(READ_IF_EXISTS(pSettings,r_float,section,"max_left_torso_angle",90.f));
	m_max_right_angle			= deg2rad(READ_IF_EXISTS(pSettings,r_float,section,"max_right_torso_angle",60.f));
}

void CSightManager::vfValidateAngleDependency(float x1, float &x2, float x3)
{
	float const _x2				= angle_normalize_signed(x2 - x1);
	float const _x3				= angle_normalize_signed(x3 - x1);
	if (_x2*_x3 >= 0.f)
		return;
	
	if ( _abs(_x2) + _abs(_x3) <= PI )
		return;

	x2							= x3;
}

#ifdef DEBUG
BOOL g_ai_dbg_sight = 0;
#endif // #ifdef DEBUG

static float const		s_danger_turn_time	= .12f;		// seconds till the full speed of a turn, and as long he slows down
static float const		s_free_turn_time	= .2f;
static float const		s_walk_turn_time	= .06f;		// the body must not be late on a turn of the path
static float const		s_walk_turn_factor	= 1.25f;
static float const		s_transition_time	= .2f;		// of a change of the aiming
static float const		s_max_bone_speed	= PI_MUL_4;	// where nothing limits it but the eye of the one who looks
static float const		s_aim_softness		= .05f;		// of a turn to an enemy whom he sees, of a man of the middle rank
static float const		s_vague_softness	= .12f;		// he sees only a part of him, or knows where he was : this comes to him a few times a second
static float const		s_aim_tracking_speed	= 1.5f;	// radians a second
static float const		s_vague_tracking_speed	= .3f;
static float const		s_max_twist			= PI_DIV_2 + PI_DIV_8*.5f;	// of the upper body against the legs

// So far he turns in this frame : he speeds up and slows down evenly and stops where he has to. The speed is less than 0 while he still turns away
static float turn_step		( float const distance, float& speed, float max_speed, float const turn_time, float const softness, float const time_delta )
{
	float const acceleration	= max_speed/turn_time;
	float const change		= acceleration*time_delta;
	if (!fis_zero(softness))
		max_speed			= _min( max_speed, distance/softness );
	float const wished		= _min( max_speed, _sqrt( _sqr(.5f*change) + 2.f*acceleration*distance ) - .5f*change );
	speed					+= clampr( wished - speed, -change, change );

	float const step		= speed*time_delta;
	if (step < distance)
		return				step;

	speed					= distance/time_delta;
	return					distance;
}

static void turn			( float& current, float const target, float& speed, float const max_speed, float const turn_time, float const softness, float const time_delta )
{
	if (fis_zero(time_delta) || (max_speed < EPS_L))
		return;

	float const difference	= angle_normalize_signed(target - current);
	float const side		= difference < 0.f ? -1.f : 1.f;
	speed					*= side;
	current					= angle_normalize_signed( current + side*turn_step( _abs(difference), speed, max_speed, turn_time, softness, time_delta ) );
	speed					*= side;
}

static void slerp			( Fmatrix const& start, Fmatrix const& finish, float const part, Fmatrix& result )
{
	Fquaternion				left, right, rotation;
	left.set				( start );
	right.set				( finish );
	rotation.slerp			( left, right, part );
	result.rotation			( rotation );
}

// the target has moved by a little since the last frame, he keeps up with it
static void track			( float& current, float const target, float const last_target, float const max_shift )
{
	float const shift		= angle_normalize_signed(target - last_target);
	if (_abs(shift) <= max_shift)
		current				= angle_normalize_signed(current + shift);
}

static float angle_between	( Fmatrix const& first, Fmatrix const& second )
{
	Fquaternion				left, right;
	left.set				( first );
	right.set				( second );
	float const cos_half	= _abs( left.x*right.x + left.y*right.y + left.z*right.z + left.w*right.w );
	return					2.f*acosf( clampr( cos_half, 0.f, 1.f ) );
}

// the same for the bones
static void track			( Fmatrix& current, Fmatrix const& target, Fmatrix const& last_target, float const max_shift )
{
	if (angle_between(target, last_target) <= max_shift)
		current.mulA_43		( Fmatrix().mul_43( target, Fmatrix(last_target).invert() ) );
}

static void turn			( Fmatrix& current, Fmatrix const& target, float& speed, float const max_speed, float const turn_time, float const softness, float const time_delta )
{
	float const angle		= angle_between( current, target );
	if (angle < EPS_L) {
		current				= target;
		return;
	}

	float const step		= fis_zero(turn_time) ? max_speed*time_delta : turn_step( angle, speed, max_speed, turn_time, softness, time_delta );
	if (step >= angle)
		current				= target;
	else
		slerp				( current, target, step/angle, current );
}

void CSightManager::Exec_Look		(float time_delta)
{
	START_PROFILE("Sight Manager")
	
	SBoneRotation&		body = object().movement().m_body;
	SBoneRotation&		head = object().movement().m_head;

	// while the bones aim, the body stays as the pose has put it
	if (object().animation_movement_controlled() || (m_aiming_type != aiming_none))
		body.target		= body.current;

	// normalizing torso angles
	body.current.yaw	= angle_normalize_signed	(body.current.yaw);
	body.current.pitch	= angle_normalize_signed	(body.current.pitch);
	body.target.yaw		= angle_normalize_signed	(body.target.yaw);
	body.target.pitch	= angle_normalize_signed	(body.target.pitch);

	// normalizing head angles
	head.current.yaw	= angle_normalize_signed	(head.current.yaw);
	head.current.pitch	= angle_normalize_signed	(head.current.pitch);
	head.target.yaw		= angle_normalize_signed	(head.target.yaw);
	head.target.pitch	= angle_normalize_signed	(head.target.pitch);

	float				body_speed = body.speed;
	if (current_action().change_body_speed())
		body_speed		= current_action().body_speed();

	float				head_speed = head.speed;
	if (current_action().change_head_speed())
		head_speed		= current_action().head_speed();

#ifdef SIGHT_DEBUG
	if ( object().cName() == "level_prefix_stalker" ) {
		Msg				("[%6d][%s] BEFORE BODY [%f] -> [%f]",Device.dwTimeGlobal, object().cName().c_str(), object().movement().m_body.current.yaw,object().movement().m_body.target.yaw);
		Msg				("[%6d][%s] BEFORE HEAD [%f] -> [%f]",Device.dwTimeGlobal, object().cName().c_str(), object().movement().m_head.current.yaw,object().movement().m_head.target.yaw);
	}
#endif // #ifdef SIGHT_DEBUG

	vfValidateAngleDependency		(body.current.yaw,body.target.yaw,head.current.yaw);

	// a novice turns slower, but the legs do not wait for anybody
	bool const walks				= !fis_zero(object().movement().speed());
	bool const free					= object().movement().mental_state() == eMentalStateFree;
	float const rank_factor			= 1.f + .5f*(1.f - object().rank_delay());
	float const turn_time			= free ? s_free_turn_time : s_danger_turn_time;
	float const body_turn_time		= walks ? s_walk_turn_time : turn_time;
	head_speed						*= rank_factor;
	body_speed						*= walks ? s_walk_turn_factor : rank_factor;

	float const softness			= turn_softness();
	float const max_shift			= tracking_speed()*time_delta;

	turn							(body.current.yaw, body.target.yaw, m_body_speed.x, body_speed, body_turn_time, 0.f, time_delta);
	turn							(body.current.pitch, body.target.pitch, m_body_speed.y, body_speed, body_turn_time, 0.f, time_delta);
	track							(head.current.yaw, head.target.yaw, m_last_head_target.x, max_shift);
	track							(head.current.pitch, head.target.pitch, m_last_head_target.y, max_shift);
	turn							(head.current.yaw, head.target.yaw, m_head_speed.x, head_speed, turn_time, softness, time_delta);
	turn							(head.current.pitch, head.target.pitch, m_head_speed.y, head_speed, turn_time, softness, time_delta);
	m_last_head_target.set			(head.target.yaw, head.target.pitch);

	CEntityAlive const* const enemy	= smart_cast<CEntityAlive const*>(current_action().object_to_look());
	if (enemy && enemy->g_Alive())
		m_aim_height				= clampr(object_position().y - enemy->Position().y, s_min_aim_height, s_max_aim_height);

#ifdef SIGHT_DEBUG
	// normalizing torso angles
	body.current.yaw	= angle_normalize_signed	(body.current.yaw);
	body.current.pitch	= angle_normalize_signed	(body.current.pitch);

	// normalizing head angles
	head.current.yaw	= angle_normalize_signed	(head.current.yaw);
	head.current.pitch	= angle_normalize_signed	(head.current.pitch);

	if ( object().cName() == "level_prefix_stalker" ) {
		Msg				("[%6d][%s] AFTER  BODY [%f] -> [%f]",			Device.dwTimeGlobal, object().cName().c_str(),object().movement().m_body.current.yaw,object().movement().m_body.target.yaw);
		Msg				("[%6d][%s] AFTER  HEAD [%f][%f] -> [%f][%f]",	Device.dwTimeGlobal, object().cName().c_str(), object().movement().m_head.current.yaw,object().movement().m_head.current.pitch,object().movement().m_head.target.yaw,object().movement().m_head.target.pitch);
	}
#endif // #ifdef SIGHT_DEBUG

	compute_aiming					(time_delta, head_speed);
	if (enabled())
		current_action().on_frame	();

	if (object().animation_movement_controlled())
		return;

	Fmatrix&			m = m_object->XFORM();
	float				h = -body.current.yaw;
	float				_sh = _sin(h), _ch = _cos(h);
	m.i.set				( _ch,	0.f,	_sh); m._14_	= 0.f;
	m.j.set				( 0.f,	1.f,	0.f); m._24_	= 0.f;
	m.k.set				(-_sh,	0.f,	_ch); m._34_	= 0.f;

	STOP_PROFILE
}

void CSightManager::setup			(const CSightAction &sight_action)
{
	if (m_actions.size() > 1)
		clear			();

	CSightAction		action = sight_action;
	aim_over_ground		(action);
	if (!m_actions.empty() && (*(*m_actions.begin()).second == action))
		return;

	clear				();
	add_action			(0,xr_new<CSightControlAction>(1.f,u32(-1),action));
}

// The memory keeps the place of the feet of an enemy, and he aimed there as soon as the enemy was out of sight :
// the weapon nodded every time when that one looked out and hid again. And who is behind a wall is not looked for through it
void CSightManager::aim_over_ground	(CSightAction &sight_action) const
{
	CEntityAlive const* const	enemy = object().memory().enemy().selected();
	if (!enemy || (sight_action.sight_type() != SightManager::eSightTypePosition))
		return;

	MemorySpace::CMemoryInfo const	mem_object = object().memory().memory(enemy);
	Fvector						position = sight_action.vector3d();
	if (!mem_object.m_object || !position.similar(mem_object.m_object_params.m_position,.1f))
		return;

	position					= object().expected_place(mem_object);
	position.y					+= m_aim_height;
	sight_action.set_vector3d	(position);
}

float CSightManager::tracking_speed	() const
{
	switch (current_action().sight_type()) {
		case SightManager::eSightTypeObject :		return	(s_aim_tracking_speed);
		case SightManager::eSightTypeFireObject :	return	(current_action().state_fire_object() ? s_vague_tracking_speed : s_aim_tracking_speed);
		default :									return	(0.f);
	}
}

float CSightManager::turn_softness	() const
{
	switch (current_action().sight_type()) {
		case SightManager::eSightTypeObject :		return	(object().rank_delay()*s_aim_softness);
		case SightManager::eSightTypeFireObject :	return	(object().rank_delay()*(current_action().state_fire_object() ? s_vague_softness : s_aim_softness));
		case SightManager::eSightTypePosition :		return	(object().rank_delay()*s_vague_softness);
		default :									return	(0.f);
	}
}

float CSightManager::aiming_error	() const
{
	if (m_aiming_type == aiming_weapon)
		return			(angle_between(m_current.m_spine.m_rotation,m_target.m_spine.m_rotation) + angle_between(m_current.m_shoulder.m_rotation,m_target.m_shoulder.m_rotation));

	SBoneRotation const	&head = object().movement().m_head;
	return				(_max(angle_difference(head.current.yaw,head.target.yaw),angle_difference(head.current.pitch,head.target.pitch)));
}

void CSightManager::update			()
{
	START_PROFILE("Sight Manager")

	if (!enabled())
		return;

	if (!fis_zero(object().movement().speed())) {
		m_turning_in_place	= false;
		inherited::update	();
		return;
	}

	if (!m_turning_in_place) {
		if (angle_difference(object().movement().m_body.current.yaw,object().movement().m_head.current.yaw) > (left_angle(-object().movement().m_head.current.yaw,-object().movement().m_body.current.yaw) ? m_max_left_angle : m_max_right_angle)) {
			m_turning_in_place	= true;
//			Msg				("%6d started turning in place",Device.dwTimeGlobal);
			object().movement().m_body.target.yaw	= object().movement().m_head.current.yaw;
		}
		else
			object().movement().m_body.target.yaw	= object().movement().m_body.current.yaw;

		inherited::update	();
		return;
	}

	if (angle_difference(object().movement().m_body.current.yaw,object().movement().m_head.target.yaw) > EPS_L) {
//		object().movement().m_body.target.yaw	= object().movement().m_head.current.yaw;
		object().movement().m_body.target.yaw	= object().movement().m_head.target.yaw;
	}
	else {
		m_turning_in_place	= false;
//		Msg					("%6d stopped turning in place",Device.dwTimeGlobal);
		object().movement().m_body.target.yaw	= object().movement().m_body.current.yaw;
	}

	inherited::update		();

	STOP_PROFILE
}

void CSightManager::remove_links					(CObject *object)
{
	setup_actions::iterator	I = actions().begin();
	setup_actions::iterator	E = actions().end();
	for ( ; I != E; ++I)
		(*I).second->remove_links	(object);
}

Fvector CSightManager::object_position				() const
{
	CGameObject const*	object = &current_action().object();
	Fvector				look_pos;
	object->Center		(look_pos);

	const CEntityAlive	*entity_alive = smart_cast<const CEntityAlive*>(object);
	if (!entity_alive || entity_alive->g_Alive()) {
		look_pos.x		= object->Position().x;
		look_pos.z		= object->Position().z;
	}

	Fvector				my_position = m_object->eye_matrix.c;
	Fvector				target = look_pos;
	if (!aim_target(my_position, target, object))
		target			= look_pos;

	return				(target);
}

//#include "actor.h"
//CActor*			Actor()	;

Fvector	CSightManager::aiming_position				() const
{
	Fvector						result;


#ifdef DEBUG
	result.set					(flt_max, flt_max, flt_max);
#endif // #ifdef DEBUG

	float const fake_distance	= 10000.f;

	using namespace SightManager;

	switch (current_action().sight_type()) {
		case eSightTypeCurrentDirection : {
			VERIFY2			( _valid(object().Position()), make_string("[%f][%f][%f]", VPUSH(object().Position())) );
			VERIFY2			( _valid(-object().movement().m_head.current.yaw), make_string("%f", -object().movement().m_head.current.yaw) );
			VERIFY2			( _valid(-object().movement().m_head.current.yaw), make_string("%f", -object().movement().m_head.current.pitch) );
			VERIFY			(
				_valid(
					Fvector().setHP(
						-object().movement().m_head.current.yaw,
						-object().movement().m_head.current.pitch
					)
				)
			);
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch
				),
				fake_distance
			);

			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypePathDirection : {
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_head.target.yaw,
					-object().movement().m_head.target.pitch
				),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.target.yaw,
					-object().movement().m_head.target.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypeDirection : {
			VERIFY			( _valid(current_action().vector3d()) );
			result.mad			(
				object().Position(),
				current_action().vector3d(),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f][%f] [%f]",
					VPUSH(object().Position()),
					VPUSH(current_action().vector3d()),
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypePosition :
		case eSightTypeFirePosition : {
			result				= current_action().vector3d();
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f]",
					VPUSH(current_action().vector3d())
				)
			);
			VERIFY			( _valid(current_action().vector3d()) );
			break;
		}
		case eSightTypeObject : {
			result				= object_position();
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f]",
					VPUSH(result)
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypeFireObject : {
			switch (current_action().state_fire_object()) {
				case 0 : {
					result		= current_action().vector3d();//object_position();
					VERIFY2	(
						result.magnitude() < 100000.f,
						make_string(
							"[%f][%f][%f]",
							VPUSH(result)
						)
					);
					VERIFY	( _valid(result) );
					break;
				}
				case 1 : {
					result		= current_action().vector3d();
					VERIFY2			(
						result.magnitude() < 100000.f,
						make_string(
							"[%f][%f][%f]",
							VPUSH(result)
						)
					);
					VERIFY	( _valid(result) );
					break;
				}
				default : NODEFAULT;
			}
			break;
		}
		case eSightTypeCover : {
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch
				),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypeSearch : {
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch
				),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypeLookOver : {
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch
				),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypeCoverLookOver :
		default : {
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch
				),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
		case eSightTypeAnimationDirection : {
			result.mad			(
				object().Position(),
				Fvector().setHP(
					-object().movement().m_body.current.yaw,
					-object().movement().m_body.current.pitch
				),
				fake_distance
			);
			VERIFY2			(
				result.magnitude() < 100000.f,
				make_string(
					"[%f][%f][%f] [%f][%f] [%f]",
					VPUSH(object().Position()),
					-object().movement().m_head.current.yaw,
					-object().movement().m_head.current.pitch,
					fake_distance
				)
			);
			VERIFY			( _valid(result) );
			break;
		}
	}

	VERIFY2					(
		result.magnitude() < 100000.f,
		make_string(
			"[%f][%f][%f] [%f][%f] [%f]",
			VPUSH(result)
		)
	);
	VERIFY					( _valid(result) );
	return						(result);
}

static inline float lerp							( float low, float high, float value )
{
	float				result;
	if (low > high) {
		result			= low - value;
		std::swap		(low, high);
	}
	else
		result			= low + value;;

	if (result >= high)
		return			(high);

	if (result <= low)
		return			(low);

	return				(result);
}

void CSightManager::process_action					( float const time_delta )
{
	VERIFY							(_valid(time_delta));
	VERIFY							(_valid(s_factor_lerp_speed));

//	if ( current_action().sight_type() == SightManager::eSightTypeAnimationDirection ) {
//		m_current.m_spine.m_rotation			= Fidentity;
//		m_current.m_shoulder.m_rotation			= Fidentity;
//		m_current.m_head.m_rotation				= Fidentity;
//		return;
//	}

	SBoneRotation const& head		= object().movement().m_head;
	SBoneRotation const& body		= object().movement().m_body;

	Fvector const&					factors = current_action().use_torso_look() ? s_danger_factors : s_free_factors;
	VERIFY							(_valid(factors));
//	if ( object().cName() == "level_prefix_stalker" ) {
//		Msg							("[%6d][%6d] [%f] + [%f] = [%f] ([%f])",  Device.dwFrame, Device.dwTimeGlobal, m_current.m_head.m_factor,		s_factor_lerp_speed*time_delta,		lerp ( m_current.m_head.m_factor,		factors.x, s_factor_lerp_speed*time_delta ), factors.x );
//		Msg							("[%6d][%6d] [%f] + [%f] = [%f] ([%f])",  Device.dwFrame, Device.dwTimeGlobal, m_current.m_shoulder.m_factor,	s_factor_lerp_speed*time_delta,		lerp ( m_current.m_shoulder.m_factor,	factors.y, s_factor_lerp_speed*time_delta ), factors.y );
//		Msg							("[%6d][%6d] [%f] + [%f] = [%f] ([%f])",  Device.dwFrame, Device.dwTimeGlobal, m_current.m_spine.m_factor,	s_factor_lerp_speed*time_delta,		lerp ( m_current.m_spine.m_factor,		factors.z, s_factor_lerp_speed*time_delta ), factors.z );
//	}

	VERIFY							(_valid(m_current.m_head.m_factor));
	m_current.m_head.m_factor		= lerp ( m_current.m_head.m_factor,		factors.x, s_factor_lerp_speed*time_delta );
	VERIFY							(_valid(m_current.m_head.m_factor));

	VERIFY							(_valid(m_current.m_shoulder.m_factor));
	m_current.m_shoulder.m_factor	= lerp ( m_current.m_shoulder.m_factor, factors.y, s_factor_lerp_speed*time_delta );
	VERIFY							(_valid(m_current.m_shoulder.m_factor));

	VERIFY							(_valid(m_current.m_spine.m_factor));
	m_current.m_spine.m_factor		= lerp ( m_current.m_spine.m_factor,	factors.z, s_factor_lerp_speed*time_delta );
	VERIFY							(_valid(m_current.m_spine.m_factor));

	// nobody turns his head back over his spine
	Fvector const angles			= 
		Fvector().set(
			angle_normalize_signed	( -( head.current.pitch - body.current.pitch ) ),
			clampr					( angle_normalize_signed( -( head.current.yaw - body.current.yaw ) ), -s_max_twist, s_max_twist ),
			angle_normalize_signed	(    head.current.roll  - body.current.roll	 )
		);

	m_target.m_head.m_rotation.setXYZ		( Fvector(angles).mul( m_current.m_head.m_factor ) );
	m_target.m_shoulder.m_rotation.setXYZ	( Fvector(angles).mul( m_current.m_shoulder.m_factor ) );
	m_target.m_spine.m_rotation.setXYZ		( Fvector(angles).mul( m_current.m_spine.m_factor ) );
}

void CSightManager::compute_aiming					(float const time_delta, float const angular_speed)
{
	bool const animation_direction	= current_action().sight_type() == SightManager::eSightTypeAnimationDirection;
	aiming_type const type			=
		(((m_aiming_type == aiming_weapon) || (m_aiming_type == aiming_head)) && animation_direction) || ((m_aiming_type == aiming_weapon) && !object().best_weapon()) ?
		aiming_eyes : m_aiming_type;

	switch (type) {
		case aiming_none : {
			process_action			(time_delta);
			break;
		}
		case aiming_weapon : {
			VERIFY				(m_animation_id.size());
			VERIFY				(m_animation_frame != animation_frame_none);

			object().animation().remove_bone_callbacks();
			VERIFY				(smart_cast<CWeapon const*>(object().best_weapon()));
			VERIFY			( _valid(aiming_position()) );
			aimers::weapon		aimer(
				&object(),
				m_animation_id.c_str(),
				m_animation_frame == animation_frame_start,
				aiming_position(),
				pSettings->r_string(object().cNameSect().c_str(),"bone_spin"),
				pSettings->r_string(object().cNameSect().c_str(),"bone_shoulder"),
				pSettings->r_string(object().cNameSect().c_str(),"weapon_bone0"),
				pSettings->r_string(object().cNameSect().c_str(),"weapon_bone2"),
				*smart_cast<CWeapon const*>(object().best_weapon())
			);
			object().animation().assign_bone_callbacks();

			m_target.m_spine.m_rotation		= aimer.get_bone(0);
			m_target.m_shoulder.m_rotation	= aimer.get_bone(1);
			m_target.m_head.m_rotation		= Fidentity;
			break;
		}
		case aiming_head : {
			VERIFY				(m_animation_id.size());
			VERIFY				(m_animation_frame != animation_frame_none);
			LPCSTR	bones[]		=
			{
				pSettings->r_string(object().cNameSect().c_str(),"bone_spin"),
				pSettings->r_string(object().cNameSect().c_str(),"bone_shoulder"),
				pSettings->r_string(object().cNameSect().c_str(),"bone_head"),
			};

			object().animation().remove_bone_callbacks();
			VERIFY			( _valid(aiming_position()) );
			aimers::bone<3>		aimer(
				&object(),
				m_animation_id.c_str(),
				m_animation_frame == animation_frame_start,
				aiming_position(),
				bones
			);
			object().animation().assign_bone_callbacks();

			m_target.m_spine.m_rotation		= aimer.get_bone(0);
			m_target.m_shoulder.m_rotation	= aimer.get_bone(1);
			m_target.m_head.m_rotation		= aimer.get_bone(2);
			break;
		}
		case aiming_eyes : {
			m_target.m_spine.m_rotation		= Fidentity;
			m_target.m_shoulder.m_rotation	= Fidentity;
			m_target.m_head.m_rotation		= Fidentity;
			break;
		}
		default : NODEFAULT;
	}

	if (fis_zero(time_delta))
		return;

	if (m_transition < 1.f)
		update_transition			(time_delta);
	else
		update_rotations			(time_delta, angular_speed);

	m_last_target.m_spine.m_rotation	= m_target.m_spine.m_rotation;
	m_last_target.m_shoulder.m_rotation	= m_target.m_shoulder.m_rotation;
	m_last_target.m_head.m_rotation		= m_target.m_head.m_rotation;
}

void CSightManager::bone_aiming						()
{
	if (m_aiming_type == aiming_none)
		return;

	start_transition			(false);
	m_animation_id				= "";
	m_aiming_type				= aiming_none;
}

void CSightManager::bone_aiming						(
		shared_str const& animation_id,
		animation_frame_type const animation_frame,
		aiming_type const aiming_type,
		bool const by_animation
	)
{
	VERIFY						(aiming_none != aiming_type);

	start_transition			(by_animation);
	m_animation_id				= animation_id;
	m_animation_frame			= animation_frame;
	m_aiming_type				= aiming_type;
}

// the bones go to the new aim from where they are now, whatever it was
void CSightManager::start_transition				(bool const by_animation)
{
	m_start.m_spine.m_rotation		= m_current.m_spine.m_rotation;
	m_start.m_shoulder.m_rotation	= m_current.m_shoulder.m_rotation;
	m_start.m_head.m_rotation		= m_current.m_head.m_rotation;
	m_transition				= 0.f;
	m_by_animation				= by_animation;
	m_bone_speed.set			(0.f, 0.f, 0.f);

	CBlend const* const blend	= object().animation().global().blend();
	m_start_motion				= blend ? blend->motionID : MotionID();
}

void CSightManager::update_transition				(float const time_delta)
{
	if (!m_by_animation)
		m_transition			= _min( m_transition + time_delta/s_transition_time, 1.f );
	else {
		// the animation that it goes with may begin a frame later
		CBlend const* const blend	= object().animation().global().blend();
		if (blend && (blend->motionID != m_start_motion))
			m_transition		= _max( m_transition, blend->timeCurrent/blend->timeTotal );
	}

	float const part			= m_transition*m_transition*(3.f - 2.f*m_transition);
	slerp						( m_start.m_spine.m_rotation,		m_target.m_spine.m_rotation,	part, m_current.m_spine.m_rotation );
	slerp						( m_start.m_shoulder.m_rotation,	m_target.m_shoulder.m_rotation,	part, m_current.m_shoulder.m_rotation );
	slerp						( m_start.m_head.m_rotation,		m_target.m_head.m_rotation,		part, m_current.m_head.m_rotation );
}

void CSightManager::update_rotations				(float const time_delta, float const angular_speed)
{
	// the turn of the head has been made even already
	bool const aims				= (m_aiming_type == aiming_weapon) || (m_aiming_type == aiming_head);
	float const max_speed		= aims ? angular_speed : s_max_bone_speed;
	float const turn_time		= aims ? s_danger_turn_time : 0.f;
	float const softness		= aims ? turn_softness() : 0.f;
	if (aims) {
		float const max_shift	= tracking_speed()*time_delta;
		track					( m_current.m_spine.m_rotation,		m_target.m_spine.m_rotation,	m_last_target.m_spine.m_rotation,		max_shift );
		track					( m_current.m_shoulder.m_rotation,	m_target.m_shoulder.m_rotation,	m_last_target.m_shoulder.m_rotation,	max_shift );
		track					( m_current.m_head.m_rotation,		m_target.m_head.m_rotation,		m_last_target.m_head.m_rotation,		max_shift );
	}

	turn						( m_current.m_spine.m_rotation,		m_target.m_spine.m_rotation,	m_bone_speed.x, max_speed, turn_time, softness, time_delta );
	turn						( m_current.m_shoulder.m_rotation,	m_target.m_shoulder.m_rotation,	m_bone_speed.y, max_speed, turn_time, softness, time_delta );
	turn						( m_current.m_head.m_rotation,		m_target.m_head.m_rotation,		m_bone_speed.z, max_speed, turn_time, softness, time_delta );
}

void CSightManager::adjust_orientation				()
{
	m_current.m_spine.m_rotation	= Fidentity;
	m_current.m_shoulder.m_rotation	= Fidentity;
	m_current.m_head.m_rotation		= Fidentity;

	m_target.m_spine.m_rotation		= Fidentity;
	m_target.m_shoulder.m_rotation	= Fidentity;
	m_target.m_head.m_rotation		= Fidentity;
	m_transition					= 1.f;

	SBoneRotation& body			= object().movement().m_body;
	object().XFORM().getXYZ		(body.current.pitch, body.current.yaw, body.current.roll);
	body.current.pitch			*= -1.f;
	body.current.yaw			*= -1.f;
	body.current.roll			= 0.f;
	body.target					= body.current;

	SBoneRotation& head			= object().movement().m_head;
	head.current				= body.current;
	head.target					= head.current;
}

void CSightManager::enable							(bool const value)
{
	if (value == m_enabled)
		return;

	m_enabled			= value;
//	Msg					("[%d][%s] sight_enabled[%c]", Device.dwTimeGlobal, object().cName().c_str(), value ? '+' : '-');
	
	if (!m_enabled)
		return;

	if (!object().animation_movement())
		return;

	adjust_orientation	();
}