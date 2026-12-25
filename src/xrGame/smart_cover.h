#pragma once

#include "../Include/xrRender/animation_motion.h"

class CCoverPoint;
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
	u32					m_exposed_count	= 0;	// how many enemies saw the hidden one when the place was chosen

	Fvector				point		(float offset, float height) const;
	bool				in_fov		(Fvector const& position) const;

	// is the one who hides here seen from the position
	bool				exposed			(Fvector const& position, CObject* object) const;
	u32					exposed_count	(xr_vector<Fvector> const& enemy_positions, CObject* object) const;
};

// The object is always the one who takes cover, the rays go through him.
// Enemy positions are all the enemies that he knows, the one he fights with is among them.

// looks for a loophole within a step or two of the position, fire goes to the enemy position
loophole				best_loophole	(Fvector const& position, Fvector const& enemy_position, xr_vector<Fvector> const& enemy_positions, CObject* object);

// which part of the way is under fire, from 0 to 1
float					open_part		(Fvector const& start, Fvector const& finish, xr_vector<Fvector> const& enemy_positions, CObject* object);

// a low wall or a thing to jump over
struct hurdle {
	Fvector				m_start;
	Fvector				m_finish;		// on the floor behind it
	float				m_distance;		// from the start to it
	float				m_height;
};

// is there a hurdle in a few steps on the straight way to the target
bool					find_hurdle		(Fvector const& position, Fvector const& target, CObject* object, hurdle& result);

// the covers behind crates, barrels and other things that the level knows nothing about
void					object_covers	(Fvector const& position, float radius, Fvector const& enemy_position, CObject* object, xr_vector<CCoverPoint const*>& result);

} // namespace smart_cover
