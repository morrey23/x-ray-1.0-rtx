////////////////////////////////////////////////////////////////////////////
//	Module 		: dragged_body.h
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : A man on his back who is dragged by the collar
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "ai/stalker/ai_stalker_space.h"
#include "../Include/xrRender/animation_motion.h"
#include <functional>

class CObject;
class CBoneInstance;
class IKinematics;

// He says in every frame where the collar should be, whoever leads him. It comes there like a weight on a spring, the pelvis trails behind it at the length
// of the back and the heels behind the pelvis, all of it on the real floor. The bones are turned to that in the drawn frame, over the motion that he plays
class CDraggedBody {
private:
	struct leg {
		CDraggedBody	*m_body;
		u16				m_bone;				// the thigh
		Fvector			m_way;				// from the hip to the foot, as the motion has it
		float			m_length;			// from the pelvis to the foot : along the way and to the side
		float			m_side;
		float			m_height;			// of the foot over the floor
		Fvector			m_place;			// of the foot, in the frame of the object
	};

private:
	CObject				&m_object;
	IKinematics			&m_skeleton;
	u16					m_pelvis_bone;
	u16					m_neck_bone;
	leg					m_legs[2];
	Fvector				m_rest_pelvis;		// as the motion has it, in the frame of the object
	Fvector				m_rest_back;		// from the pelvis to the collar
	float				m_leg_length;

	Fvector				m_collar;			// in the world
	Fvector				m_velocity;			// of it
	Fvector				m_pelvis;
	Fvector				m_legs_direction;	// from the pelvis to the heels, along the floor
	float				m_floor;			// under the pelvis, smoothed
	float				m_tilt;				// of the floor to his side
	float				m_yaw;				// so far he looks aside from where his feet are
	float				m_pitch;

	float				m_weight;			// the part of the way from the motion
	Fmatrix				m_transform;		// of the object
	Fmatrix				m_pelvis_turn;
	Fmatrix				m_neck_turn;

public:
						CDraggedBody		(CObject *object, MotionID motion);
						~CDraggedBody		();
			void		lead				(const Fvector &collar, float time_delta);
			void		update				(bool led, float time_delta);	// he is taken up or laid down
			float		look				(const Fvector &direction, float time_delta);	// with his head and his arms, over his feet. What is left to the direction
	IC		const Fmatrix	&transform		() const	{ return m_transform; }
	IC		bool		taken				() const	{ return m_weight >= 1.f; }
	IC		const Fvector	&collar			() const	{ return m_collar; }
			Fvector		back_direction		() const;	// from the pelvis to the collar, along the floor
			Fmatrix		grip				(StalkerSpace::EHand hand, const Fvector &shoulder) const;	// for a hand of the one who holds him, see CStalkerAnimationManager::reach
			float		PROBE_depth			() const; // PROBE

private:
			float		floor				(const Fvector &position) const;
			void		update_transform	();
	static	void		callback_pelvis		(CBoneInstance *bone);
	static	void		callback_thigh		(CBoneInstance *bone);
	static	void		callback_neck		(CBoneInstance *bone);
};

// a straight way without steep places and narrow doors : at a corner a body would be caught
bool can_drag_body	(const Fvector &start, u32 start_vertex_id, const Fvector &finish, float width, const std::function<bool (u32)> &accessible);
