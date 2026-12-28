#include "stdafx.h"
#include "hanging_things.h"
#include "PhysicsShell.h"
#include "PHJointDestroyInfo.h"
#include "Hit.h"
#include "../xrEngine/bone.h"
#include "../Include/xrRender/Kinematics.h"

static LPCSTR const	s_section		= "hanging_things";
static const float	s_break_force	= 1.e15f;		// nothing in the game pulls so strongly
static const float	s_min_blast		= .35f;			// a weaker one only swings it

static bool read(LPCSTR visual, string64& fixed, string64& torn)
{
	if (!pSettings->section_exist(s_section) || !pSettings->line_exist(s_section, visual))
		return			false;

	LPCSTR const		line		= pSettings->r_string(s_section, visual);
	_GetItem			(line, 0, fixed);
	_GetItem			(line, 1, torn);
	return				true;
}

LPCSTR hanging_things::get_fixed_bones(LPCSTR visual)
{
	static string64		fixed;
	string64			torn;
	return				read(visual, fixed, torn) ? fixed : 0;
}

void hanging_things::prepare(IKinematics& skeleton, LPCSTR visual)
{
	string64			fixed, torn;
	u16 const			bone		= read(visual, fixed, torn) ? skeleton.LL_BoneID(torn) : BI_NONE;
	if (bone == BI_NONE)
		return;

	SJointIKData&		joint		= skeleton.LL_GetData(bone).IK_data;
	if (joint.ik_flags.test(SJointIKData::flBreakable))
		return;
	joint.ik_flags.set	(SJointIKData::flBreakable, TRUE);
	joint.break_force	= s_break_force;
	joint.break_torque	= s_break_force;
}

void hanging_things::tear(CPhysicsShell& shell, IKinematics& skeleton, LPCSTR visual, const SHit& hit)
{
	string64			fixed, torn;
	u16 const			bone		= read(visual, fixed, torn) ? skeleton.LL_BoneID(torn) : BI_NONE;
	if ((bone == BI_NONE) || !skeleton.LL_GetBoneVisible(bone))
		return;

	bool const			blast		= hit.hit_type == ALife::eHitTypeExplosion;
	if (blast ? (hit.power < s_min_blast) : ((hit.hit_type != ALife::eHitTypeFireWound) && (hit.hit_type != ALife::eHitTypeWound)))
		return;

	// what hangs under the tear is the load
	if (!blast)
		for (u16 i = hit.bone(); i != BI_NONE; i = skeleton.LL_GetData(i).GetParentID())
			if ((i == bone) && (i != hit.bone()))
				return;

	CPhysicsJoint*		joint		= shell.get_Joint(bone);
	if (!joint || !joint->JointDestroyInfo())
		return;
	joint->JointDestroyInfo()->Tear();
	shell.Enable		();
}
