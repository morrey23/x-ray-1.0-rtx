#pragma once

class CPhysicsShell;
class CPhysicsShellHolder;
class CEntityAlive;
class CExplosiveItem;
struct SGameMtl;
struct dContact;

// Things of the level that lie loose : crates, barrels, chairs, tins. The player lifts and throws them, people kick them, and they hurt by one and the same rule
namespace loose_things {

// Metres in a second in a second. People leap and grenades fly in a world with twice the real one, a crate falls like a crate : it is the EffectiveGravity of such things
float					gravity			();
float					body_gravity	();		// of the dead

// For a thing in one piece. The engine takes a hundredth of the speed of every body away in every step, a thing that is thrown would fly as in water, and lets it turn hardly more than once in a second
// It rolls to a stop, bounces as its material does, is not shot out of what it has got into, and weighs what is written in [loose_things_mass]
void					setup_shell		(CPhysicsShell& shell, LPCSTR visual);

// it goes off when it is hit, and nobody has done it yet ; 0 if it is something else
CExplosiveItem*			get_explosive	(CObject* object);
// so fast a thing flies that this species or community has shoved, 0 if they do no such thing. If the weight is not said it is that of a crate
float					get_push_speed	(LPCSTR who, float mass = 30.f);
// for every contact of what is heavy and comes down, it strikes whoever it meets
void					on_fall			(bool& do_collide, bool first, dContact& contact, SGameMtl* first_material, SGameMtl* second_material);
// a thing in one piece that nothing holds, 0 if it is too heavy, too large or no such thing
CPhysicsShellHolder*	get_thing		(CObject* object, float max_mass, float min_radius, float max_radius);

bool					is_loose		(CPhysicsShellHolder* thing);		// in one piece

// it is so near to him that it strikes him
bool					touches			(const CPhysicsShellHolder& thing, const CEntityAlive& entity);

// the part of the health that it takes, 0 if it only rolls
float					hit_power		(float mass, float speed, float min = .1f, float max = .4f);

// the part of its own health that a blow takes, by the speed that it has lost : a heavy crate is as brittle as a light one. 0 if it stands it
float					break_power		(float energy, float mass);
// boards that are nailed over a passage, 0 if it is something else or if it does not break
CPhysicsShellHolder*	get_board		(CObject* object);

// so many times more than it weighs water bears it when it is under it whole : more than one floats, 0 if water does not bear such things at all
float					get_buoyancy	(CPhysicsShellHolder* thing);
bool					is_water		(const SGameMtl& material);
// the surface over the point, or not deeper than that under it ; -flt_max if there is no water or something solid is between
float					find_water_level	(const Fvector& point, float depth);
// a blast flings a thing farther than it did, but none faster than max_blast_speed
float					get_blast_impulse	(float impulse, float mass);
// the pieces of a crate lie so long at least, milliseconds
u32						get_parts_time	();

}	// namespace loose_things
