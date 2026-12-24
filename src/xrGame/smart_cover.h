#pragma once

#include "../Include/xrRender/animation_motion.h"

class IKinematicsAnimated;

// A fight from a cover that nobody has marked on the level : the poses are read from misc\smart_covers.ltx,
// the walls where they fit are found by rays.

namespace smart_cover {

// a pose and the wall that it needs
struct description {
	shared_str			m_id;
	xr_vector<float>	m_closed;	// the heights where the wall must be
	xr_vector<float>	m_open;		// the heights where a bullet must fly
	float				m_hidden;	// the head while he hides, metres to the right of the one who looks at the enemy
	float				m_leaned;	// and when he fires
	bool				m_crouch;

						description	(CInifile& config, LPCSTR id);

	// attack_in of norm_cover_2_left is norm_cover_2_left_attack_in_0
	MotionID			motion		(IKinematicsAnimated& animated, LPCSTR action) const;
	shared_str			motion_name	(LPCSTR action) const;
};

class storage {
	xr_vector<description>	m_descriptions;

						storage		();

public:
	static storage const&	instance	();

	xr_vector<description> const&	descriptions	() const	{ return m_descriptions; }
};

// the place at a wall where a pose fits
struct loophole {
	description const*	m_description	= 0;	// 0 : there is no such place
	Fvector				m_position;
	Fvector				m_direction;			// through the wall, the stalker stands with his back to it

	Fvector				point		(float offset, float height) const;
	bool				in_fov		(Fvector const& position) const;
};

// looks for a loophole within a step or two of the position
loophole				best_loophole	(Fvector const& position, Fvector const& enemy_position, CObject* ignore_object);

} // namespace smart_cover
