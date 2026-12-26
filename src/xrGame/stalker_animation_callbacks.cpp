////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_callbacks.cpp
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation manager : bone callbacks
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "sight_manager.h"
#include "stalker_movement_manager.h"
#include "game_object_space.h"
#include "effectorshot.h"

typedef CStalkerAnimationManager::callback_params	callback_params;

static void	 callback_rotation		(CBoneInstance* bone)
{
	R_ASSERT						( _valid( bone->mTransform ) );
	callback_params*				parameter = static_cast<callback_params*>( bone->callback_param() );
	VERIFY							(parameter);
	VERIFY							(parameter->m_rotation);
	VERIFY							(parameter->m_object);

	CAI_Stalker const*				object = parameter->m_object;

	Fvector	position				= bone->mTransform.c;
	R_ASSERT						( _valid( *parameter->m_rotation ) );
	bone->mTransform.mulA_43		(*parameter->m_rotation);
	CWeaponShotEffector&			effector = object->weapon_shot_effector();
	if (!effector.IsActive()) {
		bone->mTransform.c			= position;
		R_ASSERT					( _valid( bone->mTransform ) );
		return;
	}

	Fvector							angles;
	effector.GetDeltaAngle			(angles);
	angles.x						= angle_normalize_signed(angles.x);
	angles.y						= angle_normalize_signed(angles.y);
	angles.z						= angle_normalize_signed(angles.z);

//	if (object->movement().current_params().cover())
//		angles.mul					(0.f);
//	else
		angles.mul					(.1f);

	Fmatrix							effector_transform;
	effector_transform.setXYZ		(angles);
	R_ASSERT						( _valid( effector_transform ) );
	bone->mTransform.mulA_43		(effector_transform);
	bone->mTransform.c				= position;
	R_ASSERT						( _valid( bone->mTransform ) );
}

void CStalkerAnimationManager::assign_bone_callbacks	()
{
	IKinematics						*kinematics = smart_cast<IKinematics*>(m_visual);
	VERIFY							(kinematics);

#ifdef DEBUG
	m_head_params.invalidate		();
	m_shoulder_params.invalidate	();
	m_spine_params.invalidate		();
#endif // #ifdef DEBUG

	LPCSTR							section = *object().cNameSect();

	m_head_params.m_rotation		= &object().sight().current_head_rotation();
	m_head_params.m_object			= &object();

	int								head_bone = kinematics->LL_BoneID(pSettings->r_string(section,"bone_head"));
	kinematics->LL_GetBoneInstance	( u16(head_bone)).set_callback( bctCustom, &callback_rotation, &m_head_params);

	m_shoulder_params.m_rotation	= &object().sight().current_shoulder_rotation();
	m_shoulder_params.m_object		= &object();

	int								shoulder_bone = kinematics->LL_BoneID(pSettings->r_string(section,"bone_shoulder"));
	kinematics->LL_GetBoneInstance	(u16(shoulder_bone)).set_callback( bctCustom, &callback_rotation, &m_shoulder_params);

	m_spine_params.m_rotation		= &object().sight().current_spine_rotation();
	m_spine_params.m_object			= &object();

	int								spine_bone = kinematics->LL_BoneID(pSettings->r_string(section,"bone_spin"));
	kinematics->LL_GetBoneInstance	( u16(spine_bone) ).set_callback( bctCustom, &callback_rotation, &m_spine_params);
	
//	remove_bone_callbacks	();
}

void CStalkerAnimationManager::remove_bone_callbacks	()
{
	IKinematics						*kinematics = smart_cast<IKinematics*>(m_visual);
	VERIFY							(kinematics);

#ifdef DEBUG
	m_head_params.invalidate		();
	m_shoulder_params.invalidate	();
	m_spine_params.invalidate		();
#endif // #ifdef DEBUG

	LPCSTR							section = *object().cNameSect();
	
	int								head_bone = kinematics->LL_BoneID(pSettings->r_string(section,"bone_head"));
	kinematics->LL_GetBoneInstance	(u16(head_bone)).set_callback(bctCustom,0,0);

	int								shoulder_bone = kinematics->LL_BoneID(pSettings->r_string(section,"bone_shoulder"));
	kinematics->LL_GetBoneInstance	(u16(shoulder_bone)).set_callback(bctCustom,0,0);

	int								spin_bone = kinematics->LL_BoneID(pSettings->r_string(section,"bone_spin"));
	kinematics->LL_GetBoneInstance	(u16(spin_bone)).set_callback(bctCustom,0,0);
}
