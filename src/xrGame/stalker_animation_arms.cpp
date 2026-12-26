////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_arms.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stalker animation manager : a hand is brought to a place, whatever animation is played
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "IKLimbsController.h"
#include "bone_turn.h"
#include "weapon_room.h"
#include "../Include/xrRender/Kinematics.h"

using namespace StalkerSpace;
using namespace bone_turn;

static float const	s_max_stretch		= .999f;		// of the length of the arm
static float const	s_elbow_pull		= .3f;			// of the upper arm : so strong the elbow is drawn to where it hangs by itself
static Fvector const	s_elbow_direction	= { -.7f, .5f, -.4f };	// down, outwards and back, in the frame of the neck
static float const	s_forearm_twist		= .5f;			// of the turn of the hand about the arm, the wrist does the rest

static LPCSTR const	s_arm_bones[2][3]	= {
	{ "bip01_l_upperarm", "bip01_l_forearm", "bip01_l_hand" },
	{ "bip01_r_upperarm", "bip01_r_forearm", "bip01_r_hand" }
};

void CStalkerAnimationManager::init_arms			()
{
	IKinematics						*kinematics = smart_cast<IKinematics*>(m_visual);
	m_neck_bone						= kinematics->LL_BoneID("bip01_neck");
	for (u32 hand = 0; hand < eHandCount; ++hand) {
		arm							&arm = m_arms[hand];
		arm.m_manager				= this;
		arm.m_side					= hand == eHandLeft ? 1.f : -1.f;
		arm.m_weight				= 0.f;
		arm.m_hang					= 1.f;
		arm.m_follows				= false;
		arm.m_shift.set				(0.f,0.f,0.f);
		arm.m_offset.set			(0.f,0.f,0.f);
		arm.m_animation.identity	();
		arm.m_time					= 0;
		arm.m_hand.identity			();

		static BoneCallback const	callbacks[] = { &callback_upper_arm, &callback_forearm, &callback_hand };
		for (u32 i = 0; i < 3; ++i) {
			arm.m_bones[i]			= kinematics->LL_BoneID(s_arm_bones[hand][i]);
			if (arm.m_bones[i] == BI_NONE)
				return;

			if (i)
				arm.m_offsets[i - 1]	= kinematics->LL_GetData(arm.m_bones[i]).bind_transform.c;
		}
		for (u32 i = 0; i < 3; ++i)
			kinematics->LL_GetBoneInstance	(arm.m_bones[i]).set_callback(bctCustom,callbacks[i],&arm);
	}
}

// The hand comes to this place of the world with this turn : the upper arm and the forearm are bent in the drawn frame, the elbow stays where it hangs by
// itself, or where the animation has it if hang is 0. It is said anew in every frame, the weight is the part of the way from the animation. If several want
// it in one frame, the last word belongs to the one with the greater weight; when all are silent the hand goes back to the animation. How far the place is
// out of reach, metres
float CStalkerAnimationManager::reach				(EHand hand, Fmatrix const& place, float weight, float hang)
{
	arm								&arm = m_arms[hand];
	IKinematics						*kinematics = smart_cast<IKinematics*>(m_visual);
	if (arm.m_bones[2] == BI_NONE)
		return						(0.f);

	if ((arm.m_time != Device.dwTimeGlobal) || arm.m_follows || (weight > arm.m_weight)) {
		arm.m_place					= place;
		arm.m_weight				= weight;
		arm.m_hang					= hang;
		arm.m_follows				= false;
		arm.m_time					= Device.dwTimeGlobal;
		kinematics->CalculateBones_Invalidate	();
	}

	Fvector							shoulder;
	object().XFORM().transform_tiny	(shoulder,kinematics->LL_GetTransform(arm.m_bones[0]).c);
	return							(_max(shoulder.distance_to(place.c) - s_max_stretch*(arm.m_offsets[0].magnitude() + arm.m_offsets[1].magnitude()),0.f));
}

float CStalkerAnimationManager::arm::weight			() const
{
	static float const				hold_time = 50.f, fade_time = 200.f;	// bones may be laid out before he has said it in this frame

	return							(m_weight*clampr(1.f - (float(Device.dwTimeGlobal - m_time) - hold_time)/fade_time,0.f,1.f));
}

// before the body is shifted after its feet
Fmatrix CStalkerAnimationManager::arm::place		() const
{
	if (m_follows) {
		Fmatrix						result = m_animation;
		result.c.add				(m_shift);
		return						(result);
	}

	CIKLimbsController				*legs = m_manager->object().character_ik_controller();
	Fmatrix							world, result;
	world.invert					(m_manager->object().XFORM());
	result.mul_43					(world,m_place);
	result.c.y						-= legs ? legs->shift() : 0.f;
	return							(result);
}

// Where the hand would be if nobody pulled it, in these very bones : the forearm and the hand are not laid out yet
void CStalkerAnimationManager::arm::find_animation	(Fmatrix const& upper_arm)
{
	IKinematics						&kinematics = *smart_cast<IKinematics*>(m_manager->m_visual);
	Fmatrix							upper, hand, to_upper;
	kinematics.Bone_GetAnimPos		(upper,m_bones[0],u8(-1),true);
	kinematics.Bone_GetAnimPos		(hand,m_bones[2],u8(-1),true);
	to_upper.invert					(upper);
	m_animation.mul_43				(upper_arm,Fmatrix().mul_43(to_upper,hand));
}

// The aimers lay out bones of their own, see CKinematics::Bone_GetAnimPos, and ask where the animation would look : a hand that is held where it was would
// tell them that they aim already
bool CStalkerAnimationManager::arm::has				(CBoneInstance const* bone, u32 index) const
{
	return							(&smart_cast<IKinematics*>(m_manager->m_visual)->LL_GetBoneInstance(m_bones[index]) == bone);
}

void CStalkerAnimationManager::callback_upper_arm	(CBoneInstance* bone)
{
	arm								&arm = *static_cast<CStalkerAnimationManager::arm*>(bone->callback_param());
	Fmatrix							&transform = bone->mTransform;

	// both arms go up about the shoulders and carry the weapon
	Fvector	const					shoulder = transform.c;
	transform.mulA_43				(arm.m_manager->m_barrel_rotation);
	transform.c						= shoulder;
	if (!arm.has(bone,0))
		return;

	arm.m_offset.set				(0.f,0.f,0.f);
	float const						weight = arm.weight();
	if (fis_zero(weight))
		return;

	if (arm.m_follows)
		arm.find_animation			(transform);

	float const						upper = arm.m_offsets[0].magnitude(), lower = arm.m_offsets[1].magnitude();
	Fvector							way = Fvector().sub(arm.place().c,shoulder);
	float const						distance = way.magnitude();
	if (distance < EPS_L)
		return;

	way.div							(distance);
	float const						length = clampr(distance,_abs(upper - lower) + EPS_L,s_max_stretch*(upper + lower));

	Fvector							elbow;
	transform.transform_dir			(elbow,arm.m_offsets[0]);
	Fvector							side = elbow;
	if (arm.m_manager->m_neck_bone != BI_NONE) {
		Fvector						hangs;
		smart_cast<IKinematics*>(arm.m_manager->m_visual)->LL_GetTransform(arm.m_manager->m_neck_bone).transform_dir	(hangs,Fvector().set(s_elbow_direction.x,arm.m_side*s_elbow_direction.y,s_elbow_direction.z));
		side.mad					(hangs,arm.m_hang*s_elbow_pull*upper);
	}
	side.mad						(way,-side.dotproduct(way)).normalize_safe();

	float const						cosine = clampr((_sqr(upper) + _sqr(length) - _sqr(lower))/(2.f*upper*length),-1.f,1.f);
	Fvector							target = Fvector().mul(way,upper*cosine);
	target.mad						(side,upper*_sqrt(1.f - _sqr(cosine)));
	turn							(transform,elbow,target,weight);
}

void CStalkerAnimationManager::callback_forearm		(CBoneInstance* bone)
{
	arm								&arm = *static_cast<CStalkerAnimationManager::arm*>(bone->callback_param());
	Fmatrix							&transform = bone->mTransform;
	if (arm.has(bone,1)) {
		Fmatrix						parent;
		parent.invert				(smart_cast<IKinematics*>(arm.m_manager->m_visual)->LL_GetTransform(arm.m_bones[0]));
		parent.transform_tiny		(arm.m_offsets[0],transform.c);
	}
	float const						weight = arm.weight();
	if (!arm.has(bone,1) || fis_zero(weight))
		return;

	Fmatrix const					place = arm.place();
	Fvector							wrist, way = Fvector().sub(place.c,transform.c);
	transform.transform_dir			(wrist,arm.m_offsets[1]);
	turn							(transform,wrist,way,weight);

	// the skin of the wrist does not turn alone
	way.normalize_safe				();
	Fmatrix							hand;
	hand.mul_43						(transform,arm.m_hand);
	Fvector							before = Fvector().mad(hand.j,way,-hand.j.dotproduct(way)), after = Fvector().mad(place.j,way,-place.j.dotproduct(way));
	float const						twist = atan2f(Fvector().crossproduct(before,after).dotproduct(way),before.dotproduct(after));
	rotate							(transform,way,s_forearm_twist*weight*twist);
}

void CStalkerAnimationManager::callback_hand		(CBoneInstance* bone)
{
	arm								&arm = *static_cast<CStalkerAnimationManager::arm*>(bone->callback_param());
	Fmatrix							&transform = bone->mTransform;
	if (!arm.has(bone,2))
		return;

	Fmatrix							parent;
	parent.invert					(smart_cast<IKinematics*>(arm.m_manager->m_visual)->LL_GetTransform(arm.m_bones[1]));
	arm.m_hand.mul_43				(parent,transform);
	arm.m_offsets[1]				= arm.m_hand.c;
	float const						weight = arm.weight();
	if (fis_zero(weight))
		return;

	turn							(transform,arm.place(),weight);
	if (arm.m_follows)
		arm.m_offset.sub			(transform.c,arm.m_animation.c);
	if (arm.m_offset.magnitude() > weapon_room::s_max_shift + .01f) Msg("PROBE_HAND %s : a hand is %.2f m from where the animation has it, side %.0f",*arm.m_manager->object().cName(),arm.m_offset.magnitude(),arm.m_side); // PROBE
}
