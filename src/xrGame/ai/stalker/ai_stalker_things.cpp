////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_things.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Things of the level in a fight for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "ai_stalker.h"
#include "ai_stalker_space.h"
#include "../../ExplosiveItem.h"
#include "../../smart_cover.h"
#include "../../weapon.h"
#include "../../inventory.h"
#include "../../memory_manager.h"
#include "../../memory_space_impl.h"
#include "../../enemy_manager.h"
#include "../../agent_manager.h"
#include "../../agent_plan_manager.h"
#include "../../agent_member_manager.h"
#include "../../agent_location_manager.h"
#include "../../danger_object_location.h"
#include "../../level.h"

using namespace StalkerSpace;

// it goes off when it is hit, and nobody has done it yet
static CExplosiveItem *get_explosive_thing	(CObject *object)
{
	CExplosiveItem						*thing = smart_cast<CExplosiveItem*>(object);
	return								(thing && !thing->H_Parent() && !thing->getDestroy() && (thing->CurrentParentID() == u16(-1)) && !thing->IsExploding() ? thing : 0);
}

// a novice seldom thinks of a thing, a master always, everyone at his own time
bool CAI_Stalker::thinks_of_thing			(const CObject &thing) const
{
	static const u32					period = 8000;

	CRandom								random(s32(u32(ID())*73856093 ^ u32(thing.ID())*19349663 ^ (Device.dwTimeGlobal/period)*83492791));
	return								(random.randF() < _sqr(rank_cover()));
}

// He takes no cover beside it and leaves the one that he has. A novice does not know that it may go off, and for the same thing he never does
void CAI_Stalker::remember_explosive_thing	(const CGameObject &thing) const
{
	static const u32					infinite_interval = 60000000;

	CAgentLocationManager				&location = agent_manager().location();
	CAgentLocationManager::CDangerLocationPtr const	known = location.location(&thing);
	MemorySpace::squad_mask_type const	mask = agent_manager().member().mask(this);
	if (known && known->mask().test(mask))
		return;

	CRandom								random(s32(u32(ID())*19349663 ^ u32(thing.ID())*83492791));
	if (random.randF() >= rank_cover())
		return;

	location.add						(xr_new<CDangerObjectLocation>(&thing,Device.dwTimeGlobal,infinite_interval,CExplosive::GetDangerRadius(*thing.cNameSect()),mask));
	Msg									("PROBE_THING %d rank %d keeps away from %s, %.1f m from him",ID(),Rank(),*thing.cName(),thing.Position().distance_to(Position())); // PROBE
}

// it stands near the enemy, he has a free line to it, and neither he nor a friend is hurt when it goes off
bool CAI_Stalker::can_fire_at_thing			(const CExplosiveItem &thing) const
{
	static const float					near_factor = .7f;			// of the radius
	static const float					chest_height = 1.f;
	static const float					min_shoot_factor = .3f;		// of the blast that comes to the enemy
	static const float					time = 2.f;					// he aims, it burns for a while
	static const float					hit_gap = .3f;				// the ray meets the thing itself before its middle
	static const float					range_factor = 1.5f;		// it is bigger than a man and does not run

	const CEntityAlive					*enemy = memory().enemy().selected();
	MemorySpace::CMemoryInfo			mem_object = enemy ? memory().memory(enemy) : MemorySpace::CMemoryInfo();
	if (!mem_object.m_object)
		return							(false);

	Fvector								center;
	thing.Center						(center);
	float const							radius = CExplosive::GetDangerRadius(*thing.cNameSect());
	Fvector								enemy_chest = mem_object.m_object_params.m_position;
	enemy_chest.y						+= chest_height;
	if ((center.distance_to(enemy_chest) > near_factor*radius) || (smart_cover::shoot_factor(center,enemy_chest,const_cast<CExplosiveItem*>(&thing)) < min_shoot_factor))
		return							(false);

	Fvector								direction = Fvector().sub(center,eye_matrix.c);
	float const							distance = direction.magnitude();
	if (distance > range_factor*range().m_max)
		return							(false);

	collide::rq_result					result;
	bool const							hit = !!Level().ObjectSpace.RayPick(eye_matrix.c,direction.div(distance),distance,collide::rqtBoth,result,const_cast<CAI_Stalker*>(this));
	if (hit && (result.O != &thing) && (result.range < distance - hit_gap))
		return							(false);

	return								(!can_kill_member_by_grenade(center,radius,time));
}

// he fires at it instead of the enemy till it burns, 0 if there is none
const CExplosiveItem *CAI_Stalker::target_thing	()
{
	static const u32					max_fire_time = 3500;
	static const float					search_interval = 700.f;	// of a man of the middle rank
	static const float					search_radius = 8.f;		// round the enemy

	if (Device.dwTimeGlobal < m_thing_end_time) {
		const CExplosiveItem			*thing = get_explosive_thing(Level().Objects.net_Find(m_thing_id));
		if (thing && ready_to_kill() && can_fire_at_thing(*thing))
			return						(thing);

		m_thing_end_time				= 0;
		return							(0);
	}

	const CEntityAlive					*enemy = memory().enemy().selected();
	if ((Device.dwTimeGlobal < m_next_thing_time) || !enemy || !ready_to_kill() || avoids_enemy() || !agent_manager().plan().can_use_thing())
		return							(0);

	// a rocket is not for that
	m_next_thing_time					= Device.dwTimeGlobal + iFloor(rank_delay()*search_interval);
	if (grenadier() || agent_manager().plan().holds_fire(this))
		return							(0);

	xr_vector<CObject*>					objects;
	Level().ObjectSpace.GetNearest		(objects,memory().memory_position(enemy),search_radius,this);
	for (CObject *object : objects) {
		const CExplosiveItem			*thing = get_explosive_thing(object);
		if (!thing || !thinks_of_thing(*thing) || !can_fire_at_thing(*thing))
			continue;

		m_thing_id						= thing->ID();
		m_thing_end_time				= Device.dwTimeGlobal + max_fire_time;
		agent_manager().plan().on_thing_used	();
		Msg								("PROBE_THING %d rank %d fires at %s, %.1f m from him, %.1f m from the enemy %d",ID(),Rank(),*thing->cName(),thing->Position().distance_to(Position()),thing->Position().distance_to(enemy->Position()),enemy->ID()); // PROBE
		return							(thing);
	}
	return								(0);
}
