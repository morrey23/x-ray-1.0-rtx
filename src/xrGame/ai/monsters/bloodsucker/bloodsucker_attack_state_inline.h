#pragma once

//#include "bloodsucker_attack_state_hide.h"
#include "../../../entitycondition.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CBloodsuckerStateAttackAbstract CBloodsuckerStateAttack<_Object>

TEMPLATE_SPECIALIZATION
CBloodsuckerStateAttackAbstract::CBloodsuckerStateAttack(_Object *obj) : inherited_attack(obj)
{
	//add_state(eStateAttack_Hide,	xr_new<CBloodsuckerStateAttackHide<_Object> > (obj));
	add_state	(eStateAttack_Hide,	xr_new<CBloodsuckerStateAttackBackstab<_Object> >(obj));
}

TEMPLATE_SPECIALIZATION
CBloodsuckerStateAttackAbstract::~CBloodsuckerStateAttack()
{
}

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackAbstract::initialize()
{
	inherited_attack::initialize	();
	m_time_stop_invis		= 0;
}

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackAbstract::finalize()
{
	inherited::finalize();
	object->stop_invisible_predator();
}

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackAbstract::critical_finalize()
{
	inherited::critical_finalize();
	object->stop_invisible_predator();
}

#define	INVIS_ACTIVATE_DELAY	3000
#define INVIS_DIST_TO_ENEMY		5.f

#define RETREAT_TIME			1500		// how long he runs away from the enemy
#define RETREAT_HEALTH_LOSS		0.15f		// lost in one melee, makes him run
#define BACKSTAB_TIME			4000		// he goes round the enemy not longer than that

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackAbstract::execute()
{
	bool selected = false;

	if (check_home_point()) {
		select_state	(eStateAttack_MoveToHomePoint);
		selected		= true;
	} else if (check_retreat()) {
		select_state	(eStateAttack_RunAway);
		selected		= true;
	} else if (check_hiding()) {
		select_state	(eStateAttack_Hide);
		selected		= true;
	} else if (check_steal_state()) {
		select_state	(eStateAttack_Steal);
		selected		= true;
	} else if (check_camp_state()) {
		select_state	(eStateAttackCamp);
		selected		= true;
	} else if (check_find_enemy_state()) {
		select_state	(eStateAttack_FindEnemy);
		selected		= true;
	} else if (check_attack_on_run_state()) {
		select_state	(eStateAttack_Attack_On_Run);
		selected		= true;
	} else if (check_run_attack_state()) {
		select_state	(eStateAttack_RunAttack);
		selected		= true;
	}

	if (!selected) {
		// определить тип атаки
		bool b_melee = false; 

		if (prev_substate == eStateAttack_Melee) {
			if (!get_state_current()->check_completion()) {
				b_melee = true;
			}
		} else if (get_state(eStateAttack_Melee)->check_start_conditions()) {
			b_melee = true;
		}
		
		if (!b_melee && (prev_substate == eStateAttack_Melee)) {
			select_state	(eStateAttack_Hide);
		} else
		// установить целевое состояние
		if (b_melee) {  
			// check if enemy is behind me for a long time
			// [TODO] make specific state and replace run_away state (to avoid ratation jumps)
			//if (check_behinder()) 
			//	select_state(eStateAttack_RunAway);
			//else 
				select_state(eStateAttack_Melee);
		}
		else select_state(eStateAttack_Run);
	}

	// clear behinder var if not melee state selected
	if (current_substate != eStateAttack_Melee) m_time_start_check_behinder = 0;
	update_invisibility				();
	
	get_state_current()->execute	();
	prev_substate = current_substate;

	// Notify squad	
	CMonsterSquad *squad	= monster_squad().get_squad(object);
	if (squad) {
		SMemberGoal			goal;

		goal.type			= MG_AttackEnemy;
		goal.entity			= const_cast<CEntityAlive*>(object->EnemyMan.get_enemy());

		squad->UpdateGoal	(object, goal);
	}
	//////////////////////////////////////////////////////////////////////////
}



TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackAbstract::update_invisibility()
{
	const bool	near_enemy = (object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) < INVIS_DIST_TO_ENEMY);

	if (object->state_invisible) {
		// check conditions to stop invis
		if ((current_substate == eStateAttack_Melee) || ((current_substate == eStateAttack_Attack_On_Run) && near_enemy)) {
			object->stop_invisible_predator	();
			m_time_stop_invis				= time();		
		}
	} else {
		// check conditions to start invis
		if ((current_substate == eStateAttack_Hide) || (current_substate == eStateAttack_RunAway)) {
			object->start_invisible_predator();
		} else 
		if (((current_substate == eStateAttack_Run) || (current_substate == eStateAttack_Attack_On_Run)) && !near_enemy) {
			if (m_time_stop_invis + INVIS_ACTIVATE_DELAY < time()) 
				object->start_invisible_predator();
		}
	}
}

// a strike that has reached the enemy or a bad wound ends the melee, he runs off unseen
TEMPLATE_SPECIALIZATION
bool CBloodsuckerStateAttackAbstract::check_retreat()
{
	if (current_substate == eStateAttack_RunAway)
		return (get_state_current()->time_started() + RETREAT_TIME > time());

	if ((current_substate != eStateAttack_Melee) && (current_substate != eStateAttack_Attack_On_Run))
		return false;

	return (
		(object->m_time_last_attack_success > get_state_current()->time_started()) ||
		(object->conditions().GetHealth() < m_melee_health - RETREAT_HEALTH_LOSS)
	);
}

TEMPLATE_SPECIALIZATION
bool CBloodsuckerStateAttackAbstract::check_hiding()
{
	// has run off, now to the back of the enemy
	if (current_substate == eStateAttack_RunAway)
		return true;

	if (current_substate == eStateAttack_Hide)
		return (!get_state_current()->check_completion());

	return false;
}

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackAbstract::setup_substates()
{
	state_ptr state = get_state_current();

	if ((current_substate == eStateAttack_Melee) || (current_substate == eStateAttack_Attack_On_Run)) {
		m_melee_health			= object->conditions().GetHealth();
		return;
	}

	if (current_substate == eStateAttack_Hide) {

		SStateDataMoveToPointEx data;		// the point is the enemy, wherever he goes

		data.action.action		= ACT_RUN;
		data.action.time_out	= BACKSTAB_TIME;
		data.completion_dist	= 1.f;
		data.time_to_rebuild	= 200;
		data.accelerated		= true;
		data.braking			= false;
		data.accel_type 		= eAT_Aggressive;
		data.action.sound_type	= MonsterSound::eMonsterSoundAggressive;
		data.action.sound_delay = object->db().m_dwAttackSndDelay;

		state->fill_data_with(&data, sizeof(SStateDataMoveToPointEx));

		return;
	}

	inherited_attack::setup_substates();
}

//////////////////////////////////////////////////////////////////////////
// CBloodsuckerStateAttackBackstab
//////////////////////////////////////////////////////////////////////////

#define CBloodsuckerStateAttackBackstabAbstract CBloodsuckerStateAttackBackstab<_Object>

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackBackstabAbstract::execute()
{
	data.point							= object->EnemyMan.get_enemy_position();
	data.vertex							= object->EnemyMan.get_enemy_vertex();

	inherited::execute					();

	// the path ends in the direction the enemy looks, that is behind his back
	object->path().set_try_min_time		(false);
	object->path().set_use_dest_orient	(true);
	object->path().set_dest_direction	(object->EnemyMan.get_enemy()->Direction());
}

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackBackstabAbstract::finalize()
{
	inherited::finalize					();
	object->path().set_use_dest_orient	(false);
}

TEMPLATE_SPECIALIZATION
void CBloodsuckerStateAttackBackstabAbstract::critical_finalize()
{
	inherited::critical_finalize		();
	object->path().set_use_dest_orient	(false);
}

#undef TEMPLATE_SPECIALIZATION
#undef CBloodsuckerStateAttackAbstract
#undef CBloodsuckerStateAttackBackstabAbstract

