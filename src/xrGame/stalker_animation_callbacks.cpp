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
#include "smart_cover.h"
#include "inventory.h"
#include "weapon.h"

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

static LPCSTR const	s_arm_bones[]		= { "bip01_l_upperarm", "bip01_r_upperarm" };

// both arms go up about the shoulders and carry the weapon
static void	 callback_barrel_lift	(CBoneInstance* bone)
{
	Fvector	const position			= bone->mTransform.c;
	bone->mTransform.mulA_43		(*static_cast<Fmatrix const*>( bone->callback_param() ));
	bone->mTransform.c				= position;
}

// He does not push the barrel into a wall or a crate, he raises it. He can not fire there anyway
void CStalkerAnimationManager::update_barrel_lift	()
{
	static float const				s_lift = 50.f*PI/180.f, s_speed = 1.5f;		// radians, in a second
	static float const				s_length = .95f, s_near_length = .65f;		// from the shoulder to the muzzle and a little farther, half of the way up is enough there
	static u32 const				s_hold_time = 700;							// so long he keeps it up when the wall is behind him : he runs past many edges
	static float const				s_height = .15f;							// of the eyes over the shoulders
	static float const				s_max_shoot_factor = .5f;					// leaves and grass are no wall

	float							target = 0.f;
	CWeapon* const					weapon = smart_cast<CWeapon*>(object().inventory().ActiveItem());
	bool const						holds = weapon && !object().CObjectHandler::weapon_strapped(weapon) && (weapon->GetState() != CWeapon::eReload) && !hand_usage();
	Fvector const					direction = Fvector().setHP(-object().movement().m_head.current.yaw,-object().movement().m_head.current.pitch);
	if (holds && !m_global.animation() && m_script_animations.empty() && (object().movement().mental_state() != MonsterSpace::eMentalStateFree)) {
		Fvector						start = object().eye_matrix.c;
		start.y						-= s_height;
		auto						closed = [&](float length) { return smart_cover::shoot_factor(start,Fvector().mad(start,direction,length),&object()) < s_max_shoot_factor; };
		if (closed(s_length)) {
			target					= closed(s_near_length) ? s_lift : .5f*s_lift;
			m_barrel_wall_time		= Device.dwTimeGlobal;
		}
		else if (m_barrel_wall_time && (Device.dwTimeGlobal < m_barrel_wall_time + s_hold_time))
			target					= m_barrel_lift;
	}
	if (target == m_barrel_lift)
		return;

	if (fis_zero(m_barrel_lift)) Msg("PROBE_BARREL %s raises the barrel at a wall, in %s",*object().cName(),*weapon->cNameSect()); // PROBE
	float const						step = s_speed*Device.fTimeDelta;
	m_barrel_lift					+= clampr(target - m_barrel_lift,-step,step);

	Fmatrix							world;
	world.invert					(object().XFORM());
	Fvector							forward;
	world.transform_dir				(forward,direction);
	m_barrel_rotation.rotation		(Fvector().crossproduct(forward,Fvector().set(0.f,1.f,0.f)).normalize_safe(),m_barrel_lift);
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

	for (LPCSTR name : s_arm_bones) {
		u16 const					arm_bone = kinematics->LL_BoneID(name);
		if (arm_bone != BI_NONE)
			kinematics->LL_GetBoneInstance	(arm_bone).set_callback(bctCustom, &callback_barrel_lift, &m_barrel_rotation);
	}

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

	for (LPCSTR name : s_arm_bones) {
		u16 const					arm_bone = kinematics->LL_BoneID(name);
		if (arm_bone != BI_NONE)
			kinematics->LL_GetBoneInstance	(arm_bone).set_callback(bctCustom,0,0);
	}
}
