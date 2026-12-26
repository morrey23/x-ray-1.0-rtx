#pragma once

#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../ai_object_location.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateChimeraAttackJumpAbstract CStateChimeraAttackJump<_Object>

#define NO_JUMP_TIME			6000	// there is no room for her here, she goes with her claws then
#define NO_JUMP_DELAY			10000
#define TURN_TIME				1500
#define JUMP_ANGLE				PI_DIV_6
#define MIN_POINT_RADIUS		3.f
#define MIN_WAIT_DISTANCE		6.f
#define SIDE_PERIOD				4000

TEMPLATE_SPECIALIZATION
CStateChimeraAttackJumpAbstract::CStateChimeraAttackJump(_Object *obj) : inherited(obj)
{
	m_phase						= ePhaseMove;
	m_time_next_start			= 0;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::initialize()
{
	inherited::initialize		();
	object->path().prepare_builder	();

	m_time_side_chosen			= 0;
	m_jumps_count				= 0;
	m_time_last_jump			= time();
	m_time_next_jump			= 0;
	set_phase					(ePhaseMove);

	Msg("PROBE_BEAST %s goes to leap round %s, %.1f m", *object->cName(), *object->EnemyMan.get_enemy()->cName(), object->EnemyMan.get_enemy()->Position().distance_to(object->Position())); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::finalize()
{
	inherited::finalize			();
	object->path().extrapolate_path	(false);
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::critical_finalize()
{
	inherited::critical_finalize();
	object->path().extrapolate_path	(false);
	if (m_time_last_jump + NO_JUMP_TIME < time())	m_time_next_start = time() + NO_JUMP_DELAY;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::check_start_conditions()
{
	return						((m_time_next_start < time()) && object->EnemyMan.see_enemy_now() &&
		(object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) < object->com_man().get_jump_control()->get_max_distance()));
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::check_completion()
{
	if (m_phase == ePhaseJump)	return false;
	return						((m_time_last_jump + NO_JUMP_TIME < time()) ||
		(object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) > object->com_man().get_jump_control()->get_max_distance() + object->get_attack_params().attack_radius));
}

// the leap at the enemy begins by itself when she is turned to him
TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::check_control_start_conditions(ControlCom::EControlType type)
{
	if (type == ControlCom::eControlJump)	return ((m_phase == ePhaseAimEnemy) && !is_waiting());
	return						inherited::check_control_start_conditions(type);
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::is_unseen_behind()
{
	const CEntityAlive			*enemy = object->EnemyMan.get_enemy();
	const Fvector				from_enemy = object->Position() - enemy->Position();
	return						((from_enemy.magnitude() > MIN_WAIT_DISTANCE) &&
		(angle_difference(from_enemy.getH(), enemy->Direction().getH()) > 5.f*PI_DIV_6) && !object->EnemyMan.enemy_see_me_now());
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::is_waiting()
{
	return						((m_phase == ePhaseAimEnemy) && (m_time_phase_started + object->get_attack_params().stealth_timeout > time()) && is_unseen_behind());
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::set_phase(EPhase phase)
{
	m_phase						= phase;
	m_time_phase_started		= time();
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::start_jump(u32 delay)
{
	Msg("PROBE_BEAST %s leaps %s %s, %.1f m, leap %d", *object->cName(), m_phase == ePhaseAimEnemy ? "at" : "past", *object->EnemyMan.get_enemy()->cName(), object->EnemyMan.get_enemy()->Position().distance_to(object->Position()), m_jumps_count); // PROBE

	++m_jumps_count;
	m_time_last_jump			= time();
	m_time_next_jump			= time() + delay;
	set_phase					(ePhaseJump);
	object->sound().play		(MonsterSound::eMonsterSoundAggressive);
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::update_phase()
{
	const CChimera::SAttackParams	&params = object->get_attack_params();

	switch (m_phase) {
	case ePhaseMove:
		if ((m_time_next_jump < time()) && object->EnemyMan.see_enemy_now()) {
			const bool			at_enemy = (m_jumps_count % (params.num_attack_jumps + params.num_prepare_jumps) < params.num_attack_jumps);
			if (at_enemy && select_jump_at_enemy())			set_phase(ePhaseAimEnemy);
			else if (select_jump_past_enemy())				set_phase(ePhaseAimPoint);
			else if (!at_enemy && select_jump_at_enemy())	set_phase(ePhaseAimEnemy);
		}
		break;

	case ePhaseAimEnemy:
		if (object->com_man().jump_is_active())				start_jump(params.attack_jump_timeout);
		else if (m_time_phase_started + TURN_TIME + params.stealth_timeout < time())	set_phase(ePhaseMove);
		break;

	case ePhaseAimPoint:
		if (object->control().direction().is_face_target(m_target, JUMP_ANGLE)) {
			if (object->com_man().can_jump(m_target))		object->com_man().script_jump(m_target, -1.f);
			if (object->com_man().jump_is_active())			start_jump(params.prepare_jump_timeout);
			else											set_phase(ePhaseMove);
		} else if (m_time_phase_started + TURN_TIME < time())	set_phase(ePhaseMove);
		break;

	case ePhaseJump:
		if (!object->com_man().jump_is_active())			set_phase(ePhaseMove);
		break;
	}
}

// on the ground round the enemy, where one may go straight from him
TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::set_target(float yaw, float radius)
{
	const CEntityAlive			*enemy = object->EnemyMan.get_enemy();
	const u32					enemy_vertex = enemy->ai_location().level_vertex_id();
	const Fvector				target = Fvector().mad(enemy->Position(), Fvector().setHP(yaw, 0.f), radius);
	const u32					vertex_id = ai().level_graph().check_position_in_direction(enemy_vertex, ai().level_graph().vertex_position(enemy_vertex), target);
	if (!ai().level_graph().valid_vertex_id(vertex_id) || !object->control().path_builder().accessible(vertex_id))	return false;

	m_target_vertex				= vertex_id;
	m_target.set				(target.x, ai().level_graph().vertex_plane_y(vertex_id, target.x, target.z), target.z);
	return						true;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::select_jump_at_enemy()
{
	const CControlJump			&jump = *object->com_man().get_jump_control();
	const float					distance = object->EnemyMan.get_enemy()->Position().distance_to(object->Position());
	return						((distance > jump.get_min_distance()) && (distance < jump.get_max_distance()) && set_target(0.f, 0.f) && object->com_man().can_jump(m_target));
}

// one place at a time, the next one when she thinks again
TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackJumpAbstract::select_jump_past_enemy()
{
	const CControlJump			&jump = *object->com_man().get_jump_control();
	const float					behind = object->EnemyMan.get_enemy()->Direction().getH() + PI;
	if (!set_target(angle_normalize(behind + (Random.randI(2) ? 0.f : Random.randF(-PI, PI))), Random.randF(MIN_POINT_RADIUS, object->get_attack_params().attack_radius)))	return false;

	const float					distance = m_target.distance_to(object->Position());
	return						((distance > jump.get_min_distance()) && (distance < jump.get_max_distance()) && object->com_man().can_jump(m_target));
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::select_move_target()
{
	if (m_time_side_chosen + SIDE_PERIOD < time()) {
		m_move_left				= !!Random.randI(2);
		m_time_side_chosen		= time();
	}

	const CEntityAlive			*enemy = object->EnemyMan.get_enemy();
	const float					yaw = Fvector().sub(object->Position(), enemy->Position()).getH();
	for (float angle = PI_DIV_4; angle < PI_MUL_2; angle += PI_DIV_4)
		if (set_target(angle_normalize(yaw + (m_move_left ? -angle : angle)), object->get_attack_params().attack_radius))	return;

	m_target_vertex				= enemy->ai_location().level_vertex_id();
	m_target					= ai().level_graph().vertex_position(m_target_vertex);
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackJumpAbstract::execute()
{
	update_phase				();
	object->set_state_sound		(MonsterSound::eMonsterSoundAggressive);

	if ((m_phase == ePhaseAimEnemy) || (m_phase == ePhaseAimPoint)) {
		const Fvector			target = (m_phase == ePhaseAimEnemy) ? object->EnemyMan.get_enemy()->Position() : m_target;
		object->set_action		(ACT_STAND_IDLE);
		object->dir().face_target	(target);
		if (is_waiting() && object->control().direction().is_face_target(target, JUMP_ANGLE))	object->anim().SetSpecParams(ASP_THREATEN);
		return;
	}

	select_move_target					();
	object->set_action					(ACT_RUN);
	object->anim().accel_activate		(eAT_Aggressive);
	object->anim().accel_set_braking	(false);
	object->path().set_target_point		(m_target, m_target_vertex);
	object->path().set_rebuild_time		(250);
	object->path().set_use_covers		(false);
	object->path().set_use_dest_orient	(false);
	object->path().set_try_min_time		(false);
	object->path().extrapolate_path		(true);
}

#undef NO_JUMP_TIME
#undef NO_JUMP_DELAY
#undef TURN_TIME
#undef JUMP_ANGLE
#undef MIN_POINT_RADIUS
#undef MIN_WAIT_DISTANCE
#undef SIDE_PERIOD
#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraAttackJumpAbstract
