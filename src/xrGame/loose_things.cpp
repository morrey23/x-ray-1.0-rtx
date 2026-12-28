#include "stdafx.h"
#include "loose_things.h"
#include "PhysicObject.h"
#include "ExplosiveItem.h"
#include "PHCollisionDamageReceiver.h"
#include "hit_immunity.h"
#include "PHDestroyable.h"
#include "damage_manager.h"
#include "DestroyablePhysicsObject.h"
#include "PhysicsShell.h"
#include "PhysicsCommon.h"
#include "ExtendedGeom.h"
#include "PHObject.h"
#include "../xrEngine/GameMtlLib.h"
#include "entity_alive.h"
#include "Level.h"
#include "thrown_things.h"

static LPCSTR const	s_section			= "loose_things";

static const float	s_min_hit_speed		= 3.f;		// metres in a second
static const float	s_hit_energy		= 2000.f;	// that takes the whole health, a crate of ten kilograms has four hundred
static const float	s_strike_immunity	= .5f;		// of all the crates of the game
static const float	s_body_radius		= .4f;		// of the one whom it hits
static const float	s_body_height		= 1.2f;		// between their centers at most

float loose_things::gravity()
{
	static float const		value		= READ_IF_EXISTS(pSettings, r_float, s_section, "gravity", 11.f);
	return					value;
}

float loose_things::body_gravity()
{
	static float const		value		= READ_IF_EXISTS(pSettings, r_float, s_section, "body_gravity", 13.f);
	return					value;
}

// how hard it is : two hard ones bounce off each other, earth and cloth swallow the blow
static float get_hardness(const SGameMtl* material)
{
	static struct { LPCSTR m_name; float m_value; } const	kinds[] = {
		{ "concrete_box", .4f },	// that is what the game says of its wooden crate
		{ "metal", .7f }, { "barrel", .65f }, { "tin", .7f }, { "glass", .65f }, { "bottle", .65f }, { "tile", .6f }, { "rubber", .8f },
		{ "concrete", .6f }, { "asphalt", .55f }, { "brick", .55f }, { "stone", .55f }, { "wood", .4f }, { "furniture", .4f }, { "shifer", .45f },
		{ "earth", .25f }, { "grass", .2f }, { "gravel", .3f }, { "sand", .15f }, { "dirt", .25f }, { "cloth", .1f }, { "bush", .1f }, { "water", 0.f }, { "creature", .1f }, { "body", .1f }
	};
	static xr_map<const SGameMtl*, float>	known;
	auto const				found		= known.find(material);
	if (found != known.end())
		return				found->second;

	float					result		= .35f;
	for (auto const& kind : kinds)
		if (strstr(*material->m_Name, kind.m_name)) {
			result			= kind.m_value;
			break;
		}
	known[material]			= result;
	return					result;
}

static bool is_character(dGeomID geom)
{
	dxGeomUserData* const	data		= retrieveGeomUserData(geom);
	return					data && data->ph_object && (data->ph_object->CastType() == CPHObject::tpCharacter);
}

static void on_character(const dContact& contact)
{
	static float const		min_fall_speed	= 3.f;
	static float const		min_speed		= 5.f;		// who runs into a crate or shoves it aside sends it slower at his neighbours

	bool const				first			= is_character(contact.geom.g1);
	dGeomID const			geom			= first ? contact.geom.g2 : contact.geom.g1;
	dxGeomUserData* const	data			= retrieveGeomUserData(geom);
	CEntityAlive* const		victim			= smart_cast<CEntityAlive*>(retrieveGeomUserData(first ? contact.geom.g1 : contact.geom.g2)->ph_ref_object);
	if (!victim || !data || !data->ph_ref_object || !dGeomGetBody(geom))
		return;

	// to him, the normal shows into the first one
	Fvector const			velocity		= cast_fv(dBodyGetLinearVel(dGeomGetBody(geom)));
	float const				speed			= velocity.dotproduct(cast_fv(contact.geom.normal))*(first ? 1.f : -1.f);
	if ((speed > min_speed) || ((speed > 0.f) && (velocity.y < -min_fall_speed)))
		Level().thrown_things().Fall(*data->ph_ref_object, *victim, velocity);
}

void loose_things::on_fall(bool&, bool, dContact& contact, SGameMtl*, SGameMtl*)
{
	if (is_character(contact.geom.g1) != is_character(contact.geom.g2))
		on_character		(contact);
}

// for every contact of a loose thing
static void on_contact(bool&, bool, dContact& contact, SGameMtl* first, SGameMtl* second)
{
	static float const		rolling		= READ_IF_EXISTS(pSettings, r_float, s_section, "rolling_friction", .03f);
	static float const		bounce		= READ_IF_EXISTS(pSettings, r_float, s_section, "bounce", 1.f);
	static float const		min_speed	= READ_IF_EXISTS(pSettings, r_float, s_section, "bounce_min_speed", 1.f);
	static float const		max_depth	= READ_IF_EXISTS(pSettings, r_float, s_section, "max_depth", .06f);

	// whoever stands on it or walks into it has rules of his own, but it may come down upon him
	if (is_character(contact.geom.g1) || is_character(contact.geom.g2)) {
		on_character		(contact);
		return;
	}

	contact.geom.depth		= _min(contact.geom.depth, max_depth);
	contact.surface.mode	|= dContactRolling | dContactBounce;
	contact.surface.rho		= rolling;
	contact.surface.bounce	= bounce*get_hardness(first)*get_hardness(second);
	contact.surface.bounce_vel	= min_speed;
}

void loose_things::setup_shell(CPhysicsShell& shell, LPCSTR visual)
{
	static float const		max_spin	= READ_IF_EXISTS(pSettings, r_float, s_section, "max_spin", 30.f);
	// a door and a chain need what holds them back
	if (shell.get_ElementsNumber() != 1)
		return;

	shell.set_DynamicLimits	(default_l_limit, max_spin);
	shell.set_DynamicScales	(1.f, 1.f);
	shell.add_ObjectContactCallback(on_contact);

	if (!pSettings->section_exist("loose_things_mass") || !pSettings->line_exist("loose_things_mass", visual))
		return;

	CPhysicsElement&		element		= *shell.get_ElementByStoreOrder(0);
	dMass&					mass		= *element.getMassTensor();
	dMassAdjust				(&mass, pSettings->r_float("loose_things_mass", visual));
	if (element.get_body())
		dBodySetMass		(element.get_body(), &mass);
}

float loose_things::get_push_speed(LPCSTR who, float mass)
{
	static float const		crate_mass	= 30.f, max_speed = 14.f;
	return					_min(READ_IF_EXISTS(pSettings, r_float, "loose_things_push", who, 0.f)*_sqrt(crate_mass/_max(mass, EPS_L)), max_speed);
}

CExplosiveItem* loose_things::get_explosive(CObject* object)
{
	CExplosiveItem*			thing		= smart_cast<CExplosiveItem*>(object);
	return					thing && !thing->H_Parent() && !thing->getDestroy() && (thing->CurrentParentID() == u16(-1)) && !thing->IsExploding() ? thing : 0;
}

CPhysicsShellHolder* loose_things::get_thing(CObject* object, float max_mass, float min_radius, float max_radius)
{
	CPhysicsShellHolder*	thing		= smart_cast<CPhysicObject*>(object);
	if (!thing)
		thing				= get_explosive(object);
	if (!thing || thing->getDestroy() || !thing->PPhysicsShell())
		return				0;

	CPhysicsShell&			shell		= *thing->PPhysicsShell();
	if (!shell.isActive() || (shell.get_ElementsNumber() != 1) || shell.get_ElementByStoreOrder(0)->isFixed())
		return				0;

	return					(shell.getMass() <= max_mass) && (thing->Radius() >= min_radius) && (thing->Radius() <= max_radius) ? thing : 0;
}

bool loose_things::is_loose(CPhysicsShellHolder* thing)
{
	return					thing && thing->PPhysicsShell() && (thing->PPhysicsShell()->get_ElementsNumber() == 1) && smart_cast<CPhysicObject*>(thing);
}

bool loose_things::touches(const CPhysicsShellHolder& thing, const CEntityAlive& entity)
{
	Fvector					center, entity_center;
	thing.Center			(center);
	entity.Center			(entity_center);
	return					(_abs(center.y - entity_center.y) <= s_body_height) && (center.distance_to_xz(entity_center) <= thing.Radius() + s_body_radius);
}

float loose_things::hit_power(float mass, float speed, float min, float max)
{
	return					speed < s_min_hit_speed ? 0.f : clampr(mass*_sqr(speed)/2.f/s_hit_energy, min, max);
}

float loose_things::break_power(float energy, float mass)
{
	static float const		break_speed	= READ_IF_EXISTS(pSettings, r_float, s_section, "break_speed", 6.5f);
	static float const		min_speed	= READ_IF_EXISTS(pSettings, r_float, s_section, "break_min_speed", 4.5f);
	float const				speed		= _sqrt(2.f*energy/_max(mass, EPS_L));
	return					speed < min_speed ? 0.f : _sqr(speed/break_speed)/s_strike_immunity;
}

CPhysicsShellHolder* loose_things::get_board(CObject* object)
{
	CDestroyablePhysicsObject*	board	= smart_cast<CDestroyablePhysicsObject*>(object);
	if (!board || board->getDestroy() || !board->PPhysicsShell() || !board->PPhysicsShell()->isActive() || !board->ph_destroyable()->CanDestroy())
		return				0;
	return					board->PPhysicsShell()->get_ElementByStoreOrder(0)->isFixed() ? board : 0;
}

float loose_things::get_buoyancy(CPhysicsShellHolder* thing)
{
	static float const		water_density	= 1000.f;	// kilograms in a cubic metre
	static float const		max_value		= 3.f;		// a tin would leap out of the water
	static float const		body_value		= READ_IF_EXISTS(pSettings, r_float, s_section, "body_buoyancy", 1.15f);
	if (!thing || !thing->PPhysicsShell())
		return				0.f;
	if (smart_cast<CEntityAlive*>(thing))
		return				body_value;
	if (!smart_cast<CPhysicObject*>(thing) && !get_explosive(thing))
		return				0.f;

	CPhysicsShell&			shell			= *thing->PPhysicsShell();
	return					_min(water_density*shell.getVolume()/_max(shell.getMass(), EPS_L), max_value);
}

// the materials of the game do not say which of them is a liquid
bool loose_things::is_water(const SGameMtl& material)
{
	static SGameMtl const* const	water		= GMLib.GetMaterialByIdx(GMLib.GetMaterialIdx("materials\\water"));
	return					&material == water;
}

float loose_things::find_water_level(const Fvector& point, float depth)
{
	static float const		max_depth	= 5.f;		// no pond of the game is so deep
	static CDB::COLLIDER	collider;
	for (float const side : { 1.f, -1.f }) {
		collider.ray_options(CDB::OPT_ONLYNEAREST);
		collider.ray_query	(Level().ObjectSpace.GetStaticModel(), point, Fvector().set(0.f, side, 0.f), side > 0.f ? max_depth : depth);
		if (!collider.r_count())
			continue;

		CDB::RESULT const&	hit			= *collider.r_begin();
		return				is_water(*GMLib.GetMaterialByIdx(u16(Level().ObjectSpace.GetStaticTris()[hit.id].material))) ? point.y + side*hit.range : -flt_max;
	}
	return					-flt_max;
}

float loose_things::get_blast_impulse(float impulse, float mass)
{
	static float const		factor		= READ_IF_EXISTS(pSettings, r_float, s_section, "blast_factor", 2.2f);
	static float const		max_speed	= READ_IF_EXISTS(pSettings, r_float, s_section, "max_blast_speed", 14.f);
	return					_min(factor*impulse, max_speed*mass);
}

u32 loose_things::get_parts_time()
{
	static u32 const		value		= 1000*READ_IF_EXISTS(pSettings, r_u32, s_section, "parts_time", 60);
	return					value;
}
