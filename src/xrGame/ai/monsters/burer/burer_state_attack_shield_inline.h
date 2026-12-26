#pragma once

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateBurerAttackShieldAbstract CStateBurerAttackShield<_Object>

TEMPLATE_SPECIALIZATION
CStateBurerAttackShieldAbstract::CStateBurerAttackShield(_Object *obj) : inherited(obj)
{
	m_time_next_shield			= 0;
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackShieldAbstract::reinit()
{
	inherited::reinit			();
	m_time_next_shield			= 0;
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackShieldAbstract::initialize()
{
	inherited::initialize		();

	object->set_script_capture	(false);
	object->ActivateShield		();
	object->anim().set_override_animation	(eAnimShieldStart);

	m_time_anim_end				= time() + u32(1000.f*object->anim().get_animation_length(eAnimShieldStart, u32(-1)));
	m_time_next_particle		= 0;

	Msg("PROBE_BEAST %s raises the shield against %s, health %.2f", *object->cName(), *object->EnemyMan.get_enemy()->cName(), object->conditions().GetHealth()); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackShieldAbstract::execute()
{
	if (m_time_anim_end < time())
		object->anim().set_override_animation	(eAnimShieldContinue);

	if ((m_time_next_particle < time()) && *object->m_shield_keep_particle) {
		object->CParticlesPlayer::StartParticles	(object->m_shield_keep_particle, Fvector().set(0.f, 1.f, 0.f), object->ID(), -1, true);
		m_time_next_particle	= time() + object->m_shield_keep_particle_period;
	}

	object->set_action			(ACT_STAND_IDLE);
	object->dir().face_target	(object->EnemyMan.get_enemy(), 500);
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackShieldAbstract::finalize()
{
	inherited::finalize			();
	put_down					();
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackShieldAbstract::critical_finalize()
{
	inherited::critical_finalize();
	put_down					();
}

TEMPLATE_SPECIALIZATION
void CStateBurerAttackShieldAbstract::put_down()
{
	object->DeactivateShield	();
	object->anim().clear_override_animation	();
	object->set_script_capture	(true);

	m_time_next_shield			= time() + object->m_shield_cooldown;
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackShieldAbstract::check_start_conditions()
{
	return						((m_time_next_shield < time()) && object->EnemyMan.enemy_see_me_now() && !object->is_enemy_reloading());
}

TEMPLATE_SPECIALIZATION
bool CStateBurerAttackShieldAbstract::check_completion()
{
	return						((time_state_started + object->m_shield_time < time()) || object->is_enemy_reloading());
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateBurerAttackShieldAbstract
