#include "stdafx.h"
#include "thrown_things.h"
#include "loose_things.h"
#include "PhysicsShellHolder.h"
#include "PhysicsShell.h"
#include "Actor.h"
#include "ActorHands.h"
#include "Level.h"
#include "Hit.h"
#include "../Include/xrRender/Kinematics.h"

static const u32	s_flight_time		= 4000;		// it has come down by then
static const float	s_search_radius		= 1.5f;		// round the thing, a man is as large


void CThrownThings::Throw(CPhysicsShellHolder& thing, const Fvector& velocity, const CEntityAlive& thrower)
{
	CPhysicsShell&			shell		= *thing.PPhysicsShell();
	shell.Enable			();
	shell.set_LinearVel		(velocity);

	// somebody has caught it on its way
	u16 const				id			= thing.ID();
	m_things.erase			(std::remove_if(m_things.begin(), m_things.end(), [id](const SThing& other) { return other.m_id == id; }), m_things.end());
	m_things.push_back		({ id, thrower.ID(), velocity.magnitude(), Device.dwTimeGlobal + s_flight_time, {} });
}

void CThrownThings::Update()
{
	for (const SFall& fall : m_falls)
		Update				(fall);
	m_falls.clear			();

	m_things.erase			(std::remove_if(m_things.begin(), m_things.end(), [this](SThing& thing) { return !Update(thing); }), m_things.end());
}

bool CThrownThings::Update(SThing& thing)
{
	CPhysicsShellHolder*	object		= smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(thing.m_id));
	CEntityAlive*			thrower		= smart_cast<CEntityAlive*>(Level().Objects.net_Find(thing.m_thrower_id));
	if (!object || !thrower || (Device.dwTimeGlobal > thing.m_end_time) || !object->PPhysicsShell() || !object->PPhysicsShell()->isActive())
		return				false;

	Fvector					velocity;
	object->PPhysicsShell()->get_LinearVel(velocity);
	Strike					(thing, *object, *thrower, velocity);
	return					true;
}

void CThrownThings::Strike(SThing& thing, CPhysicsShellHolder& object, CEntityAlive& thrower, const Fvector& velocity)
{
	float const				speed		= _max(velocity.magnitude(), thing.m_speed);
	float const				mass		= object.PPhysicsShell()->getMass();
	float const				power		= loose_things::hit_power(mass, speed);
	thing.m_speed			= velocity.magnitude();
	if (fis_zero(power))
		return;

	Fvector					center;
	object.Center			(center);
	xr_vector<CObject*>		objects;
	Level().ObjectSpace.GetNearest(objects, center, object.Radius() + s_search_radius, &thrower);
	for (CObject* other : objects) {
		CEntityAlive*		entity		= smart_cast<CEntityAlive*>(other);
		if (!entity || (entity == &thrower) || !entity->g_Alive() || !loose_things::touches(object, *entity))
			continue;
		if (std::find(thing.m_struck.begin(), thing.m_struck.end(), entity->ID()) != thing.m_struck.end())
			continue;
		if (!smart_cast<const CActor*>(&thrower) && (thrower.tfGetRelationType(entity) == ALife::eRelationTypeFriend))
			continue;

		thing.m_struck.push_back(entity->ID());
		Strike				(object, *entity, thrower, velocity, power);
	}
}

void CThrownThings::Strike(CPhysicsShellHolder& object, CEntityAlive& victim, CEntityAlive& thrower, const Fvector& velocity, float power)
{
	// the bone that is the nearest to it
	IKinematics&			skeleton	= *smart_cast<IKinematics*>(victim.Visual());
	u16						bone		= skeleton.LL_GetBoneRoot();
	float					nearest		= flt_max;
	Fvector					point;
	object.Center			(point);
	Fmatrix().invert		(victim.XFORM()).transform_tiny(point);
	for (u16 i = 0; i < skeleton.LL_BoneCount(); ++i) {
		float const			distance	= skeleton.LL_GetTransform(i).c.distance_to_sqr(point);
		if (skeleton.LL_GetBoneVisible(i) && (distance < nearest)) {
			nearest			= distance;
			bone			= i;
		}
	}

	SHit					hit			(power, Fvector(velocity).normalize_safe(), &thrower, bone, Fvector().set(0.f, 0.f, 0.f), object.PPhysicsShell()->getMass()*velocity.magnitude(), ALife::eHitTypeStrike, 0.f, false);
	hit.whoID				= thrower.ID();
	hit.weaponID			= object.ID();
	victim.Hit				(&hit);
	victim.stun				(1.f, thrower.Position());
}

void CThrownThings::Fall(CPhysicsShellHolder& thing, CEntityAlive& victim, const Fvector& velocity)
{
	u16 const				id			= thing.ID(), victim_id = victim.ID();
	if (std::none_of(m_falls.begin(), m_falls.end(), [&](const SFall& fall) { return (fall.m_id == id) && (fall.m_victim_id == victim_id); }))
		m_falls.push_back	({ id, victim_id, velocity });
}

void CThrownThings::Update(const SFall& fall)
{
	static const float		max_power	= 3.f;		// a block of half a ton leaves no chance, nor does a full barrel from the roof
	static const float		min_power	= .02f;		// chips do no harm, a beast that breaks through boards is covered with them
	CPhysicsShellHolder*	object		= smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(fall.m_id));
	CEntityAlive*			victim		= smart_cast<CEntityAlive*>(Level().Objects.net_Find(fall.m_victim_id));
	if (!object || !victim || !victim->g_Alive() || !object->PPhysicsShell())
		return;

	const CActor*			actor		= smart_cast<const CActor*>(victim);
	if (actor && actor->hands().IsHolding(*object))
		return;

	// somebody has sent it, and he may have had his blow already
	CEntityAlive*			thrower		= 0;
	auto const				thing		= std::find_if(m_things.begin(), m_things.end(), [&](const SThing& other) { return other.m_id == fall.m_id; });
	if (thing != m_things.end()) {
		if ((thing->m_thrower_id == fall.m_victim_id) || (std::find(thing->m_struck.begin(), thing->m_struck.end(), fall.m_victim_id) != thing->m_struck.end()))
			return;
		thing->m_struck.push_back(fall.m_victim_id);
		thrower				= smart_cast<CEntityAlive*>(Level().Objects.net_Find(thing->m_thrower_id));
	}

	float const				power		= loose_things::hit_power(object->PPhysicsShell()->getMass(), fall.m_velocity.magnitude(), 0.f, max_power);
	if (power >= min_power)
		Strike				(*object, *victim, thrower ? *thrower : *victim, fall.m_velocity, power);
}
