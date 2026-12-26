#pragma once

#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../ai_object_location.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../PHMovementControl.h"
#include "../../../../xrCore/_vector3d_ext.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateMonsterAttackOnRunAbstract CStateMonsterAttackOnRun<_Object>

#define PASS_DISTANCE			3.f		// he runs so far past the enemy
#define PASS_TIME				1000
#define TOO_CLOSE_TIME			3000	// near him and has not bitten
#define ATTACK_ANGLE			PI_DIV_6
#define MAX_ENEMY_HEIGHT		1.2f

TEMPLATE_SPECIALIZATION
CStateMonsterAttackOnRunAbstract::CStateMonsterAttackOnRun(_Object *obj) : inherited(obj)
{
	m_time_attack_end			= 0;
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::initialize()
{
	inherited::initialize		();
	object->path().prepare_builder	();

	m_time_attack_end			= 0;
	m_enemy_on_right			= !!Random.randI(2);
	set_phase					(ePhaseClose);

	Msg("PROBE_BEAST %s goes round %s and bites on the run, %.1f m", *object->cName(), *object->EnemyMan.get_enemy()->cName(), object->EnemyMan.get_enemy()->Position().distance_to(object->Position())); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::finalize()
{
	inherited::finalize			();
	stop_attack					();
	object->path().extrapolate_path	(false);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::critical_finalize()
{
	inherited::critical_finalize();
	stop_attack					();
	object->path().extrapolate_path	(false);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::stop_attack()
{
	if (m_time_attack_end)		object->anim().clear_override_animation();
	m_time_attack_end			= 0;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackOnRunAbstract::is_enemy_on_ground()
{
	const CEntityAlive			*enemy = object->EnemyMan.get_enemy();
	const u32					vertex_id = enemy->ai_location().level_vertex_id();
	return						(ai().level_graph().valid_vertex_id(vertex_id) &&
		(enemy->Position().y - ai().level_graph().vertex_plane_y(vertex_id, enemy->Position().x, enemy->Position().z) < MAX_ENEMY_HEIGHT));
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackOnRunAbstract::check_start_conditions()
{
	return						(object->get_attack_on_move_params().enabled && is_enemy_on_ground() &&
		(object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) < 2.f*object->get_attack_on_move_params().far_radius));
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackOnRunAbstract::check_completion()
{
	return						(!is_enemy_on_ground() ||
		(object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) > 3.f*object->get_attack_on_move_params().far_radius));
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackOnRunAbstract::check_control_start_conditions(ControlCom::EControlType type)
{
	// the bite on the run is his own here, and he turns to the enemy only when he goes to him
	if (type == ControlCom::eControlRunAttack)		return false;
	if (type == ControlCom::eControlRotationJump)	return ((m_phase == ePhaseClose) && m_can_do_rotation_jump);

	return						(inherited::check_control_start_conditions(type));
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::set_phase(EPhase phase)
{
	m_phase						= phase;
	m_time_phase_started		= time();
	m_phase_start_position		= object->Position();

	if (phase == ePhaseClose) {
		m_enemy_on_right		= !m_enemy_on_right;
		m_time_side_chosen		= time();
		m_can_do_rotation_jump	= !!Random.randI(2);
	} else if (phase == ePhaseAway) {
		// he goes on as he runs
		const Fvector			from_enemy = object->Position() - object->EnemyMan.get_enemy()->Position(), direction = object->Direction();
		m_enemy_on_right		= (direction.x*from_enemy.z - direction.z*from_enemy.x > 0.f);
	}
}

TEMPLATE_SPECIALIZATION
Fvector CStateMonsterAttackOnRunAbstract::get_enemy_predicted_position()
{
	static const float			max_time = 2.f, min_speed = 1.f, max_enemy_speed = 10.f;

	CEntityAlive				*enemy = const_cast<CEntityAlive*>(object->EnemyMan.get_enemy());
	Fvector						velocity;
	enemy->character_physics_support()->movement()->GetCharacterVelocity(velocity);
	velocity.y					= 0.f;
	const float					enemy_speed = velocity.magnitude();
	if (enemy_speed > max_enemy_speed)	velocity.mul(max_enemy_speed/enemy_speed);

	const float					time = enemy->Position().distance_to(object->Position())/_max(min_speed, object->control().movement().velocity_current());
	return						(enemy->Position() + velocity*(_min(time, max_time)*object->get_attack_on_move_params().prediction_factor));
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::update_phase()
{
	const CEntityAlive			*enemy = object->EnemyMan.get_enemy();
	const float					distance = enemy->Position().distance_to_xz(object->Position());
	const u32					time_in_phase = time() - m_time_phase_started;
	const CBaseMonster::SAttackOnMoveParams	&params = object->get_attack_on_move_params();

	switch (m_phase) {
	case ePhaseClose:
		if ((time_in_phase > params.max_go_close_time) ||
			((time_in_phase > TOO_CLOSE_TIME) && (distance < object->MeleeChecker.get_max_distance())) ||
			(enemy->ai_location().level_vertex_id() == object->ai_location().level_vertex_id()))
			set_phase			(ePhaseAway);
		break;

	case ePhasePass:
		if ((time_in_phase > PASS_TIME) || (m_target.distance_to_xz(object->Position()) < 1.f))
			set_phase			(ePhaseAway);
		break;

	case ePhaseAway:
		if ((time_in_phase > params.prepare_time) || (distance > params.far_radius + PASS_DISTANCE) ||
			(m_phase_start_position.distance_to_xz(object->Position()) > 2.f*params.far_radius))
			set_phase			(ePhaseClose);
		break;
	}

	if ((m_phase == ePhaseClose) && (m_time_side_chosen + params.update_side_period < time())) {
		m_enemy_on_right		= !m_enemy_on_right;
		m_time_side_chosen		= time();
	}
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::update_attack(const Fvector &enemy_position)
{
	if (m_time_attack_end) {
		if (m_time_attack_end < time())	stop_attack();
		return;
	}
	if ((m_phase != ePhaseClose) || !object->EnemyMan.see_enemy_now())	return;
	if (!object->control().direction().is_face_target(enemy_position, ATTACK_ANGLE))	return;

	const EMotionAnim			anim = object->control().direction().is_from_right(enemy_position) ? eAnimAttackOnRunRight : eAnimAttackOnRunLeft;
	const u32					index = Random.randI(object->anim().get_animation_variants_count(anim));

	// the teeth have to come together just before the enemy
	const SAAParam				&params = object->anim().AA_GetParams(object->anim().get_motion_id(anim, index));
	const float					length = object->anim().get_animation_length(anim, index), way = params.time*length*object->control().movement().velocity_current();
	const float					distance = enemy_position.distance_to_xz(object->Position());
	if ((distance > way + .9f*params.dist) || (distance < way))	return;

	object->anim().set_override_animation	(anim, index);
	m_time_attack_end			= time() + u32(1000.f*length);
	set_phase					(ePhasePass);

	Msg("PROBE_BEAST %s bites %s on the run, %.1f m, at %.1f m/s", *object->cName(), *object->EnemyMan.get_enemy()->cName(), distance, object->control().movement().velocity_current()); // PROBE
}

// only where he can run straight
TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackOnRunAbstract::set_target(const Fvector &from, u32 from_vertex, const Fvector &target)
{
	const u32					vertex_id = ai().level_graph().check_position_in_direction(from_vertex, from, target);
	if (!ai().level_graph().valid_vertex_id(vertex_id) || !object->control().path_builder().accessible(vertex_id))	return false;

	m_target_vertex				= vertex_id;
	m_target.set				(target.x, ai().level_graph().vertex_plane_y(vertex_id, target.x, target.z), target.z);
	return						(true);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::select_close_target(const Fvector &enemy_position)
{
	Fvector						direction = enemy_position - object->Position();
	direction.y					= 0.f;
	direction.normalize_safe	();
	const Fvector				right = Fvector().set(direction.z, 0.f, -direction.x);
	const Fvector				target = enemy_position + direction*PASS_DISTANCE + right*(object->get_attack_on_move_params().attack_radius*(m_enemy_on_right ? -1.f : 1.f));

	const u32					enemy_vertex = object->EnemyMan.get_enemy()->ai_location().level_vertex_id();
	if (set_target(ai().level_graph().vertex_position(enemy_vertex), enemy_vertex, target))	return;

	m_target_vertex				= enemy_vertex;
	m_target					= ai().level_graph().vertex_position(enemy_vertex);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::select_away_target(const Fvector &enemy_position)
{
	static const float			step = 5.f, min_angle = PI_DIV_6;
	static const u32			attempts = 5;

	const float					radius = object->get_attack_on_move_params().far_radius;
	Fvector						from_enemy = object->Position() - enemy_position;
	from_enemy.y				= 0.f;
	from_enemy.normalize_safe	();
	const Fvector				along = Fvector().set(from_enemy.z, 0.f, -from_enemy.x)*(m_enemy_on_right ? 1.f : -1.f);

	// nearer and nearer to the enemy where there is no room, then to the other side
	for (u32 i=0; i < 2*attempts; ++i) {
		const float				angle = (i < attempts ? 1.f : -1.f)*_max(step/radius, min_angle), distance = radius*(1.f - float(i % attempts)/float(attempts));
		if (set_target(object->Position(), object->ai_location().level_vertex_id(), enemy_position + (from_enemy*_cos(angle) + along*_sin(angle))*distance))	return;
	}

	m_target_vertex				= object->EnemyMan.get_enemy()->ai_location().level_vertex_id();
	m_target					= ai().level_graph().vertex_position(m_target_vertex);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackOnRunAbstract::execute()
{
	const Fvector				enemy_position = get_enemy_predicted_position();

	update_phase				();
	if (m_phase == ePhaseClose)			select_close_target	(enemy_position);
	else if (m_phase == ePhaseAway)		select_away_target	(enemy_position);
	update_attack				(enemy_position);

	object->set_action					(ACT_RUN);
	object->anim().accel_activate		(eAT_Aggressive);
	object->anim().accel_set_braking	(false);
	object->path().set_target_point		(m_target, m_target_vertex);
	object->path().set_rebuild_time		(150);
	object->path().set_use_covers		(false);
	object->path().set_use_dest_orient	(false);
	object->path().set_try_min_time		(m_phase == ePhaseClose);
	object->path().extrapolate_path		(true);
	object->set_state_sound				(MonsterSound::eMonsterSoundAggressive);
}

#undef PASS_DISTANCE
#undef PASS_TIME
#undef TOO_CLOSE_TIME
#undef ATTACK_ANGLE
#undef MAX_ENEMY_HEIGHT
#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterAttackOnRunAbstract
