////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_legs.cpp
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation manager : legs animations
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "sight_manager.h"
#include "stalker_movement_manager.h"
#include "stalker_animation_data.h"

#include "weapon.h"
#include "missile.h"
#include "inventory.h"
#include "stalker_animation_manager_impl.h"
#include "motion_room.h"
#include "../xrEngine/motion.h"

const float right_forward_angle			= PI_DIV_4;
const float left_forward_angle			= PI_DIV_4;
const float direction_hysteresis		= PI_DIV_6*.5f;		// at an angle between two directions he does not hesitate
//const float standing_turn_angle			= PI_DIV_6;
const float epsilon						= EPS_L;

const u32	direction_switch_interval 	= 200;		// it was 500, and the body followed the path there and back

const u32	need_look_back_time_delay	= 1500;		// a few steps back need no look over the shoulder

const float direction_angles[]			= {
	0.f,		//	eMovementDirectionForward
	PI,			//	eMovementDirectionBackward
	PI_DIV_2,	//	eMovementDirectionLeft
	-PI_DIV_2	//	eMovementDirectionRight
};

// of the body or the head from the direction in which the legs would go straight
static float direction_difference							(float offset, EMovementDirection direction)
{
	return						(angle_difference(offset,direction_angles[direction]));
}

void CStalkerAnimationManager::legs_play_callback			(CBlend *blend)
{
	CAI_Stalker					*object = (CAI_Stalker*)blend->CallbackParam;
	VERIFY						(object);

	CStalkerAnimationPair		&pair = object->animation().legs();
	pair.on_animation_end		();
}

IC	float CStalkerAnimationManager::legs_switch_factor		() const
{
	if	(
			(m_target_direction == eMovementDirectionForward) &&
			(m_current_direction == eMovementDirectionBackward)
		)
		return					(0.f);

	if	(
			(m_target_direction == eMovementDirectionBackward) &&
			(m_current_direction == eMovementDirectionForward)
		)
		return					(0.f);

	if	(
			(m_target_direction == eMovementDirectionLeft) &&
			(m_current_direction == eMovementDirectionRight)
		)
		return					(0.f);

	if	(
			(m_target_direction == eMovementDirectionRight) &&
			(m_current_direction == eMovementDirectionLeft)
		)
		return					(0.f);

	return						(1.f);
}

bool CStalkerAnimationManager::need_look_back				() const
{
	if (eMentalStatePanic == object().movement().mental_state())
		return					(false);

	if (m_looking_back)
		return					(true);

	if (m_previous_speed_direction != eMovementDirectionBackward)
		return					(false);

	if ((m_change_direction_time + need_look_back_time_delay) > Device.dwTimeGlobal)
		return					(false);

	m_looking_back				= ::Random.randI(2) + 1;
	return						(true);
}

void CStalkerAnimationManager::legs_assign_direction		(float switch_factor, const EMovementDirection &direction)
{
	if (m_current_direction == direction) {
		m_direction_start		= Device.dwTimeGlobal;
		return;
	}

	if (m_target_direction != direction) {
		m_direction_start		= Device.dwTimeGlobal;
		m_target_direction		= direction;
		return;
	}

	VERIFY						(m_direction_start <= Device.dwTimeGlobal);
	if ((Device.dwTimeGlobal - m_direction_start) <= (u32)iFloor(switch_factor*direction_switch_interval))
		return;

	m_direction_start			= Device.dwTimeGlobal;
	m_current_direction			= direction;
}

void CStalkerAnimationManager::legs_process_direction		(float yaw)
{
	float						switch_factor = legs_switch_factor();
	CStalkerMovementManager		&movement = object().movement();
	float						head_current = movement.head_orientation().current.yaw;
	float						left = left_angle(yaw,head_current);
	float						test_angle_forward = right_forward_angle;
	float						test_angle_backward = left_forward_angle;
	if (left) {
		test_angle_forward		= left_forward_angle;
		test_angle_backward		= right_forward_angle;
	}
	test_angle_backward			= PI - test_angle_backward;

	float						difference = angle_difference(yaw,head_current);

	if (direction_difference(head_current - yaw,m_current_direction) <= PI_DIV_4 + direction_hysteresis)
		legs_assign_direction			(switch_factor,m_current_direction);
	else if (difference <= test_angle_forward)
		legs_assign_direction			(switch_factor,eMovementDirectionForward);
	else {
		if (difference > test_angle_backward)
			legs_assign_direction		(switch_factor,eMovementDirectionBackward);
		else
			if (left)
				legs_assign_direction	(switch_factor,eMovementDirectionLeft);
			else
				legs_assign_direction	(switch_factor,eMovementDirectionRight);
	}
}

// as fast as the legs step now, from the last motion to this one
float CStalkerAnimationManager::legs_mixed_speed			()
{
	return						(legs().blend() ? (m_target_speed - m_previous_speed)*legs().blend()->blendAmount + m_previous_speed : 0.f);
}

// The way tells its speed at once, but he goes no faster than the legs step. A part of it is needed for the first step
float CStalkerAnimationManager::legs_speed				(float path_speed)
{
	static const float			min_part = .2f;

	// and a motion of the whole body carries him itself
	CBlend const* const			blend = global().blend();
	if (blend && (m_skeleton_animated->LL_GetMotionDef(global().animation())->flags & esmUseFootSteps))
		return					(motion_room::get_step(object(),global().animation()).magnitude()*blend->speed);

	return						(legs().blend() ? _min(path_speed,_max(legs_mixed_speed(),min_part*path_speed)) : path_speed);
}

// how well he steps where he goes, from 0 to 1 : till the body has turned he would glide
float CStalkerAnimationManager::legs_turned_part			()
{
	static const float			free_angle = PI_DIV_8, max_angle = PI_DIV_2;

	float						yaw,pitch;
	if (!object().sight().GetDirectionAngles(yaw,pitch))
		return					(1.f);

	float const					difference = direction_difference(object().movement().body_orientation().current.yaw + yaw,m_previous_speed_direction);
	return						(clampr((max_angle - difference)/(max_angle - free_angle),0.f,1.f));
}

// The feet step where the body moves as it stands now, not as it will when it has turned : the one who aims does not turn it at all
EMovementDirection CStalkerAnimationManager::legs_direction	(float yaw, bool started)
{
	float const					body_offset = object().movement().body_orientation().current.yaw - yaw;
	if (!started && (direction_difference(body_offset,m_previous_speed_direction) <= PI_DIV_4 + direction_hysteresis))
		return					(m_previous_speed_direction);

	for (EMovementDirection direction : { eMovementDirectionForward, eMovementDirectionBackward, eMovementDirectionLeft })
		if (direction_difference(body_offset,direction) <= PI_DIV_4)
			return				(direction);

	return						(eMovementDirectionRight);
}

MotionID CStalkerAnimationManager::legs_move_animation		()
{
	CStalkerMovementManager		&movement = object().movement();

	VERIFY						(
		(movement.body_state() == eBodyStateStand) ||
		(movement.mental_state() != eMentalStateFree)
	);

	// he has been told to go, but there is no way yet
	float						yaw,pitch;
	if (!object().sight().GetDirectionAngles(yaw,pitch))
		return					(legs_no_move_animation());

	yaw							= angle_normalize_signed(-yaw);

	bool const					started = m_no_move_actual;
	m_no_move_actual			= false;

	if (eMentalStateDanger != movement.mental_state()) {
		// there are only motions that go forward, whatever he looks at
		movement.m_body.target.yaw	= yaw;
		m_current_direction		= eMovementDirectionForward;
		m_previous_speed_direction	= eMovementDirectionForward;
		m_target_speed			= movement.speed(eMovementDirectionForward);
		m_last_non_zero_speed	= m_target_speed;

		if (eMentalStatePanic == movement.mental_state())
			return				(m_data_storage->m_part_animations.A[body_state()].m_global.A[23].A[0]);

		return					(
			m_data_storage->m_part_animations.A[
				body_state()
			].m_movement.A[
				movement.movement_type()
			].A[
				eMovementDirectionForward
			].A[
				1
			]
		);
	}

	legs_process_direction		(yaw);

	EMovementDirection const	speed_direction = legs_direction(yaw,started);
	movement.m_body.target.yaw	= yaw + direction_angles[m_current_direction];

	if (m_previous_speed_direction != speed_direction) {
		if (m_change_direction_time < Device.dwTimeGlobal)
			m_change_direction_time	= Device.dwTimeGlobal;

		if (!legs_switch_factor()) {
			m_previous_speed		= 0.f;
			m_target_speed			= 0.f;
		}

		m_previous_speed_direction	= speed_direction;
	}

	m_target_speed				= movement.speed(speed_direction);
	m_last_non_zero_speed		= m_target_speed;

	auto						motion = [&](EBodyState state) {
		return					(m_data_storage->m_part_animations.A[state].m_movement.A[movement.movement_type()].A[speed_direction].A[0]);
	};

	// the steps aside of a wounded man go nearly forward in the library, he takes those of the others and makes them slower
	static const float			max_step_difference = PI_DIV_8;
	MotionID const				result = motion(body_state());
	if ((body_state() == eBodyStateStandDamaged) && (direction_difference(motion_room::get_step(object(),result).getH(),speed_direction) > max_step_difference))
		return					(motion(eBodyStateStand));

	return						(result);
}

MotionID CStalkerAnimationManager::legs_no_move_animation	()
{
	m_previous_speed			= 0.f;
	m_target_speed				= 0.f;

	if (!m_no_move_actual) {
		m_no_move_actual		= true;
		if (m_crouch_state_config == -1)
			m_crouch_state		= ::Random.randI(2);
		else
			m_crouch_state		= m_crouch_state_config;
	}

	m_change_direction_time		= Device.dwTimeGlobal;

	EBodyState					body_state = this->body_state();
	const xr_vector<MotionID>	&animation = m_data_storage->m_part_animations.A[body_state].m_in_place->A;

	CStalkerMovementManager		&movement = object().movement();
	const SBoneRotation			&body_orientation = movement.body_orientation();
	float						current = body_orientation.current.yaw;
	float						target = body_orientation.target.yaw;
	if (angle_difference(target,current) < EPS_L) {

//		float					head_current = movement.head_orientation().current.yaw;
		if ((movement.mental_state() != eMentalStateFree) || !object().sight().turning_in_place()) {
			if (movement.mental_state() == eMentalStateFree)
				return			(animation[1]);

			if (body_state == eBodyStateCrouch)
				return			(animation[m_crouch_state]);

			return				(animation[0]);
		}

		movement.m_body.target.yaw	= movement.head_orientation().target.yaw;
		target						= movement.m_body.target.yaw;
	}

	if (left_angle(current,target)) {
		if (movement.mental_state() == eMentalStateFree)
			return				(animation[4]);

		return					(animation[2]);
	}

	if (movement.mental_state() == eMentalStateFree)
		return					(animation[5]);

	return						(animation[3]);
}

MotionID CStalkerAnimationManager::assign_legs_animation	()
{
	MotionID					result;
	if (standing()) {
		result					= legs_no_move_animation();
		if (!result.valid())
			legs_no_move_animation();
		return					(result);
	}

	result						= legs_move_animation();
	if (!result.valid())
		legs_move_animation();

	return						(result);
}
