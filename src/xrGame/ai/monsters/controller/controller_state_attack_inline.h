#pragma once

#include "controller_state_attack_moveout.h"
#include "controller_state_attack_camp.h"
#include "controller_state_attack_fire.h"
#include "../states/state_move_to_point.h"
#include "../monster_cover_manager.h"
#include "../ai_monster_squad_manager.h"

#define COVER_RADIUS			12.f		// he does not run farther to it
#define COVER_SEARCH_DELAY		5000
#define COVER_HIDE_TIME			6000		// something may be in his way
#define COVER_MIN_ENEMY_DIST	5.f			// nearer than that he walks up to him and strikes with his hands
#define COVER_MAX_ENEMY_DIST	35.f
#define COVER_FORGET_TIME		15000		// the enemy does not come, he goes to look for him
#define COVER_HIT_TIME			2000		// he is under fire

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateControllerAttackAbstract CStateControllerAttack<_Object>

TEMPLATE_SPECIALIZATION
CStateControllerAttackAbstract::CStateControllerAttack(_Object *obj) : inherited(obj)
{
	add_state	(eStateAttack_HideInCover,	xr_new<CStateMonsterMoveToPointEx<_Object> >(obj));
	add_state	(eStateAttack_CampInCover,	xr_new<CStateControlCamp<_Object> >		(obj));
	add_state	(eStateAttack_MoveOut,		xr_new<CStateControlMoveOut<_Object> >	(obj));
	add_state	(eStateAttack_ControlFire,	xr_new<CStateControlFire<_Object> >		(obj));
}

TEMPLATE_SPECIALIZATION
void CStateControllerAttackAbstract::reinit()
{
	inherited::reinit	();
	m_cover_vertex		= u32(-1);
	m_time_next_search	= 0;
}

TEMPLATE_SPECIALIZATION
void CStateControllerAttackAbstract::execute()
{
	if ((current_substate == u32(-1)) || get_state_current()->check_completion()) {
		const EMonsterState	state_id = get_next_state();

		// the first one was found by check_start_conditions()
		if ((state_id == eStateAttack_HideInCover) && (current_substate != u32(-1)) && !select_cover())
			return;

		Msg("PROBE_BEAST %s in cover : %u after %u, sees %d, %.1f m to the enemy, cover in %.1f m", *object->cName(), state_id & 255, current_substate & 255, object->EnemyMan.see_enemy_now(), object->EnemyMan.get_enemy()->Position().distance_to(object->Position()), m_cover_position.distance_to(object->Position())); // PROBE
		select_state		(state_id);
	}

	get_state_current()->execute	();
	prev_substate			= current_substate;

	// he looks back while he runs
	if (current_substate == eStateAttack_HideInCover)
		object->custom_dir().head_look_point	(get_head_position(const_cast<CEntityAlive*>(object->EnemyMan.get_enemy())));
}

TEMPLATE_SPECIALIZATION
EMonsterState CStateControllerAttackAbstract::get_next_state()
{
	switch (current_substate) {
		case eStateAttack_HideInCover:
			return			eStateAttack_CampInCover;
		case eStateAttack_CampInCover:
			if (!object->EnemyMan.see_enemy_now())
				return		eStateAttack_MoveOut;
			// the enemy has come round the corner himself
		case eStateAttack_MoveOut:
			if (get_state(eStateAttack_ControlFire)->check_start_conditions())
				return		eStateAttack_ControlFire;
	}

	return					eStateAttack_HideInCover;
}

TEMPLATE_SPECIALIZATION
void CStateControllerAttackAbstract::setup_substates()
{
	if (current_substate != eStateAttack_HideInCover)	return;

	SStateDataMoveToPointEx	data;
	data.point				= m_cover_position;
	data.vertex				= m_cover_vertex;
	data.action.action		= ACT_RUN;
	data.action.time_out	= COVER_HIDE_TIME;
	data.completion_dist	= 0.f;		// get exactly to the point
	data.time_to_rebuild	= 0;		// do not rebuild
	data.accelerated		= true;
	data.braking			= false;
	data.accel_type 		= eAT_Aggressive;
	data.action.sound_type	= MonsterSound::eMonsterSoundAggressive;
	data.action.sound_delay = object->db().m_dwAttackSndDelay;

	get_state_current()->fill_data_with	(&data, sizeof(SStateDataMoveToPointEx));
}

TEMPLATE_SPECIALIZATION
bool CStateControllerAttackAbstract::check_start_conditions()
{
	if (!object->can_attack_from_cover() || (m_time_next_search > time()))	return false;

	// he has met the enemy
	if (!object->EnemyMan.see_enemy_now() && (object->HitMemory.get_last_hit_time() + COVER_HIT_TIME < time()))	return false;

	const float	distance = object->EnemyMan.get_enemy()->Position().distance_to(object->Position());
	if ((distance < COVER_MIN_ENEMY_DIST) || (distance > COVER_MAX_ENEMY_DIST))	return false;

	m_time_next_search		= time() + COVER_SEARCH_DELAY;
	return					(select_cover());
}

TEMPLATE_SPECIALIZATION
bool CStateControllerAttackAbstract::check_completion()
{
	if (m_cover_vertex == u32(-1))	return true;
	if (object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) < COVER_MIN_ENEMY_DIST)	return true;

	return					(object->EnemyMan.get_enemy_time_last_seen() + COVER_FORGET_TIME < time());
}

TEMPLATE_SPECIALIZATION
void CStateControllerAttackAbstract::finalize()
{
	critical_finalize		();
}

TEMPLATE_SPECIALIZATION
void CStateControllerAttackAbstract::critical_finalize()
{
	inherited::critical_finalize	();
	leave_cover				();
	m_time_next_search		= time() + COVER_SEARCH_DELAY;
}

TEMPLATE_SPECIALIZATION
bool CStateControllerAttackAbstract::select_cover()
{
	leave_cover				();

	const CCoverPoint		*point = object->CoverMan->find_nearest_cover(get_head_position(const_cast<CEntityAlive*>(object->EnemyMan.get_enemy())), COVER_RADIUS, COVER_MIN_ENEMY_DIST);
	if (!point)				return false;

	m_cover_position		= point->position();
	m_cover_vertex			= point->level_vertex_id();
	monster_squad().get_squad(object)->lock_cover	(m_cover_vertex);
	return					true;
}

TEMPLATE_SPECIALIZATION
void CStateControllerAttackAbstract::leave_cover()
{
	if (m_cover_vertex == u32(-1))	return;

	monster_squad().get_squad(object)->unlock_cover	(m_cover_vertex);
	m_cover_vertex			= u32(-1);
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateControllerAttackAbstract