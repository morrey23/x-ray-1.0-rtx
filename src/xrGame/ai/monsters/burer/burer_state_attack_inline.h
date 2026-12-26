#pragma once

#include "burer_state_attack_tele.h"
#include "burer_state_attack_gravi.h"
#include "burer_state_attack_shield.h"
#include "burer_state_attack_antiaim.h"
#include "burer_state_attack_melee.h"
#include "../states/monster_state_attack_run.h"
#include "../states/state_look_point.h"
#include "../states/state_move_to_restrictor.h"
#include "burer_state_attack_run_around.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateBurerAttackAbstract CStateBurerAttack<_Object>

#define HEALTH_DELTA			0.01f
#define LOST_HEALTH_TIME		1000	// he thinks of the wound so long
#define RUN_AWAY_DELAY			5000

TEMPLATE_SPECIALIZATION
CStateBurerAttackAbstract::CStateBurerAttack(_Object *obj) : inherited(obj)
{
	add_state(eStateBurerAttack_Tele,		xr_new<CStateBurerAttackTele<_Object> >		(obj));
	add_state(eStateBurerAttack_Gravi,		xr_new<CStateBurerAttackGravi<_Object> >	(obj));
	add_state(eStateBurerAttack_Shield,		xr_new<CStateBurerAttackShield<_Object> >	(obj));
	add_state(eStateBurerAttack_AntiAim,	xr_new<CStateBurerAttackAntiAim<_Object> >	(obj));
	add_state(eStateBurerAttack_Melee,		xr_new<CStateBurerAttackMelee<_Object> >	(obj));
	
	add_state(eStateBurerAttack_FaceEnemy,	xr_new<CStateMonsterLookToPoint<_Object> >	(obj));
	add_state(eStateBurerAttack_RunAround,	xr_new<CStateBurerAttackRunAround<_Object> >(obj));
	add_state(eStateAttack_Run,				xr_new<CStateMonsterAttackRun<_Object> >	(obj));

	add_state(eStateCustomMoveToRestrictor,	xr_new<CStateMonsterMoveToRestrictor<_Object> >(obj));
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAbstract::initialize()
{
	inherited::initialize	();
	m_last_health			= object->conditions().GetHealth();
	m_time_lost_health		= 0;
	m_time_next_run_away	= 0;
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackAbstract::is_wounded()
{
	return					((m_time_lost_health != 0) && (m_time_lost_health + LOST_HEALTH_TIME > time()));
}

// nothing that he has to finish
TEMPLATE_SPECIALIZATION
bool CStateBurerAttackAbstract::is_moving_state()
{
	return					((current_substate == eStateBurerAttack_FaceEnemy) || (current_substate == eStateBurerAttack_RunAround) || (current_substate == eStateAttack_Run));
}

// the more it costs the enemy the sooner he does it
TEMPLATE_SPECIALIZATION
bool CStateBurerAttackAbstract::select_ability()
{
	static const EMonsterState	abilities[] = {eStateBurerAttack_Gravi, eStateBurerAttack_Shield, eStateBurerAttack_AntiAim, eStateBurerAttack_Tele, eStateBurerAttack_Melee};

	for (u32 i=0; i<sizeof(abilities)/sizeof(abilities[0]); ++i) {
		if ((abilities[i] == eStateBurerAttack_Shield) && !is_wounded())	continue;
		// who runs away stops for a grenade, not for a crate
		if ((abilities[i] == eStateBurerAttack_Tele) && (current_substate == eStateBurerAttack_RunAround) && !object->FindGrenade())	continue;
		if (!get_state(abilities[i])->check_start_conditions())				continue;

		select_state		(abilities[i]);
		return				true;
	}

	return					false;
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAbstract::select_movement()
{
	const float				dist = object->EnemyMan.get_enemy()->Position().distance_to(object->Position());

	if ((is_wounded() || (dist < object->m_runaway_distance)) && (m_time_next_run_away < time())) {
		m_time_next_run_away	= time() + object->m_max_runaway_time + RUN_AWAY_DELAY;
		select_state		(eStateBurerAttack_RunAround);
	} else
		select_state		((dist > object->m_normal_distance) ? eStateAttack_Run : eStateBurerAttack_FaceEnemy);
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAbstract::reselect_state()
{
	if (get_state(eStateCustomMoveToRestrictor)->check_start_conditions()) {
		select_state(eStateCustomMoveToRestrictor);
		return;
	}

	if (!select_ability()) select_movement();
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAbstract::setup_substates()
{
	state_ptr state = get_state_current();

	if (current_substate == eStateBurerAttack_FaceEnemy) {
		SStateDataLookToPoint data;
		
		data.point				= object->EnemyMan.get_enemy()->Position(); 
		data.action.action		= ACT_STAND_IDLE;
		data.action.sound_type	= MonsterSound::eMonsterSoundAggressive;
		data.action.sound_delay	= object->db().m_dwAttackSndDelay;

		state->fill_data_with(&data, sizeof(SStateDataLookToPoint));

		return;
	}
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAbstract::check_force_state()
{
	const float				health = object->conditions().GetHealth();
	if (health < m_last_health - HEALTH_DELTA)	m_time_lost_health = time();
	if (_abs(health - m_last_health) > HEALTH_DELTA)	m_last_health = health;

	if (!is_moving_state() || select_ability())	return;

	// he does not come nearer than he needs
	if ((current_substate == eStateAttack_Run) && (object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) < object->m_normal_distance))
		select_state		(eStateBurerAttack_FaceEnemy);
}

#undef HEALTH_DELTA
#undef LOST_HEALTH_TIME
#undef RUN_AWAY_DELAY
#undef TEMPLATE_SPECIALIZATION
#undef CStateBurerAttackAbstract
