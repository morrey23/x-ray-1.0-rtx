#pragma once

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>
#define CStateControlFireAbstract CStateControlFire<_Object>

#define MAX_ENEMY_DISTANCE	30.f
#define STATE_MAX_TIME		3000
#define STATE_STRIKE_TIME	1500		// of one strike, no bullet stops it
#define STATE_EXECUTE_DELAY	3000

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::reinit()
{
	inherited::reinit();
	
	m_time_state_last_execute = 0;

}

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::initialize()
{
	inherited::initialize			();
	object->set_psy_fire_delay_zero	();
	object->set_mental_state		(CController::eStateDanger);
	object->play_control_sound_start	();		// the enemy hears it before it comes
	m_time_started					= time();
}

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::execute()
{
	object->set_action						(ACT_STAND_IDLE);
	object->dir().face_target				(object->EnemyMan.get_enemy());
	object->custom_dir().head_look_point	(get_head_position(const_cast<CEntityAlive *>(object->EnemyMan.get_enemy())));
	
	object->custom_anim().set_body_state	(CControllerAnimation::eTorsoIdle,CControllerAnimation::eLegsTypeStand);
}

TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::finalize()
{
	inherited::finalize();
	object->set_psy_fire_delay_default	();
	object->set_mental_state			(CController::eStateIdle);
	m_time_state_last_execute			= time();
}
TEMPLATE_SPECIALIZATION
void CStateControlFireAbstract::critical_finalize()
{
	inherited::critical_finalize();
	object->set_psy_fire_delay_default	();
	object->set_mental_state			(CController::eStateIdle);
	m_time_state_last_execute			= time();
}


TEMPLATE_SPECIALIZATION
bool CStateControlFireAbstract::check_start_conditions()
{
	if (!object->EnemyMan.see_enemy_now()) return false;
	if (object->EnemyMan.get_enemy()->Position().distance_to(object->Position()) > MAX_ENEMY_DISTANCE) return false;
	if (m_time_state_last_execute + STATE_EXECUTE_DELAY > time()) return false;

	return true;
}

TEMPLATE_SPECIALIZATION
bool CStateControlFireAbstract::check_completion()
{
	if (!object->EnemyMan.see_enemy_now()) return true;
	if (m_time_started + STATE_MAX_TIME < time()) return true;

	// he remembers a hit for 50 seconds, only one of now makes him hide
	if ((m_time_started + STATE_STRIKE_TIME < time()) && (object->HitMemory.get_last_hit_time() > m_time_started)) return true;

	return false;
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateControlFireAbstract
