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

const float right_forward_angle			= PI_DIV_4;
const float left_forward_angle			= PI_DIV_4;
const float direction_hysteresis		= PI_DIV_6*.5f;		// at an angle between two directions he does not hesitate
//const float standing_turn_angle			= PI_DIV_6;
const float epsilon						= EPS_L;

const u32	direction_switch_interval 	= 200;		// it was 500, and the body followed the path there and back
const float	min_mixed_part				= .7f;		// of the last change, before the next one

const u32	need_look_back_time_delay	= 0;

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

// how much of the last motion of the legs is in what is seen, from 0 to 1
float CStalkerAnimationManager::legs_mixed_part			()
{
	const CBlend				*blend = legs().blend();
	return						(blend ? blend->blendAmount/blend->blendPower : 1.f);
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

// The feet have to step where the body moves : the legs take a new direction at once and the body turns after them while they are mixed.
// That is no good for more than a quarter of a turn, so between two opposite directions he goes sideways for a moment
EMovementDirection CStalkerAnimationManager::legs_direction	(float yaw, bool started)
{
	if (!started && ((m_previous_speed_direction == m_current_direction) || (legs_mixed_part() < min_mixed_part)))
		return					(m_previous_speed_direction);

	const CStalkerMovementManager	&movement = object().movement();
	float const					body_offset = movement.body_orientation().current.yaw - yaw;
	float const					head_offset = movement.head_orientation().current.yaw - yaw;
	float const					max_difference = PI_DIV_4 + (started ? direction_hysteresis : PI_DIV_2);
	if (direction_difference(body_offset,m_current_direction) <= max_difference)
		return					(m_current_direction);

	EMovementDirection			result = m_current_direction;
	float						best = flt_max;
	for (EMovementDirection direction : { eMovementDirectionForward, eMovementDirectionBackward, eMovementDirectionLeft, eMovementDirectionRight }) {
		float const				value = direction_difference(head_offset,direction);
		if ((value >= best) || (direction_difference(body_offset,direction) > max_difference))
			continue;

		result					= direction;
		best					= value;
	}
	return						(result);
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
		m_start_body_offset		= 0.f;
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
	bool const					changed = started || (m_previous_speed_direction != speed_direction);
	if (changed)
		m_start_body_offset		= angle_normalize_signed(movement.body_orientation().current.yaw - yaw);

	float const					mixed_part = changed ? 0.f : legs_mixed_part();
	movement.m_body.target.yaw	= yaw + m_start_body_offset + mixed_part*angle_normalize_signed(direction_angles[speed_direction] - m_start_body_offset);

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

	return						(
		m_data_storage->m_part_animations.A[
			body_state()
		].m_movement.A[
			movement.movement_type()
		].A[
			speed_direction
		].A[
			0
		]
	);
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
