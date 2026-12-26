#pragma once

#include "chimera_state_attack_jump.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateChimeraAttackAbstract CStateChimeraAttack<_Object>

TEMPLATE_SPECIALIZATION
CStateChimeraAttackAbstract::CStateChimeraAttack(_Object *obj) : inherited(obj)
{
	add_state(eStateChimeraAttack_Jump,	xr_new<CStateChimeraAttackJump<_Object> >	(obj));
}

TEMPLATE_SPECIALIZATION
void CStateChimeraAttackAbstract::execute()
{
	if (!check_jump_state()) {
		inherited::execute		();
		return;
	}

	select_state				(eStateChimeraAttack_Jump);
	get_state_current()->execute();
	prev_substate				= current_substate;
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackAbstract::check_jump_state()
{
	if (check_home_point())		return false;
	if (prev_substate == eStateChimeraAttack_Jump)	return !get_state(eStateChimeraAttack_Jump)->check_completion();
	return						get_state(eStateChimeraAttack_Jump)->check_start_conditions();
}

TEMPLATE_SPECIALIZATION
bool CStateChimeraAttackAbstract::check_control_start_conditions(ControlCom::EControlType type)
{
	if ((type == ControlCom::eControlJump) && (current_substate != eStateChimeraAttack_Jump))	return false;
	return						inherited::check_control_start_conditions(type);
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateChimeraAttackAbstract
