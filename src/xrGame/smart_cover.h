#pragma once

#include "../Include/xrRender/animation_motion.h"

class CCoverPoint;
class CWeapon;
class IKinematicsAnimated;

// A fight from a cover that nobody has marked on the level : the poses are read from misc\smart_covers.ltx,
// the walls where they fit are found by rays.

namespace smart_cover {

// a pose and the wall that it needs
struct description {
	xr_map<shared_str, shared_str>	m_motion_names;	// by the actions
	u32					m_animation_slot;	// of the weapons that it is made for
	xr_vector<float>	m_closed;	// the heights where the wall must be
	xr_vector<float>	m_open;		// the heights where a bullet must fly
	float				m_distance;	// from the wall to him
	float				m_hidden;	// the head while he hides, metres to the right of the one who looks at the enemy
	float				m_leaned;	// and when he fires
	float				m_step;		// so far to the right he goes himself to fire, 0 if the animations lean him out
	Fvector				m_throw_point;	// his left hand when a grenade leaves it : to the right, over the floor, to the enemy
	Fvector2			m_blind_point;	// the barrel when he fires blindly : to the right, over the floor
	float				m_entry;	// so far forward he goes while he lies down, 0 if he need not
	bool				m_crouch;
	bool				m_facing;	// he is turned to the wall, not with his back to it
	bool				m_heavy;	// a machine gun can be held so, its barrel rests on something

						description	(CInifile& config, LPCSTR id, u32 animation_slot);

	// attack_in of norm_cover_2_left is norm_cover_2_left_attack_in_0 if the config does not name another one,
	// a pose may have no animation for a transition
	MotionID			motion		(IKinematicsAnimated& animated, LPCSTR action) const;
	shared_str			motion_name	(LPCSTR action) const;
	bool				has_step	() const	{ return !fis_zero(m_step); }
	bool				suits		(CWeapon const* weapon) const;
	bool				has_wall	() const	{ return !m_closed.empty(); }	// without it he lies in the open

	// The animations "in" and "jump" carry him, somebody else has to do it instead of them. They are changed for that, so ask before they are played.
	float				way_length	(IKinematicsAnimated& animated, LPCSTR action) const;
	// how much of the way he has passed at this part of the animation, both from 0 to 1
	float				way_part	(IKinematicsAnimated& animated, LPCSTR action, float time_part) const;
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
	description const*	m_description	= 0;	// 0 : no pose fits, he can only hide at the position
	Fvector				m_position;
	Fvector				m_direction;			// through the wall
	u32					m_exposed_count	= 0;	// how many enemies saw the hidden one when the place was chosen

	Fvector				body_direction	() const;	// where the one who hides here is turned
	Fvector				fire_position	() const;	// where he stands when he fires
	Fvector				throw_position	() const;	// where a grenade flies from
	Fvector				entry_position	() const;	// from where he takes the pose
	Fvector				point		(float offset, float height) const;
	bool				in_fov		(Fvector const& position) const;

	// is there nothing before the barrel when he leans out to fire at the position
	bool				can_fire		(Fvector const& position, CObject* object) const;

	// will the enemy be seen from here when he comes from the position : the way may begin behind a house, there is some free space before the barrel
	bool				can_watch		(Fvector const& position, CObject* object) const;

	// the same for the one who does not lean out and lifts only the weapon
	bool				can_fire_blindly	(Fvector const& position, CObject* object) const;

	// is the one who hides here seen from the position
	bool				exposed			(Fvector const& position, CObject* object) const;
	u32					exposed_count	(xr_vector<Fvector> const& enemy_positions, CObject* object) const;
};

// The object is always the one who takes cover, the rays go through him.
// Enemy positions are all the enemies that he knows, the one he fights with is among them.

// looks for a loophole within a step or two of the position, fire goes to the enemy position from the weapon
loophole				best_loophole	(Fvector const& position, Fvector const& enemy_position, xr_vector<Fvector> const& enemy_positions, CWeapon const* weapon, CObject* object);

// is there a wall on the side of the enemy, no pose at a wall fits without it; one ray, best_loophole needs many
bool					has_wall		(Fvector const& position, Fvector const& enemy_position, CObject* object);

// a level floor where he can lie and fire at an enemy who is far, he lies down from the position; without a pose if there is none
loophole				lying_loophole	(Fvector const& position, Fvector const& enemy_position, xr_vector<Fvector> const& enemy_positions, CWeapon const* weapon, CObject* object);

// the place without a pose
loophole				blind_loophole	(Fvector const& position, xr_vector<Fvector> const& enemy_positions, CObject* object);

// is there nothing before the barrel of the one who crouches there
bool					can_fire_crouched	(Fvector const& position, Fvector const& enemy_position, CObject* object);

// which part of the sight comes to the one who crouches or lies there through the leaves before him, 1 if there are none
float					leaves_factor	(loophole const& place, Fvector const& enemy_position);

// how much light there is, measured as the luminocity of an object is
float					luminocity		(Fvector const& position, CObject* object);
float					sky_luminocity	(Fvector const& position, CObject* object);		// the same without lamps and torches

// how wide the one who lies there sees to both sides of the enemy, from 0 to 1
float					view_part		(loophole const& place, CObject* object);

// which part of the way is under fire, from 0 to 1
float					open_part		(Fvector const& start, Fvector const& finish, xr_vector<Fvector> const& enemy_positions, CObject* object);

// which part of a bullet comes through all that stands on its way : 1 if nothing does, 0 if it is concrete
float					shoot_factor	(Fvector const& start, Fvector const& finish, CObject* object);

// a low wall or a thing to jump over, or the last metres before a cover that he passes with a roll
struct hurdle {
	enum EMotion {
		eMotionJump,
		eMotionRoll,
		eMotionClimb,		// he stays on the top of it
		eMotionJumpDown,	// from there
	};

	EMotion				m_motion;
	description const*	m_description	= 0;	// of the pose that he leaves by the jump, 0 if he runs up to the thing
	Fvector				m_start;		// he runs from there
	Fvector				m_landing;		// on the floor behind it
	Fvector				m_finish;		// a step farther, the next motion begins there
	float				m_start_time;	// of the motion, the farther the wall, the longer he runs up to it
	float				m_finish_time;
	float				m_run_up;		// from the start to the place where he leans on it
	float				m_speed;		// of the run up
	float				m_animation_speed;
	float				m_lift;			// how much higher than in the animation he flies
	bool				m_movable;		// it is no part of the level, the paths do not go round it

	// where he is at this time of the motion
	Fvector				position	(IKinematicsAnimated& animated, float time) const;
	MotionID			motion		(IKinematicsAnimated& animated) const;
	bool				flies		(float time) const;	// or he has the floor under him
};

// is there a hurdle on the straight way to the target and a floor behind it, he may have to run up to it first; the faster he runs, the earlier he jumps and the farther he flies
bool					find_hurdle		(Fvector const& position, Fvector const& target, float speed, CObject* object, hurdle& result);
// the same for the one who stands right before it and jumps at once
bool					find_near_hurdle	(Fvector const& position, Fvector const& direction, float speed, CObject* object, hurdle& result);
// may he roll from the start to the finish
bool					find_roll		(Fvector const& start, Fvector const& finish, float speed, CObject* object, hurdle& result);

// the same for the one who hides behind it in a pose, he need not run up
bool					find_cover_hurdle	(loophole const& place, CObject* object, hurdle& result);
// is there on the straight way, so far at most, a steady thing with a flat top that he can climb and jump down from, and that is higher than so much
bool					find_ledge		(Fvector const& position, Fvector const& direction, float range, float min_height, CObject* object, hurdle& result);
// from the top to the floor, over the place that he has climbed from
bool					find_jump_down	(Fvector const& position, Fvector const& foot, CObject* object, hurdle& result);
// is there room for the jump, the roll or the climb that one of these has found and no fire on the way, and how high he has to fly
bool					fits			(hurdle& result, CObject* object);
// has nobody and nothing come in his way since then
bool					still_fits		(hurdle const& way, float time, CObject* object);

// the covers behind crates, barrels and other things that the level knows nothing about
void					object_covers	(Fvector const& position, float radius, Fvector const& enemy_position, CObject* object, xr_vector<CCoverPoint const*>& result);

// the places behind bushes
void					leaves_covers	(Fvector const& position, float radius, Fvector const& enemy_position, xr_vector<CCoverPoint const*>& result);

} // namespace smart_cover
