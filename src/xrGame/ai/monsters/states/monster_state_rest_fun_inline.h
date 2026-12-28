#pragma once

#include "../../../PhysicsShell.h"
#include "../../../loose_things.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateMonsterRestFunAbstract CStateMonsterRestFun<_Object>

TEMPLATE_SPECIALIZATION
CStateMonsterRestFunAbstract::CStateMonsterRestFun(_Object *obj) : inherited(obj)
{
	m_toy_id				= u16(-1);
	m_next_check_time		= 0;
	m_next_push_time		= 0;
	m_end_time				= 0;
}

TEMPLATE_SPECIALIZATION
CPhysicsShellHolder *CStateMonsterRestFunAbstract::toy() const
{
	return					loose_things::get_thing(Level().Objects.net_Find(m_toy_id),flt_max,0.f,flt_max);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterRestFunAbstract::initialize()
{
	static const u32		min_time = 7000, max_time = 14000;

	inherited::initialize	();

	m_next_push_time		= 0;
	m_end_time				= Device.dwTimeGlobal + Random.randI(min_time,max_time);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterRestFunAbstract::execute()
{
	static const u32		push_interval = 700;
	static const float		reach = .5f, walk_distance = 2.f;

	CPhysicsShellHolder		*target = toy();
	if (!target)
		return;

	float const				distance = object->Position().distance_to_xz(target->Position());
	object->set_action		(distance > walk_distance ? ACT_RUN : ACT_WALK_FWD);
	object->path().set_target_point		(target->Position());
	object->path().set_rebuild_time		(200);
	object->path().set_use_covers		(false);
	object->path().set_distance_to_end	(0.f);
	object->anim().accel_activate		(eAT_Calm);
	object->anim().accel_set_braking	(false);
	object->set_state_sound	(MonsterSound::eMonsterSoundIdle);

	if ((distance > object->Radius()*.5f + target->Radius() + reach) || (Device.dwTimeGlobal < m_next_push_time))
		return;

	m_next_push_time		= Device.dwTimeGlobal + push_interval;
	object->play_with		(*target);
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterRestFunAbstract::check_start_conditions()
{
	static const u32		min_interval = 8000, max_interval = 20000;

	if (Device.dwTimeGlobal < m_next_check_time)
		return				false;

	m_next_check_time		= Device.dwTimeGlobal + Random.randI(min_interval,max_interval);
	const CPhysicsShellHolder	*found = object->find_toy();
	m_toy_id				= found ? found->ID() : u16(-1);
	return					found != 0;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterRestFunAbstract::check_completion()
{
	static const float		max_distance = 14.f;

	const CPhysicsShellHolder	*target = toy();
	return					!target || (Device.dwTimeGlobal > m_end_time) || (object->Position().distance_to(target->Position()) > max_distance);
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterRestFunAbstract
