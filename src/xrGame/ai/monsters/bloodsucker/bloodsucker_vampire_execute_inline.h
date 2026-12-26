#pragma once

#include "../../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../actor.h"
#include "../../../inventory_space.h"
#include "../../../../xrEngine/CameraBase.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateBloodsuckerVampireExecuteAbstract CStateBloodsuckerVampireExecute<_Object>

#define VAMPIRE_TIME_HOLD		4000
#define VAMPIRE_HIT_IMPULSE		400.f
#define VAMPIRE_MIN_DIST		0.5f
#define VAMPIRE_MAX_DIST		1.5f
#define VAMPIRE_BLOCKED_SLOTS	(INV_STATE_BLOCK_ALL & ~(1 << KNIFE_SLOT))	// a knife is left to him, see CControlledActor::authorized

void hide_indicators	();
void show_indicators	();

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::initialize()
{
	inherited::initialize					();

	hold_actor				();

	look_head				();

	m_action				= eActionPrepare;
	time_vampire_started	= 0;

	object->set_visibility_state	(CAI_Bloodsucker::full_visibility);		// another visual would break off the animation

	m_effector_activated			= false;
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::execute()
{
	if (!object->CControlledActor::is_turning() && !m_effector_activated) {
		object->ActivateVampireEffector	();
		m_effector_activated			= true;
	}
	
	look_head							();

	switch (m_action) {
		case eActionPrepare:
			execute_vampire_prepare();
			m_action = eActionContinue;
			break;

		case eActionContinue:
			execute_vampire_continue();
			break;

		case eActionFire:
			execute_vampire_hit();
			m_action = eActionWaitTripleEnd;
			break;

		case eActionWaitTripleEnd:
			if (!object->com_man().ta_is_active()) {
				m_action = eActionCompleted; 
			}

		case eActionCompleted:
			break;
	}

	object->set_action			(ACT_STAND_IDLE);
	object->dir().face_target	(object->EnemyMan.get_enemy());
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::finalize()
{
	inherited::finalize();

	release_actor							();
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::critical_finalize()
{
	inherited::critical_finalize();

	// the animation is looped, nobody else will stop it
	if (object->com_man().ta_is_active())
		object->com_man().ta_deactivate			();

	break_off							();
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerVampireExecuteAbstract::check_start_conditions()
{
	const CEntityAlive	*enemy = object->EnemyMan.get_enemy();
	
	// проверить дистанцию
	float dist		= object->MeleeChecker.distance_to_enemy	(enemy);
	if ((dist > VAMPIRE_MAX_DIST) || (dist < VAMPIRE_MIN_DIST))	return false;

	// проверить направление на врага
	if (!object->control().direction().is_face_target(enemy, PI_DIV_6)) return false;

	// without the animation he would just hold the actor
	return (object->control().check_start_conditions(ControlCom::eControlTripleAnimation));
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerVampireExecuteAbstract::check_completion()
{
	return (m_action == eActionCompleted);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::remove_links(CObject *O)
{
	inherited::remove_links	(O);

	// a level is being unloaded, the actor is destroyed first
	if (O == Actor())		break_off();
}

//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::execute_vampire_prepare()
{
	object->com_man().ta_activate		(object->anim_triple_vampire);
	time_vampire_started				= Device.dwTimeGlobal;
	
	object->sound().play(CAI_Bloodsucker::eVampireGrasp);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::execute_vampire_continue()
{
	if (object->Position().distance_to(Actor()->Position()) > 2.f) {
		object->com_man().ta_deactivate();
		object->DeactivateVampireEffector();
		m_action = eActionCompleted;
		return;
	}
	
	object->sound().play(CAI_Bloodsucker::eVampireSucking);

	// проверить на грави удар
	if (time_vampire_started + VAMPIRE_TIME_HOLD < Device.dwTimeGlobal) {
		m_action = eActionFire;
	}
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::execute_vampire_hit()
{
	object->com_man().ta_pointbreak				();
	object->sound().play						(CAI_Bloodsucker::eVampireHit);
	object->SatisfyVampire						();
}

//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::look_head()
{
	IKinematics *pK = smart_cast<IKinematics*>(object->Visual());
	Fmatrix bone_transform;
	bone_transform = pK->LL_GetTransform(pK->LL_BoneID("bip01_head"));	

	Fmatrix global_transform;
	global_transform.mul_43(object->XFORM(),bone_transform);

	object->CControlledActor::look_point	(global_transform.c);
}

// he sees the beast and neither the things in his own hands nor the indicators
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::hold_actor()
{
	object->CControlledActor::install	();
	Actor()->SetWeaponHideState			(VAMPIRE_BLOCKED_SLOTS, true);
	hide_indicators						();
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::release_actor()
{
	if (!object->CControlledActor::is_controlling()) return;

	object->CControlledActor::release	();
	Actor()->SetWeaponHideState			(VAMPIRE_BLOCKED_SLOTS, false);
	show_indicators						();
}

// the hold is broken off, his eyes are free at once too
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireExecuteAbstract::break_off()
{
	if (!object->CControlledActor::is_controlling()) return;

	object->DeactivateVampireEffector	();
	release_actor							();
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateBloodsuckerVampireExecuteAbstract

