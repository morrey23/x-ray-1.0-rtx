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
#include "../../PhysicObject.h"
#include "../../PhysicsShell.h"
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
#include "../../level_graph.h"
#include "../../ai_object_location.h"
#include "../../visual_memory_manager.h"
#include "../../stalker_movement_manager.h"
#include "../../restricted_object.h"
#include "../../detail_path_manager.h"
#include "../../PHMovementControl.h"
#include "../../CharacterPhysicsSupport.h"
#include "../monsters/basemonster/base_monster.h"
#include "../../../Include/xrRender/KinematicsAnimated.h"

using namespace StalkerSpace;

// it goes off when it is hit, and nobody has done it yet
static CExplosiveItem *get_explosive_thing	(CObject *object)
{
	CExplosiveItem						*thing = smart_cast<CExplosiveItem*>(object);
	return								(thing && !thing->H_Parent() && !thing->getDestroy() && (thing->CurrentParentID() == u16(-1)) && !thing->IsExploding() ? thing : 0);
}

// a crate, a barrel, a chair : it lies loose, and his foot can send it flying
static CPhysicsShellHolder *get_light_thing	(CObject *object)
{
	static const float					max_mass = 80.f;
	static const float					min_radius = .2f, max_radius = 1.f;	// a barrel has .9

	CPhysicsShellHolder					*thing = smart_cast<CPhysicObject*>(object);
	if (!thing)
		thing							= get_explosive_thing(object);
	if (!thing || thing->getDestroy() || !thing->PPhysicsShell())
		return							(0);

	CPhysicsShell						&shell = *thing->PPhysicsShell();
	if (!shell.isActive() || (shell.get_ElementsNumber() != 1) || shell.get_ElementByStoreOrder(0)->isFixed())
		return							(0);

	return								((shell.getMass() <= max_mass) && (thing->Radius() >= min_radius) && (thing->Radius() <= max_radius) ? thing : 0);
}

static Fvector get_flat_direction			(const Fvector &start, const Fvector &finish)
{
	return								(Fvector().set(finish.x - start.x,0.f,finish.z - start.z).normalize_safe());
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
	static const float					own_factor = .63f;			// of the radius, he himself and his comrades step back while it burns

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

	return								((center.distance_to(Position()) > own_factor*radius) && !can_kill_member(center,own_factor*radius,thinks_of_covers() ? time : 0.f));
}

// he fires at it instead of the enemy till it burns, 0 if there is none
const CExplosiveItem *CAI_Stalker::target_thing	()
{
	static const u32					max_fire_time = 3500;
	static const float					search_interval = 700.f;	// of a man of the middle rank
	static const float					search_radius = 8.f;		// round the enemy

	if (const CExplosiveItem *thing = thing_to_watch())
		return							(ready_to_kill() && can_fire_at_thing(*thing) ? thing : 0);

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
		CExplosiveItem					*thing = get_explosive_thing(object);
		if (!thing || thing->isActive() || !thinks_of_thing(*thing) || !can_fire_at_thing(*thing))
			continue;

		m_thing_id						= thing->ID();
		m_thing_end_time				= Device.dwTimeGlobal + max_fire_time;
		agent_manager().plan().on_thing_used	();
		Msg								("PROBE_THING %d rank %d fires at %s, %.1f m from him, %.1f m from the enemy %d",ID(),Rank(),*thing->cName(),thing->Position().distance_to(Position()),thing->Position().distance_to(enemy->Position()),enemy->ID()); // PROBE
		return							(thing);
	}
	return								(0);
}

CExplosiveItem *CAI_Stalker::thing_to_watch	() const
{
	CExplosiveItem						*thing = Device.dwTimeGlobal < m_thing_end_time ? get_explosive_thing(Level().Objects.net_Find(m_thing_id)) : 0;
	return								(thing && !thing->isActive() ? thing : 0);
}

// he has sent it to the enemy
void CAI_Stalker::watch_thing				(const CPhysicsShellHolder &thing)
{
	static const u32					watch_time = 4000;			// it burns after some rounds, not after the first one

	if (!get_explosive_thing(const_cast<CPhysicsShellHolder*>(&thing)))
		return;

	m_thing_id							= thing.ID();
	m_thing_end_time					= Device.dwTimeGlobal + watch_time;
	agent_manager().plan().on_thing_used	();
}

static const float	s_kick_reach				= .95f;		// from him to the thing that his sole meets, the same as in kick.js

// metres in a second, the heavier the slower
float CAI_Stalker::kick_speed				(const CPhysicsShellHolder &thing)
{
	static const float					light_mass = 10.f, heavy_mass = 70.f;
	static const float					light_speed = 9.f, heavy_speed = 5.f;
	static const float					roll_speed = 10.f;			// what goes off has to come to the enemy, nobody can fire at it half way

	if (get_explosive_thing(const_cast<CPhysicsShellHolder*>(&thing)))
		return							(roll_speed);

	float const							mass = const_cast<CPhysicsShellHolder&>(thing).PPhysicsShell()->getMass();
	return								(light_speed + (heavy_speed - light_speed)*clampr((mass - light_mass)/(heavy_mass - light_mass),0.f,1.f));
}

// it stands before him so that the sole meets it at the end of the motion
bool CAI_Stalker::reaches_thing				(const CPhysicsShellHolder &thing) const
{
	static const float					slack = .25f;
	static const float					max_side = .25f;
	static const float					min_top = .3f, max_top = 1.6f, max_bottom = .4f;	// over his feet

	Fvector								center;
	thing.Center						(center);
	Fvector const						direction = get_flat_direction(Position(),center);
	CPhysicsShell						&shell = *const_cast<CPhysicsShellHolder&>(thing).PPhysicsShell();

	float								low, high;
	shell.get_Extensions				(Fvector().set(0.f,1.f,0.f),Position().y,low,high);
	if ((high < min_top) || (high > max_top) || (_abs(low) > max_bottom))
		return							(false);

	shell.get_Extensions				(direction,direction.dotproduct(Position()),low,high);
	return								(_abs(low - s_kick_reach) <= slack);
}

// From where he sends it to the enemy who comes to him : nothing and no friend is on its way, and he is in time for it
bool CAI_Stalker::find_kick					(const CPhysicsShellHolder &thing, CKick &result) const
{
	static const float					max_angle_cos = .87f;		// between his foot and the enemy
	static const float					max_way = 1.5f, way_speed = 3.f;
	static const float					ready_time = .5f;			// he turns and swings his leg
	static const float					min_burn_time = .8f;		// or it goes off at his foot
	static const float					min_enemy_distance = 2.2f;	// nearer than that he strikes himself
	static const float					min_distance = .8f;			// from the thing to the enemy
	static const float					roll_distance = 12.f;		// what goes off need not hit him, it rolls to him and is fired at there
	static const float					min_approach_speed = .7f;
	static const float					hit_gap = .4f;

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->g_Alive() || !memory().visual().visible_now(enemy))
		return							(false);

	CExplosiveItem						*explosive = get_explosive_thing(const_cast<CPhysicsShellHolder*>(&thing));
	if (explosive && explosive->isActive() && (explosive->Time() < min_burn_time))
		return							(false);

	bool const							rolls = explosive != 0;
	float const							max_distance = rolls ? roll_distance : 5.f;
	float const							near_distance = rolls ? roll_distance : 3.f;	// so near to it he need not come nearer

	Fvector								center;
	thing.Center						(center);
	Fvector								velocity = get_velocity(*enemy);
	velocity.y							= 0.f;

	// where it meets him, both of them are on their way
	auto								aim = [&](float time) {
		Fvector							position = Fvector().mad(enemy->Position(),velocity,time);
		float const						distance = center.distance_to_xz(position);
		float const						closing_speed = -velocity.dotproduct(get_flat_direction(center,position));
		position.mad					(velocity,distance/_max(kick_speed(thing) + closing_speed,1.f));
		result.m_direction				= get_flat_direction(center,position);
		return							((distance >= min_distance) && (distance <= max_distance) && ((closing_speed >= min_approach_speed) || (distance <= near_distance)));
	};

	result.m_thing_id					= thing.ID();
	if (!aim(ready_time))
		return							(false);

	Fvector const						own_direction = get_flat_direction(Position(),center);
	if (reaches_thing(thing) && (own_direction.dotproduct(result.m_direction) >= max_angle_cos)) {
		result.m_place					= Position();
		result.m_level_vertex_id		= ai_location().level_vertex_id();
	}
	else {
		float							low, high;
		const_cast<CPhysicsShellHolder&>(thing).PPhysicsShell()->get_Extensions	(result.m_direction,result.m_direction.dotproduct(center),low,high);
		result.m_place.mad				(center,result.m_direction,low - s_kick_reach);
		result.m_place.y				= Position().y;

		CLevelGraph const				&graph = ai().level_graph();
		float const						way = Position().distance_to_xz(result.m_place);
		if ((way > max_way) || !aim(ready_time + way/way_speed))
			return						(false);

		result.m_level_vertex_id		= graph.check_position_in_direction(ai_location().level_vertex_id(),Position(),result.m_place);
		if (!graph.valid_vertex_id(result.m_level_vertex_id) || !movement().restrictions().accessible(result.m_level_vertex_id))
			return						(false);
		result.m_place.y				= graph.vertex_plane_y(result.m_level_vertex_id,result.m_place.x,result.m_place.z);
	}

	Fvector								enemy_center;
	enemy->Center						(enemy_center);
	if (result.m_place.distance_to_xz(enemy->Position()) < min_enemy_distance)
		return							(false);

	Fvector								direction = Fvector().sub(enemy_center,center);
	float const							distance = direction.magnitude();
	direction.div						(distance);
	collide::rq_result					hit;
	if (Level().ObjectSpace.RayPick(center,direction,distance,collide::rqtBoth,hit,const_cast<CPhysicsShellHolder*>(&thing)) && (hit.O != enemy) && (hit.range < distance - hit_gap))
		return							(false);

	return								(!can_kill_member(center,direction,distance));
}

// the answer holds till he looks round again
bool CAI_Stalker::should_kick_thing			()
{
	static const float					search_interval = 400.f;	// of a man of the middle rank
	static const float					search_radius = 2.5f;

	if (Device.dwTimeGlobal < m_next_kick_time)
		return							(thing_to_kick() != 0);

	m_next_kick_time					= Device.dwTimeGlobal + iFloor(rank_delay()*search_interval);
	m_kick.m_thing_id					= u16(-1);
	const CEntityAlive					*enemy = memory().enemy().selected();
	const CAI_Stalker					*stalker = smart_cast<const CAI_Stalker*>(enemy);
	if (!enemy || (stalker && stalker->wounded()) || limps() || smart_cover_action() || !kick_animation(melee_slot()))
		return							(false);

	xr_vector<CObject*>					objects;
	Level().ObjectSpace.GetNearest		(objects,Position(),search_radius,this);
	for (CObject *object : objects) {
		const CPhysicsShellHolder		*thing = get_light_thing(object);
		CKick							kick;
		// whoever has not lost his head sends one that burns already back to the enemy
		CExplosiveItem					*explosive = get_explosive_thing(object);
		bool const						burns = explosive && explosive->isActive();
		if (!thing || (burns ? frightened() : !thinks_of_thing(*thing)) || !find_kick(*thing,kick))
			continue;

		m_kick							= kick;
		Msg								("PROBE_THING %d rank %d goes to kick %s, %.1f m from him, %.1f m from the enemy %d %s",ID(),Rank(),*thing->cName(),thing->Position().distance_to(Position()),thing->Position().distance_to(enemy->Position()),enemy->ID(),*enemy->cNameSect()); // PROBE
		return							(true);
	}
	return								(false);
}

// that he has chosen, 0 if there is none or if it is broken
CPhysicsShellHolder *CAI_Stalker::thing_to_kick	() const
{
	return								(get_light_thing(Level().Objects.net_Find(m_kick.m_thing_id)));
}

void CAI_Stalker::on_kick_completed			(bool kicked)
{
	static const float					interval = 6000.f, failed_interval = 2500.f;	// of a man of the middle rank

	m_kick.m_thing_id					= u16(-1);
	m_next_kick_time					= Device.dwTimeGlobal + iFloor(rank_delay()*(kicked ? interval : failed_interval));
}

// grenades and bolts have none
MotionID CAI_Stalker::kick_animation		(u32 slot) const
{
	string64							name;
	sprintf_s							(name,"norm_kick_%d",slot);
	return								(smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe(name));
}

// how high those whom he fights get him, a man fires at him wherever he is
static float get_reach_height				(const CAI_Stalker &stalker, CBaseMonster::EReach reach)
{
	static const float					max_distance = 60.f;		// those who are farther do not count

	float								result = 0.f;
	for (const CEntityAlive *enemy : stalker.memory().enemy().objects()) {
		if (!enemy->g_Alive() || (stalker.Position().distance_to_sqr(stalker.memory().memory_position(enemy)) > _sqr(max_distance)))
			continue;

		const CBaseMonster				*monster = smart_cast<const CBaseMonster*>(enemy);
		result							= _max(result,monster ? monster->reach_height(reach) : flt_max);
	}
	return								(result);
}

static float get_height						(const smart_cover::hurdle &ledge)
{
	return								(ledge.m_finish.y - ledge.m_start.y);
}

bool CAI_Stalker::safe_on_ledge				() const
{
	return								(get_reach_height(*this,CBaseMonster::eReachBite) <= get_height(m_ledge));
}

// He is alone or weak against the beasts : is there a steady thing near him where they do not get him, is he there before them. Where only a leap gets him he is better off
// against a pack, one of it comes to him at a time. The answer holds till he looks round again
bool CAI_Stalker::find_ledge				()
{
	static const float					search_interval = 500.f;	// of a man of the middle rank
	static const float					min_danger = .7f;			// one is as strong as he is
	static const float					max_distance = 7.f, near_distance = 1.5f;
	static const u32					direction_count = 16;
	static const float					speed = 4.5f, monster_speed = 7.f;
	static const float					climb_time = .8f;			// they do not reach him any more
	static const u32					min_pack_size = 2;
	static const u32					max_attempt_count = 3;

	if (Device.dwTimeGlobal < m_next_ledge_time)
		return							(m_ledge_found);

	bool const							found = m_ledge_found;
	m_next_ledge_time					= Device.dwTimeGlobal + iFloor(rank_delay()*search_interval);
	m_ledge_found						= false;

	// the fearless fight as they are
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || enemy->human_being() || fis_zero(rank_panic()) || limps() || smart_cover_action())
		return							(false);

	float const							bite_height = get_reach_height(*this,CBaseMonster::eReachBite);
	float const							leap_height = get_reach_height(*this,CBaseMonster::eReachLeap);
	smart_cover::hurdle					ledge;
	if (found && smart_cover::find_ledge(m_ledge.m_start,get_flat_direction(m_ledge.m_start,m_ledge.m_finish),near_distance,bite_height,this,ledge)) {
		m_ledge							= ledge;
		m_ledge_found					= true;
		return							(true);
	}

	if ((enemy_danger() < min_danger) || (!thinks_of_covers() && !afraid_of_monster()))
		return							(false);

	CLevelGraph const					&graph = ai().level_graph();
	bool const							pack = memory().enemy().objects().size() >= min_pack_size;
	xr_vector<smart_cover::hurdle>		ledges;
	for (u32 i = 0; i < direction_count; ++i) {
		Fvector							direction;
		direction.setHP					(PI_MUL_2*float(i)/float(direction_count),0.f);
		if (!smart_cover::find_ledge(Position(),direction,max_distance,pack ? bite_height : leap_height,this,ledge))
			continue;

		float const						way = Position().distance_to_xz(ledge.m_start);
		u32 const						vertex_id = graph.check_position_in_direction(ai_location().level_vertex_id(),Position(),ledge.m_start);
		if (!graph.valid_vertex_id(vertex_id) || !movement().restrictions().accessible(vertex_id))
			continue;

		bool const						late = (way > near_distance) && std::any_of(memory().enemy().objects().begin(),memory().enemy().objects().end(),[&](const CEntityAlive *monster) {
			return						(memory().memory_position(monster).distance_to(ledge.m_start)/monster_speed < way/speed + climb_time);
		});
		if (late)
			continue;

		ledges.push_back				(ledge);
	}

	// where nobody gets him comes first, then the nearest one; the room for it is asked for only now
	std::sort							(ledges.begin(),ledges.end(),[&](const smart_cover::hurdle &first, const smart_cover::hurdle &second) {
		bool const						first_safe = get_height(first) >= leap_height, second_safe = get_height(second) >= leap_height;
		if (first_safe != second_safe)
			return						(first_safe);
		return							(Position().distance_to_xz(first.m_start) < Position().distance_to_xz(second.m_start));
	});
	for (u32 i = 0, n = _min(u32(ledges.size()),max_attempt_count); (i < n) && !m_ledge_found; ++i) {
		m_ledge							= ledges[i];
		m_ledge_found					= smart_cover::fits(m_ledge,this);
	}
	if (m_ledge_found)
		Msg								("PROBE_THING %d rank %d goes to climb %.2f m high at %.1f %.1f %.1f, %.1f m from him, %s %.1f m, danger %.2f, %d enemies bite to %.2f, leap to %.2f, %d ledges",ID(),Rank(),get_height(m_ledge),VPUSH(m_ledge.m_finish),Position().distance_to_xz(m_ledge.m_start),*enemy->cNameSect(),enemy->Position().distance_to(Position()),enemy_danger(),memory().enemy().objects().size(),bite_height,leap_height,ledges.size()); // PROBE
	return								(m_ledge_found);
}

void CAI_Stalker::on_climb_completed		()
{
	static const u32					interval = 6000;

	m_ledge_found						= false;
	m_next_ledge_time					= Device.dwTimeGlobal + interval;
}

// What lies right in his way and weighs little he moves aside with his leg, his paths go round the rest. Nor does it throw him up when he steps on it
void CAI_Stalker::push_things				()
{
	static const u32					interval = 100, push_interval = 300;
	static const float					search_radius = 1.2f;
	static const float					body_radius = .35f, reach = .3f;	// before his body
	static const float					min_top = .15f, max_bottom = 1.f;	// over his feet
	static const float					min_speed = .5f;
	static const float					speed_factor = 1.3f;		// of his own speed
	static const float					min_push_speed = 1.5f, max_push_speed = 4.f;
	static const float					light_mass = 20.f;			// what is heavier goes slower
	static const float					side_factor = .7f, lift_factor = .1f;
	static const float					max_rise_speed = 2.f;

	if (Device.dwTimeGlobal < m_next_push_time)
		return;

	m_next_push_time					= Device.dwTimeGlobal + interval;
	CPHMovementControl					&control = *character_physics_support()->movement();
	Fvector const						velocity = get_velocity(*this);
	bool								rises = velocity.y > max_rise_speed;
	bool const							moves = !movement().path().empty() && !movement().path_completed() && (movement().speed() > min_speed);
	if (!control.CharacterExist() || (!moves && !rises))
		return;

	Fvector const						direction = get_flat_direction(Fvector().set(0.f,0.f,0.f),moves ? movement().detail().direction() : velocity);
	Fvector const						right = Fvector().set(direction.z,0.f,-direction.x);
	auto								extensions = [&](CPhysicsShell &shell, const Fvector &axis) {
		Fvector2						result;		// from him
		shell.get_Extensions			(axis,axis.dotproduct(Position()),result.x,result.y);
		return							(result);
	};

	xr_vector<CObject*>					objects;
	Level().ObjectSpace.GetNearest		(objects,Position(),search_radius,this);
	for (CObject *object : objects) {
		CPhysicsShellHolder				*thing = get_light_thing(object);
		if (!thing || (thing->ID() == m_kick.m_thing_id))
			continue;

		CPhysicsShell					&shell = *thing->PPhysicsShell();
		Fvector2 const					height = extensions(shell,Fvector().set(0.f,1.f,0.f)), way = extensions(shell,direction), side = extensions(shell,right);
		if ((height.y < min_top) || (height.x > max_bottom) || (way.y < 0.f) || (way.x > body_radius + reach) || (side.x > body_radius) || (side.y < -body_radius))
			continue;

		if (rises) {
			control.SetVelocity			(Fvector().set(velocity.x,0.f,velocity.z));
			Msg							("PROBE_THING %d is thrown up by %s with %.1f m/s, he stays on the floor",ID(),*thing->cName(),velocity.y); // PROBE
			rises						= false;
		}
		// what he hides behind stands at the end of his way
		if (!moves || (way.x > Position().distance_to_xz(movement().path().back().position)))
			continue;

		// to the side where the most of it lies
		Fvector							push = Fvector(direction).mad(right,side.x + side.y < 0.f ? -side_factor : side_factor).normalize();
		float const						speed = clampr(speed_factor*movement().speed(),min_push_speed,max_push_speed)*_min(_sqrt(light_mass/shell.getMass()),1.f);
		Fvector							thing_velocity;
		thing->PHGetLinearVell			(thing_velocity);
		if (thing_velocity.dotproduct(push) >= speed)
			continue;

		shell.Enable					();
		shell.set_LinearVel				(push.mul(speed).add(Fvector().set(0.f,lift_factor*speed,0.f)));
		m_next_push_time				= Device.dwTimeGlobal + push_interval;
		Msg								("PROBE_THING %d pushes %s of %.0f kg aside with %.1f m/s, he goes with %.1f",ID(),*thing->cName(),shell.getMass(),speed,movement().speed()); // PROBE
	}
}
