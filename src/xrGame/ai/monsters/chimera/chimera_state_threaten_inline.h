#pragma once

#include "chimera_state_threaten_roar.h"


#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateChimeraThreatenAbstract CStateChimeraThreaten<_Object>

TEMPLATE_SPECIALIZATION
CStateChimeraThreatenAbstract::CStateChimeraThreaten(_Object *obj) : inherited(obj)
{
	add_state(eStateRoar,		xr_new<CStateChimeraThreatenRoar<_Object> >	(obj));
}

TEMPLATE_SPECIALIZATION
CStateChimeraThreatenAbstract::~CStateChimeraThreaten()
{
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::reinit()
{
	inherited::reinit	();

	m_last_time_threaten = 0;
}


#define THREATEN_MIN_DIST	7.f
#define THREATEN_MAX_DIST	25.f		// the enemy should see it
#define THREATEN_BREAK_DIST	5.f
#define THREATEN_DELAY		60000

TEMPLATE_SPECIALIZATION
bool CStateChimeraThreatenAbstract::check_start_conditions()
{
	float dist = object->Position().distance_to(object->EnemyMan.get_enemy_position());
	if ((dist < THREATEN_MIN_DIST) || (dist > THREATEN_MAX_DIST))	return false;
	if (!object->EnemyMan.see_enemy_now())				return false;
	if (object->HitMemory.is_hit())						return false;
	if (object->hear_dangerous_sound)					return false;
	if (object->com_man().jump_is_active())				return false;
	if (m_last_time_threaten && (m_last_time_threaten + THREATEN_DELAY > Device.dwTimeGlobal)) return false;

	return true;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraThreatenAbstract::check_completion()
{
	if (object->Position().distance_to(object->EnemyMan.get_enemy_position()) < THREATEN_BREAK_DIST) return true;
	if (object->HitMemory.is_hit()) return true;

	// the roar has ended
	return ((prev_substate == eStateRoar) && (current_substate == u32(-1)));
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::initialize()
{
	inherited::initialize	();
	object->SetUpperState	();
	Msg("PROBE_BEAST %s threatens %s, %.1f m", *object->cName(), *object->EnemyMan.get_enemy()->cName(), object->EnemyMan.get_enemy()->Position().distance_to(object->Position())); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::reselect_state()
{
	select_state(eStateRoar);
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::finalize()
{
	inherited::finalize		();
	object->SetUpperState	(false);
	m_last_time_threaten	 = Device.dwTimeGlobal;
}

TEMPLATE_SPECIALIZATION
void CStateChimeraThreatenAbstract::critical_finalize()
{
	inherited::critical_finalize();
	object->SetUpperState	(false);
	m_last_time_threaten	 = Device.dwTimeGlobal;
}


#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraThreatenAbstract
