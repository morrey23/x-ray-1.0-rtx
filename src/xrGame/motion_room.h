#pragma once

#include "../Include/xrRender/animation_motion.h"
#include <functional>

class CObject;

// How much room a motion of the whole body takes and whether there is so much. The bones of a motion are laid out once for a model,
// the triangles round the one who plays it are taken once for a question, the rest is arithmetic : a turn or another motion costs no more rays.

namespace motion_room {

// a part of the body, in the frame of the object
struct capsule {
	Fvector				m_start;
	Fvector				m_finish;
	float				m_radius;
};

struct moment {
	float				m_time;			// of the motion
	xr_vector<capsule>	m_body;
	capsule				m_weapon;		// in both hands, without a radius if they do not hold it together
	xr_vector<Fvector>	m_supports;		// he stands or lies on the floor there
};

struct shape {
	xr_vector<moment>	m_moments;
	float				m_length;		// of the motion, in seconds
	float				m_radius;		// from the object to the farthest part of him, along the floor
	float				m_bottom;
	float				m_top;
};

shape const&			get_shape		(CObject& object, MotionID motion);
// how far a motion of the legs that walks on the spot would carry him, metres in a second, in the frame of the object
Fvector const&			get_step		(CObject& object, MotionID motion);
// of the first frame of a motion, in the frame of the object
void					get_bones		(CObject& object, MotionID motion, xr_vector<Fmatrix>& result);

typedef std::function<Fvector (float)>	way;	// where the object is at the time of the motion

// what he wants to play and what he may do if there is no room for it
struct request {
	CObject*			m_object;
	CObject const*		m_ignore_object	= 0;	// whom he strikes or helps
	Fvector				m_position;
	Fvector				m_direction;			// of the object, along the floor
	xr_vector<MotionID>	m_motions;				// the best one is the first
	float				m_start_time	= 0.f;	// of the motion
	float				m_finish_time	= flt_max;
	xr_vector<way>		m_ways;					// if the object is led, the best one is the first, otherwise it stays
	float				m_max_turn		= 0.f;
	float				m_min_time		= flt_max;	// a part of the motion is enough
	float				m_max_depth		= 0.f;	// he touches things
	float				m_max_floor_difference	= .3f;	// of what he stands or lies on, 0 if it does not matter
	bool				m_weapon		= false;	// it is in his hands
};

struct place {
	MotionID			m_motion;
	u32					m_way;
	Fvector				m_direction;
	float				m_free_time;			// of the motion, till he meets something
};

// the first of : the motion as it is, another way, another motion, a turn, the longest part of one
bool					find_place		(request const& wish, place& result);

} // namespace motion_room
