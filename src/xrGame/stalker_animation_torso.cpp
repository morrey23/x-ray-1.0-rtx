////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_torso_animation.cpp
//	Created 	: 19.11.2004
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Torso animations for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "inventory.h"
#include "weapon.h"
#include "missile.h"
#include "clsid_game.h"
#include "object_handler_space.h"
#include "object_handler_planner.h"
#include "stalker_movement_manager.h"
#include "entitycondition.h"
#include "stalker_animation_data.h"
#include "stalker_animation_manager_impl.h"
#include "agent_manager.h"
#include "agent_plan_manager.h"

const u32	need_look_back_time_interval = 2000;

// 0 - the gun is at his eye, 1 - at his hip, some weapons have only the first one; the animations of the run are from the hip themselves
static u32 get_aim_index(const CAI_Stalker &stalker, const CAniVector &animation)
{
	return							((stalker.hip_fire_mode() && (animation.A.size() > 1)) ? 1 : 0);
}

MotionID CStalkerAnimationManager::aim_animation(const u32 &slot, const xr_vector<CAniVector> &animation, const u32 &index) const
{
	if (!m_special_danger_move)
		return						(animation[6].A[index]);

	if (slot != 2)
		return						(animation[6].A[index]);

	if (animation[6].A.size() < 7) {
		Msg(
			"! cannot find special danger animations for object with visual %s",
			object().cNameVisual().c_str()
			);
		return						(animation[6].A[index]);
	}

	switch (index) {
	case 0: return			(animation[6].A[4]);
	case 1: return			(animation[6].A[1]);
	case 2: return			(animation[6].A[5]);
	case 3: return			(animation[6].A[6]);
	default: NODEFAULT;
	}

#ifdef DEBUG
	return							(MotionID());
#endif // DEBUG
}

// he carries it before his chest in a sprint
MotionID CStalkerAnimationManager::run_animation(const u32 &slot, const xr_vector<CAniVector> &animation) const
{
	if ((eMentalStatePanic == object().movement().mental_state()) && !animation[15].A.empty())
		return						(animation[15].A[0]);

	return							(aim_animation(slot, animation, 3));
}

void CStalkerAnimationManager::torso_play_callback(CBlend *blend)
{
	CAI_Stalker						*object = (CAI_Stalker*)blend->CallbackParam;
	VERIFY(object);

	CStalkerAnimationManager		&animation = object->animation();
	CStalkerAnimationPair			&pair = animation.torso();
	pair.on_animation_end();

	if (animation.m_looking_back) {
		animation.m_change_direction_time = Device.dwTimeGlobal + need_look_back_time_interval;
		animation.m_looking_back = 0;
	}
}

MotionID CStalkerAnimationManager::no_object_animation(const EBodyState &body_state) const
{
	const CAI_Stalker				&stalker = object();
	const CStalkerMovementManager	&movement = stalker.movement();
	const xr_vector<CAniVector>		&animation = m_data_storage->m_part_animations.A[body_state].m_torso.A[0].A;

	if (eMentalStateFree == movement.mental_state()) {
		VERIFY3(
			eBodyStateStand == movement.body_state(),
			"Cannot run FREE animations, when body state is not stand!",
			*stalker.cName()
			);

		if (standing())
			return					(animation[9].A[1]);

		return						(animation[7 + movement.movement_type()].A[1]);
	}

	if (standing())
		return						(aim_animation(0, animation, 0));

	if (eMovementTypeWalk == movement.movement_type())
		return						(aim_animation(0, animation, 2));

	VERIFY(eMovementTypeRun == movement.movement_type());
	return							(run_animation(0, animation));
}

MotionID CStalkerAnimationManager::unknown_object_animation(u32 slot, const EBodyState &body_state) const
{
	// animation shortcuts
	typedef CStalkerAnimationState	STATE;
	const xr_vector<STATE>			&part_animations = m_data_storage->m_part_animations.A;
	const xr_vector<CAniVector>		&animation = part_animations[body_state].m_torso.A[slot].A;
	const xr_vector<CAniVector>		&animation_stand = part_animations[eBodyStateStand].m_torso.A[slot].A;

	// stalker shortcuts
	const CAI_Stalker				&stalker = object();
	const CStalkerMovementManager	&movement = stalker.movement();
	u32								id = stalker.CObjectHandler::planner().current_action_state_id();

	switch (id) {
	case ObjectHandlerSpace::eWorldOperatorFire1:
	case ObjectHandlerSpace::eWorldOperatorFire2:
	case ObjectHandlerSpace::eWorldOperatorAim1:
	case ObjectHandlerSpace::eWorldOperatorAim2:
	case ObjectHandlerSpace::eWorldOperatorAimingReady1:
	case ObjectHandlerSpace::eWorldOperatorAimingReady2:
	case ObjectHandlerSpace::eWorldOperatorQueueWait1:
	case ObjectHandlerSpace::eWorldOperatorQueueWait2:	{
		if (standing())
			return				(aim_animation(slot, animation, get_aim_index(stalker, animation[6])));

		if (eMovementTypeWalk == movement.movement_type()) {
			if ((body_state == eBodyStateStand) && (slot == 2) && need_look_back())
				return			(animation[13 + m_looking_back - 1].A[1]);
			else
				return			(aim_animation(slot, animation, get_aim_index(stalker, animation[6])));
		}

		if ((body_state == eBodyStateStand) && (slot == 2) && need_look_back())
			return				(animation[13 + m_looking_back - 1].A[0]);

		VERIFY(eMovementTypeRun == movement.movement_type());
		return					(run_animation(slot, animation));
	}

	case ObjectHandlerSpace::eWorldOperatorStrapping:
		return					(animation_stand[11].A[0]);
	case ObjectHandlerSpace::eWorldOperatorUnstrapping:
		return					(animation_stand[12].A[0]);
	case ObjectHandlerSpace::eWorldOperatorStrapping2Idle:
		return					(animation_stand[11].A[1]);
	case ObjectHandlerSpace::eWorldOperatorUnstrapping2Idle:
		return					(animation_stand[12].A[1]);
	}

	if (eMentalStateFree == movement.mental_state()) {
		VERIFY3(
			eBodyStateStand == movement.body_state(),
			"Cannot run FREE animation when body state is not stand!",
			*object().cName()
			);

		if (standing())
			return					(animation[9].A[1]);

		return						(animation[7 + movement.movement_type()].A[1]);
	}

	if (standing())
		return						(aim_animation(slot, animation, 0));

	if (eMovementTypeWalk == movement.movement_type())
		return						(aim_animation(slot, animation, 2));

	VERIFY(eMovementTypeRun == movement.movement_type());
	return							(run_animation(slot, animation));
}

MotionID CStalkerAnimationManager::weapon_animation(u32 slot, const EBodyState &body_state)
{
	const xr_vector<CAniVector>		&animation = m_data_storage->m_part_animations.A[body_state].m_torso.A[slot].A;

	switch (m_weapon->GetState()) {
	case CWeapon::eReload: {
		switch (m_weapon->GetReloadState()){
		case CWeapon::eSubstateReloadBegin:
			return			(animation[4].A[0]);
		case CWeapon::eSubstateReloadInProcess:
			return			(animation[4].A[1]);
		case CWeapon::eSubstateReloadEnd:
			return			(animation[4].A[2]);

		default:			NODEFAULT;
		}
#ifdef DEBUG
		return					(animation[4].A[0]);
#endif
	}
	// he busies himself with the launcher, there is no motion for it
	case CWeapon::eSwitch:
		return					(animation[4].A[0]);
	case CWeapon::eShowing:
		return					(torso().select(animation[0].A));
	case CWeapon::eHiding:
		return					(torso().select(animation[3].A));
	case CWeapon::eHidden:
		return					(no_object_animation(body_state));
	case CWeapon::eFire:
	case CWeapon::eFire2: {
		CAI_Stalker				&stalker = object();
		CStalkerMovementManager	&movement = stalker.movement();
		if (standing())
			return				(animation[1].A[get_aim_index(stalker, animation[1])]);

		if (eMovementTypeWalk == movement.movement_type()) {
			if ((body_state == eBodyStateStand) && (slot == 2) && need_look_back())
				return			(animation[13 + m_looking_back - 1].A[1/**1/**/]);
			else
				return			(animation[1].A[get_aim_index(stalker, animation[1])/**2/**/]);
		}

		if ((body_state == eBodyStateStand) && (slot == 2) && need_look_back())
			return				(animation[13 + m_looking_back - 1].A[0]);

		VERIFY(eMovementTypeRun == movement.movement_type());
		return					(animation[1].A[3]);
	}
	}

	return							(unknown_object_animation(slot, body_state));
}

MotionID CStalkerAnimationManager::missile_animation(u32 slot, const EBodyState &body_state)
{
	VERIFY(m_missile);

	//	if (body_state == eBodyStateCrouch)
	//		slot						= 0;

	const xr_vector<CAniVector>		&animation = m_data_storage->m_part_animations.A[body_state].m_torso.A[slot].A;
	//	const xr_vector<CAniVector>		&animation = m_data_storage->m_part_animations.A[eBodyStateStand].m_torso.A[slot].A;

	switch (m_missile->GetState())
	{
	case CMissile::eShowing: {
#ifdef DEBUG
		if (animation[0].A.empty()) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(torso().select(animation[0].A));
	}
	case CMissile::eHiding: {
#ifdef DEBUG
		if (animation[3].A.empty()) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(torso().select(animation[3].A));
	}
	case CMissile::eThrowStart: {
		//			Msg						("CMissile::eThrowStart");
#ifdef DEBUG
		if (animation[1].A.empty()) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(animation[1].A[0]);
	}
	case CMissile::eReady: {
		//			Msg						("CMissile::eReady");
#ifdef DEBUG
		if (animation[1].A.size() < 2) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(animation[1].A[1]);
	}
	case CMissile::eThrow: {
		//			Msg						("CMissile::eThrow");
#ifdef DEBUG
		if (animation[1].A.size() < 3) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(animation[1].A[2]);
	}
	case CMissile::eThrowEnd: {
#ifdef DEBUG
		if (animation[6].A.empty()) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		//			Msg						("CMissile::eThrowEnd");
		return					(animation[6].A[0]);
	}
	case CMissile::eBore: {
#ifdef DEBUG
		if (animation[1].A.size() < 2) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(animation[1].A[1]);
	}
	case CMissile::eHidden: {
#ifdef DEBUG
		if (animation[6].A.empty()) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(animation[6].A[0]);
	}
	case CMissile::eIdle:
	default: {
		CAI_Stalker				&stalker = object();
		CStalkerMovementManager	&movement = stalker.movement();
		if (standing()) {
#ifdef DEBUG
			if (animation[6].A.empty()) {
				Msg("! visual %s", object().cNameVisual().c_str());
			}
#endif // #ifdef DEBUG
			return				(animation[6].A[0]);
		}

		if (eMovementTypeWalk == movement.movement_type()) {
#ifdef DEBUG
			if (animation[6].A.size() < 3) {
				Msg("! visual %s", object().cNameVisual().c_str());
			}
#endif // #ifdef DEBUG
			return				(animation[6].A[2]);
		}

#ifdef DEBUG
		if (animation[6].A.size() < 4) {
			Msg("! visual %s", object().cNameVisual().c_str());
		}
#endif // #ifdef DEBUG
		return					(run_animation(slot, animation));
	}
	}
}

// the weapon stays in the right hand, every kind of it has motions of its own
MotionID CStalkerAnimationManager::assign_sign_animation()
{
	static LPCSTR const				names[] = { "", "norm_alert_command_0", "uhodi_%d_0", "gop_stop_%d_0", "norm_torso_%d_hello_0", "cr_raciya_%d_talk_0" };

	CAgentPlanManager::ESign const	sign = object().agent_manager().plan().sign(&object());
	if (sign == CAgentPlanManager::eSignNone)
		return						(MotionID());

	fill_object_info();

	string64						name;
	sprintf_s(name, names[sign], object_slot());
	return							(m_skeleton_animated->ID_Cycle_Safe(name));
}

// He stops for a moment, starts again, looks where he goes : the gun would jump from his eye to his hip and to his chest and back within some frames.
// What he has not wanted for a quarter of a second he has only thought of. Shots, reloading and all the rest come at once
MotionID CStalkerAnimationManager::steady_torso_animation(const MotionID &wanted)
{
	static const u32				s_time = 250;

	if (m_wanted_torso != wanted) {
		m_wanted_torso				= wanted;
		m_wanted_torso_time			= Device.dwTimeGlobal;
	}

	const MotionID					&held = torso().animation();
	if ((held == wanted) || (Device.dwTimeGlobal >= m_wanted_torso_time + s_time))
		return						(wanted);

	const xr_vector<MotionID>		&poses = m_data_storage->m_part_animations.A[body_state()].m_torso.A[free_hands() ? 0 : object_slot()].A[6].A;
	bool const						both = (std::find(poses.begin(), poses.end(), held) != poses.end()) && (std::find(poses.begin(), poses.end(), wanted) != poses.end());
	return							(both ? held : wanted);
}

MotionID CStalkerAnimationManager::assign_torso_animation()
{
	EBodyState						body_state = this->body_state();

	if (free_hands())
		return						(no_object_animation(body_state));

	if (m_weapon)
		return						(weapon_animation(object_slot(), body_state));

	if (m_missile)
		return						(missile_animation(object_slot(), body_state));

	return							(unknown_object_animation(object_slot(), body_state));
}
