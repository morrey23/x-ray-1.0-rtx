#pragma once

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateBurerAttackAntiAimAbstract CStateBurerAttackAntiAim<_Object>

#define PULL_TIME				.7f		// the hands go back then

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAntiAimAbstract::initialize()
{
	inherited::initialize		();

	object->set_script_capture	(false);
	object->anim().set_override_animation	(eAnimAntiAimAbility);

	const float					length = object->anim().get_animation_length(eAnimAntiAimAbility, u32(-1));
	m_time_pull					= time() + u32(1000.f*PULL_TIME*length);
	m_time_anim_end				= time() + u32(1000.f*length);
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAntiAimAbstract::execute()
{
	if (m_time_pull && (m_time_pull < time())) {
		m_time_pull				= 0;
		object->pull_weapon		();
	}

	object->set_action			(ACT_STAND_IDLE);
	object->dir().face_target	(object->EnemyMan.get_enemy(), 500);
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAntiAimAbstract::finalize()
{
	inherited::finalize			();
	object->anim().clear_override_animation	();
	object->set_script_capture	(true);
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackAntiAimAbstract::critical_finalize()
{
	inherited::critical_finalize();
	object->anim().clear_override_animation	();
	object->set_script_capture	(true);
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackAntiAimAbstract::check_start_conditions()
{
	return						(object->is_aimed_at() && !object->com_man().ta_is_active());
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackAntiAimAbstract::check_completion()
{
	return						(m_time_anim_end < time());
}

#undef PULL_TIME
#undef TEMPLATE_SPECIALIZATION
#undef CStateBurerAttackAntiAimAbstract
