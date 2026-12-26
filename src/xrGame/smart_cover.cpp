#include "stdafx.h"
#include "smart_cover.h"
#include "level.h"
#include "ai_space.h"
#include "level_graph.h"
#include "cover_manager.h"
#include "cover_point.h"
#include "entity_alive.h"
#include "weapon.h"
#include "../xrEngine/gamemtllib.h"
#include "../xrEngine/SkeletonMotions.h"
#include "../xrEngine/SkeletonMotionDefs.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"
#include "GamePersistent.h"
#include "../xrEngine/Environment.h"

using namespace smart_cover;

static const float	s_wall_distance		= 1.5f;		// from a cover point to its wall
static const float	s_back_distance		= .35f;		// from the wall to the one who has his back to it, the floor is felt there for all the poses
static const float	s_body_radius		= .35f;		// ph_box0_size of a stalker
static const float	s_side_step			= .2f;
static const int	s_side_step_count	= 5;		// in both directions
static const float	s_floor_difference	= .4f;
static const float	s_fov_cos			= .8f;		// how far the barrel can be turned from the straight direction
static const float	s_enemy_wall_distance	= 3.f;		// the enemy may hide too, his wall is not in the way
static const float	s_eyes_height		= 1.6f;
static const float	s_chest_height		= 1.2f;
static const float	s_crouch_height		= .9f;		// the barrel of the one who crouches
static const float	s_leaves_distance	= 1.f;		// from the leaves to the one who sits behind them
static const u32	s_machine_gun_type	= 10;		// ef_weapon_type
static const float	s_lying_height		= .4f;		// the head of the one who lies
static const Fvector	s_down			= Fvector().set(0.f, -1.f, 0.f);

//////////////////////////////////////////////////////////////////////////
// description
//////////////////////////////////////////////////////////////////////////

static void read_heights(CInifile& config, LPCSTR id, LPCSTR line, xr_vector<float>& result)
{
	LPCSTR				heights		= config.r_string(id, line);
	string32			height;
	for (int i = 0, n = _GetItemCount(heights); i < n; ++i)
		result.push_back(float(atof(_GetItem(heights, i, height))));
}

description::description(CInifile& config, LPCSTR id, u32 animation_slot) :
	m_animation_slot	(animation_slot),
	m_distance			(config.r_float(id, "distance")),
	m_hidden			(config.r_float(id, "hidden")),
	m_leaned			(config.r_float(id, "leaned")),
	m_step				(READ_IF_EXISTS(&config, r_float, id, "step", 0.f)),
	m_throw_point		(READ_IF_EXISTS(&config, r_fvector3, id, "throw_point", Fvector().set(0.f, 0.f, 0.f))),
	m_jump_height		(READ_IF_EXISTS(&config, r_float, id, "jump_height", 0.f)),
	m_entry				(READ_IF_EXISTS(&config, r_float, id, "entry", 0.f)),
	m_crouch			(!!config.r_bool(id, "crouch")),
	m_facing			(!!config.r_bool(id, "facing")),
	m_heavy				(!!READ_IF_EXISTS(&config, r_bool, id, "heavy", TRUE))
{
	if (config.line_exist(id, "closed"))
		read_heights	(config, id, "closed", m_closed);
	read_heights		(config, id, "open", m_open);
	m_blind_point		= READ_IF_EXISTS(&config, r_fvector2, id, "no_look_point", Fvector2().set(m_leaned, m_open.front()));

	for (LPCSTR action : { "in", "out", "idle", "look", "look_in", "look_idle", "look_out", "attack_in", "attack_idle", "attack_shoot", "attack_out", "reload", "grenade_0", "grenade_1", "grenade_2", "no_look_in", "no_look_idle", "no_look_shoot", "no_look_out", "jump" }) {
		string128		name;
		sprintf_s		(name, "%s_%s_0", id, action);
		m_motion_names[action]	= READ_IF_EXISTS(&config, r_string_wb, id, action, shared_str(name));
	}
}

shared_str description::motion_name(LPCSTR action) const
{
	return				m_motion_names.find(action)->second;
}

MotionID description::motion(IKinematicsAnimated& animated, LPCSTR action) const
{
	return				animated.ID_Cycle_Safe(motion_name(action));
}

bool description::suits(CWeapon const* weapon) const
{
	return				weapon && (weapon->animation_slot() == m_animation_slot) && (m_heavy || (weapon->ef_weapon_type() != s_machine_gun_type));
}

struct carried_way {
	xr_vector<float>	m_parts;		// of the way that he has passed at every key, from 0 to 1
	float				m_length;
};

// The way forward is taken out of the motion, somebody else has to move him. The motions are common for all the visuals, it is done once
static bool take_way_out(CMotion& root, carried_way& way)
{
	if (fis_zero(root._sizeT.z))
		return			false;

	bool const			precise		= !!root.test_flag(flTKey16IsBit);
	auto				key_z		= [&](u32 i) { return precise ? float(root._keysT16[i].z1) : float(root._keysT8[i].z1); };
	u32 const			last		= root.get_count() - 1;
	way.m_parts.clear	();
	for (u32 i = 0; i <= last; ++i)
		way.m_parts.push_back((key_z(i) - key_z(0))/(key_z(last) - key_z(0)));
	way.m_length		= _abs(root._sizeT.z*(key_z(last) - key_z(0)));
	root._sizeT.z		= 0.f;
	root._initT.z		= 0.f;
	return				true;
}

static float key_part(carried_way const& way, float key)
{
	xr_vector<float> const&	parts	= way.m_parts;
	u32 const			index		= u32(iFloor(key));
	return				index + 1 < parts.size() ? parts[index] + (parts[index + 1] - parts[index])*(key - float(index)) : parts.back();
}

// the motions are common for all the visuals, every one of them is turned once
static void turn_root(CMotion& root, float yaw)
{
	Fmatrix				turn;
	turn.rotateY		(yaw);
	auto				quantize	= [](float value) { return s16(clampr(iFloor(value*KEY_Quant), -32767, 32767)); };
	for (u32 i = 0, n = root._keysR.size(); i < n; ++i) {
		CKeyQR&			key			= root._keysR[i];
		Fquaternion		rotation;
		rotation.set	(float(key.w)*KEY_QuantI, float(key.x)*KEY_QuantI, float(key.y)*KEY_QuantI, float(key.z)*KEY_QuantI);
		Fmatrix			transform;
		transform.rotation(rotation);
		transform.mulA_43(turn);
		rotation.set	(transform);
		key.x			= quantize(rotation.x);
		key.y			= quantize(rotation.y);
		key.z			= quantize(rotation.z);
		key.w			= quantize(rotation.w);
	}
}

// The way is taken out of the motion, or he would lie down behind himself and jump back.
// The one who jumps with his back to the wall ends with his face forward, and so does the object that he belongs to
static carried_way const* get_way(description const& pose, IKinematicsAnimated& animated, LPCSTR action)
{
	static xr_map<shared_str, carried_way>	s_ways;	// by the motions

	MotionID const		id			= pose.motion(animated, action);
	if (!id)
		return			0;

	carried_way&		way			= s_ways[pose.motion_name(action)];
	CMotion&			root		= *animated.LL_GetRootMotion(id);
	if (take_way_out(root, way) && !pose.m_facing) {
		turn_root		(root, PI);
		root._sizeT.x	*= -1.f;
		root._initT.x	*= -1.f;
	}
	return				way.m_parts.empty() ? 0 : &way;
}

float description::way_length(IKinematicsAnimated& animated, LPCSTR action) const
{
	carried_way const*	way			= get_way(*this, animated, action);
	return				way ? way->m_length : 0.f;
}

float description::way_part(IKinematicsAnimated& animated, LPCSTR action, float time_part) const
{
	carried_way const*	way			= get_way(*this, animated, action);
	return				way ? key_part(*way, clampr(time_part, 0.f, 1.f)*float(way->m_parts.size() - 1)) : 1.f;
}

//////////////////////////////////////////////////////////////////////////
// storage
//////////////////////////////////////////////////////////////////////////

storage::storage()
{
	string_path			file_name;
	FS.update_path		(file_name, "$game_config$", "misc\\smart_covers.ltx");
	if (!FS.exist(file_name)) {
		Msg				("! There are no poses for a fight from a cover : %s", file_name);
		return;
	}

	CInifile			config(file_name);
	CInifile::Sect const& section	= config.r_section("smart_covers");
	for (CInifile::SectCIt i = section.Data.begin(); i != section.Data.end(); ++i) {
		LPCSTR			id			= i->first.c_str();
		LPCSTR			slots		= config.r_string(id, "animation_slot");
		string32		slot;
		for (int j = 0, n = _GetItemCount(slots); j < n; ++j)
			m_descriptions.push_back(description(config, id, u32(atoi(_GetItem(slots, j, slot)))));
	}
}

storage const& storage::instance()
{
	static storage const	s_storage;
	return				s_storage;
}

//////////////////////////////////////////////////////////////////////////
// solid_picker
//////////////////////////////////////////////////////////////////////////

static SGameMtl const* get_material(collide::rq_result const& result)
{
	if (!result.O)
		return			GMLib.GetMaterialByIdx(Level().ObjectSpace.GetStaticTris()[result.element].material);

	IKinematics*		kinematics	= smart_cast<IKinematics*>(result.O->Visual());
	return				kinematics ? GMLib.GetMaterialByIdx(kinematics->LL_GetData(u16(result.element)).game_mtl_idx) : 0;
}

static BOOL shoot_factor_callback(collide::rq_result& result, LPVOID params)
{
	SGameMtl const*		material	= (result.O && smart_cast<CEntityAlive*>(result.O)) ? 0 : get_material(result);
	float&				factor		= *(float*)params;
	if (material)
		factor						*= material->fShootFactor;
	return				!fis_zero(factor);
}

float smart_cover::shoot_factor(Fvector const& start, Fvector const& finish, CObject* object)
{
	Fvector				direction	= Fvector().sub(finish, start);
	float const			distance	= direction.magnitude();
	if (fis_zero(distance))
		return			1.f;

	float				result		= 1.f;
	collide::rq_results	storage;
	collide::ray_defs	ray(start, direction.div(distance), distance, CDB::OPT_CULL, collide::rqtBoth);
	Level().ObjectSpace.RayQuery(storage, ray, shoot_factor_callback, &result, NULL, object);
	return				result;
}

// people and what they carry are no walls, crates and barrels are
static bool is_obstacle(CObject* object)
{
	CGameObject const*	game_object	= smart_cast<CGameObject const*>(object);
	return				game_object && game_object->is_ai_obstacle();
}

static BOOL object_callback(collide::ray_defs const&, CObject* object, LPVOID)
{
	return				is_obstacle(object);
}

// grass, bushes and wire nets are not solid
static BOOL solid_callback(collide::rq_result& result, LPVOID nearest)
{
	SGameMtl const*		material	= get_material(result);
	if (material && (material->Flags.is(SGameMtl::flPassable) || (material->fVisTransparencyFactor > .5f)))
		return			TRUE;

	*static_cast<collide::rq_result*>(nearest)	= result;
	return				FALSE;
}

class solid_picker {
	collide::rq_results	m_results;
	collide::rq_result	m_nearest;
	CObject*			m_ignore_object;

public:
	explicit			solid_picker(CObject* ignore_object) : m_ignore_object(ignore_object) {}

	// the distance to the nearest solid thing, range if there is none
	float				pick		(Fvector const& start, Fvector const& direction, float range)
	{
		m_results.r_clear();
		m_nearest.set	(0, range, -1);
		Level().ObjectSpace.RayQuery(m_results, collide::ray_defs(start, direction, range, 0, collide::rqtBoth), solid_callback, &m_nearest, object_callback, m_ignore_object);
		return			m_nearest.range;
	}

	// that the last ray has met, 0 for the level
	CObject*			object		() const	{ return m_nearest.O; }

	bool				free		(Fvector const& start, Fvector const& finish, float gap = 0.f)
	{
		Fvector			direction	= Fvector().sub(finish, start);
		float const		range		= direction.magnitude() - gap;
		return			(range <= EPS_L) || (pick(start, direction.normalize(), range) >= range);
	}
};

static Fvector above(Fvector const& position, float height)
{
	return				Fvector().set(position.x, position.y + height, position.z);
}

// horizontal, to the right of the one who looks in the direction
static Fvector right_of(Fvector const& direction)
{
	return				Fvector().set(direction.z, 0.f, -direction.x);
}

//////////////////////////////////////////////////////////////////////////
// loophole
//////////////////////////////////////////////////////////////////////////

Fvector loophole::body_direction() const
{
	return				m_description->m_facing ? m_direction : Fvector(m_direction).invert();
}

Fvector loophole::fire_position() const
{
	return				point(m_description->m_step, 0.f);
}

Fvector loophole::throw_position() const
{
	Fvector const&		place		= m_description->m_throw_point;
	return				point(place.x, place.y).mad(m_direction, place.z);
}

Fvector loophole::entry_position() const
{
	return				Fvector().mad(m_position, m_direction, -m_description->m_entry);
}

Fvector loophole::point(float offset, float height) const
{
	return				Fvector().mad(above(m_position, height), right_of(m_direction), offset);
}

bool loophole::in_fov(Fvector const& position) const
{
	Fvector				direction	= Fvector().sub(position, m_position);
	direction.y			= 0.f;
	return				direction.dotproduct(m_direction) > s_fov_cos*direction.magnitude();
}

static bool can_fire(solid_picker& picker, loophole const& place, Fvector const& position)
{
	description const&	pose		= *place.m_description;
	Fvector const		chest		= above(position, s_chest_height);
	return				std::all_of(pose.m_open.begin(), pose.m_open.end(), [&](float height) { return picker.free(place.point(pose.m_leaned, height), chest, s_enemy_wall_distance); });
}

static bool exposed(solid_picker& picker, loophole const& place, Fvector const& position)
{
	// without a pose he just stands there
	description const*	pose		= place.m_description;
	Fvector const		head		= pose ? place.point(pose->m_hidden, pose->has_wall() ? pose->m_closed.back() - .1f : s_lying_height) : above(place.m_position, s_eyes_height);
	return				picker.free(head, above(position, s_eyes_height), .5f);
}

static u32 exposed_count(solid_picker& picker, loophole const& place, xr_vector<Fvector> const& enemy_positions)
{
	return				u32(std::count_if(enemy_positions.begin(), enemy_positions.end(), [&](Fvector const& position) { return exposed(picker, place, position); }));
}

bool loophole::can_fire(Fvector const& position, CObject* object) const
{
	solid_picker		picker(object);
	return				::can_fire(picker, *this, position);
}

bool loophole::can_fire_blindly(Fvector const& position, CObject* object) const
{
	return				solid_picker(object).free(point(m_description->m_blind_point.x, m_description->m_blind_point.y), above(position, s_chest_height), s_enemy_wall_distance);
}

bool loophole::exposed(Fvector const& position, CObject* object) const
{
	solid_picker		picker(object);
	return				::exposed(picker, *this, position);
}

u32 loophole::exposed_count(xr_vector<Fvector> const& enemy_positions, CObject* object) const
{
	solid_picker		picker(object);
	return				::exposed_count(picker, *this, enemy_positions);
}

//////////////////////////////////////////////////////////////////////////
// best_loophole
//////////////////////////////////////////////////////////////////////////

// does the pose fit where the loophole is : the wall covers him, the way to the enemy is free when he leans out
static bool fits(solid_picker& picker, loophole const& place, Fvector const& enemy_position)
{
	description const&	pose		= *place.m_description;
	Fvector const		chest		= above(enemy_position, s_chest_height);

	// most often it is the wall itself that is in the way of a bullet, one short ray tells it
	Fvector const		barrel		= place.point(pose.m_leaned, pose.m_open.front());
	if (picker.pick(barrel, Fvector().sub(chest, barrel).normalize(), s_wall_distance) < s_wall_distance)
		return			false;

	float const			wall_range	= pose.m_distance + .45f;
	for (float height : pose.m_closed)
		if (picker.pick(place.point(pose.m_hidden, height), place.m_direction, wall_range) >= wall_range)
			return		false;

	if (_abs(pose.m_leaned - pose.m_hidden) > .3f) {
		Fvector const	side		= right_of(place.m_direction).mul(pose.m_leaned > 0.f ? 1.f : -1.f);
		float const		range		= _abs(pose.m_leaned) + .25f;
		if (picker.pick(place.point(0.f, .8f), side, range) < range)
			return		false;

		// he goes there on his feet, nothing may lie on the way
		float const		step_range	= _abs(pose.m_step) + s_body_radius;
		if (pose.has_step() && (picker.pick(place.point(0.f, .3f), side, step_range) < step_range))
			return		false;

		if (_abs(picker.pick(place.point(pose.m_leaned, .7f), s_down, 1.3f) - .7f) > .3f)
			return		false;
	}

	return				can_fire(picker, place, enemy_position) && !exposed(picker, place, enemy_position);
}

// the wall that the ray meets : two rays beside it tell how the wall is turned and that it does not lean back
static bool find_wall(solid_picker& picker, Fvector const& start, Fvector const& ray, float& range, Fvector& direction)
{
	range				= picker.pick(start, ray, s_wall_distance);
	if (range >= s_wall_distance)
		return			false;

	if (_abs(picker.pick(above(start, .3f), ray, s_wall_distance) - range) > .17f)
		return			false;

	// the wall may end on one of the sides
	for (float side : { .25f, -.25f }) {
		Fvector const	step		= right_of(ray).mul(side);
		float const		side_range	= picker.pick(Fvector().add(start, step), ray, s_wall_distance);
		direction		= right_of(Fvector().mad(step, ray, side_range - range)).normalize();
		if (direction.dotproduct(ray) < 0.f)
			direction.invert();
		if (direction.dotproduct(ray) > .7f)
			return		true;
	}

	return				false;
}

loophole smart_cover::best_loophole(Fvector const& position, Fvector const& enemy_position, xr_vector<Fvector> const& enemy_positions, CWeapon const* weapon, CObject* object)
{
	IKinematicsAnimated*	animated	= smart_cast<IKinematicsAnimated*>(object->Visual());
	Fvector				to_enemy	= Fvector().sub(enemy_position, position);
	to_enemy.y			= 0.f;
	if (!animated || (to_enemy.magnitude() < EPS_L))
		return			blind_loophole(position, enemy_positions, object);
	to_enemy.normalize	();

	// there are visuals whose animations know nothing about covers
	xr_vector<description const*>	poses;
	for (description const& pose : storage::instance().descriptions())
		if (pose.has_wall() && pose.suits(weapon) && pose.motion(*animated, "idle"))
			poses.push_back(&pose);
	if (poses.empty())
		return			blind_loophole(position, enemy_positions, object);

	solid_picker		picker(object);
	Fvector const		start		= above(position, .7f);
	xr_vector<Fvector>	directions;
	xr_vector<loophole>	places;		// a place for every pose that fits
	for (int k = 0; k < 16; ++k) {
		Fvector const	ray			= Fvector().setHP(k*PI/8.f, 0.f);
		if (ray.dotproduct(to_enemy) < .1f)
			continue;

		float			range;
		loophole		place;
		if (!find_wall(picker, start, ray, range, place.m_direction) || (place.m_direction.dotproduct(to_enemy) < s_fov_cos))
			continue;
		if (std::find_if(directions.begin(), directions.end(), [&place](Fvector const& other) { return other.dotproduct(place.m_direction) > .95f; }) != directions.end())
			continue;
		directions.push_back(place.m_direction);

		// along the wall from the middle to both sides, till every pose has its place
		place.m_position			= Fvector().mad(position, ray, range).mad(place.m_direction, -s_back_distance);
		loophole const	middle		= place;
		xr_vector<description const*>	left	= poses;
		for (int step = 0; (step <= 2*s_side_step_count) && !left.empty(); ++step) {
			place.m_position		= middle.point(((step & 1) ? 1.f : -1.f)*float((step + 1)/2)*s_side_step, .7f);
			float const	floor		= .7f - picker.pick(place.m_position, s_down, 1.3f);
			if (_abs(floor) > s_floor_difference)
				continue;

			place.m_position.y		+= floor - .7f;
			Fvector const	back_position	= place.m_position;
			left.erase	(std::remove_if(left.begin(), left.end(), [&](description const* pose) {
				place.m_description	= pose;
				place.m_position.mad(back_position, place.m_direction, s_back_distance - pose->m_distance);
				if (!fits(picker, place, enemy_position) || !picker.free(start, place.point(0.f, .7f)))
					return	false;
				places.push_back(place);
				return	true;
			}), left.end());
		}
	}

	if (places.empty())
		return			blind_loophole(position, enemy_positions, object);

	// the poses that hide him from more enemies take turns
	u32					least		= u32(-1);
	for (loophole& place : places) {
		place.m_exposed_count		= exposed_count(picker, place, enemy_positions);
		least			= _min(least, place.m_exposed_count);
	}
	places.erase		(std::remove_if(places.begin(), places.end(), [least](loophole const& place) { return place.m_exposed_count > least; }), places.end());
	return				places[::Random.randI(places.size())];
}

//////////////////////////////////////////////////////////////////////////
// lying_loophole
//////////////////////////////////////////////////////////////////////////

// is the floor along the way so wide as he is and without steps
static bool even_floor(solid_picker& picker, Fvector const& start, Fvector const& direction, float length, float max_difference)
{
	static const float	s_look_height = .7f, s_half_width = .3f, s_floor_step = .4f;

	for (float way = 0.f; way <= length; way += s_floor_step)
		for (float side : { -s_half_width, s_half_width }) {
			Fvector const	from	= Fvector().mad(above(start, s_look_height), direction, way).mad(right_of(direction), side);
			if (_abs(picker.pick(from, s_down, 1.3f) - s_look_height) > max_difference)
				return	false;
		}
	return				true;
}

// is there room for the one who lies, for his legs behind the place and for the barrel before it, and for the one who lies down
static bool fits_lying(solid_picker& picker, loophole const& place, Fvector const& enemy_position)
{
	static const float	s_max_difference = .1f;		// of the floor
	static const float	s_body_height = .3f;
	static const float	s_legs = 1.6f, s_barrel = 1.5f;

	description const&	pose		= *place.m_description;
	float const			start		= -_max(pose.m_entry + .4f, s_legs);
	if (!even_floor(picker, Fvector().mad(place.m_position, place.m_direction, start), place.m_direction, s_barrel - start, s_max_difference))
		return			false;

	for (float height : { s_body_height, s_crouch_height })
		if (picker.pick(Fvector().mad(place.point(0.f, height), place.m_direction, start), place.m_direction, s_barrel - start) < s_barrel - start)
			return		false;

	return				can_fire(picker, place, enemy_position);
}

bool smart_cover::can_fall(Fvector const& position, Fvector const& direction, CObject* object)
{
	static const float	s_max_difference = .15f, s_body_height = .3f, s_length = 1.6f;

	solid_picker		picker(object);
	return				even_floor(picker, position, direction, s_length, s_max_difference) && (picker.pick(above(position, s_body_height), direction, s_length) >= s_length);
}

loophole smart_cover::lying_loophole(Fvector const& position, Fvector const& enemy_position, xr_vector<Fvector> const& enemy_positions, CWeapon const* weapon, CObject* object)
{
	static const float	s_min_enemy_distance = 25.f;

	IKinematicsAnimated*	animated	= smart_cast<IKinematicsAnimated*>(object->Visual());
	loophole			place;
	place.m_direction.sub(enemy_position, position);
	place.m_direction.y	= 0.f;
	bool const			far_enough	= std::all_of(enemy_positions.begin(), enemy_positions.end(), [&](Fvector const& enemy) { return position.distance_to_sqr(enemy) > _sqr(s_min_enemy_distance); });
	if (!animated || !far_enough || (place.m_direction.magnitude() < s_min_enemy_distance))
		return			blind_loophole(position, enemy_positions, object);
	place.m_direction.normalize();

	solid_picker		picker(object);
	for (description const& pose : storage::instance().descriptions()) {
		if (pose.has_wall() || !pose.suits(weapon) || !pose.motion(*animated, "idle"))
			continue;

		place.m_description			= &pose;
		place.m_position.mad		(position, place.m_direction, pose.m_entry);
		place.m_position.y			+= s_floor_difference - picker.pick(above(place.m_position, s_floor_difference), s_down, 2.f*s_floor_difference);
		if (!fits_lying(picker, place, enemy_position))
			continue;

		place.m_exposed_count		= exposed_count(picker, place, enemy_positions);
		return			place;
	}
	return				blind_loophole(position, enemy_positions, object);
}

//////////////////////////////////////////////////////////////////////////
// the choice of a place
//////////////////////////////////////////////////////////////////////////

loophole smart_cover::blind_loophole(Fvector const& position, xr_vector<Fvector> const& enemy_positions, CObject* object)
{
	loophole			result;
	result.m_position	= position;
	result.m_exposed_count	= result.exposed_count(enemy_positions, object);
	return				result;
}

bool smart_cover::can_fire_crouched(Fvector const& position, Fvector const& enemy_position, CObject* object)
{
	return				solid_picker(object).free(above(position, s_crouch_height), above(enemy_position, s_chest_height), s_enemy_wall_distance);
}

static BOOL leaves_callback(collide::rq_result& result, LPVOID params)
{
	SGameMtl const*		material	= get_material(result);
	if (material->Flags.is(SGameMtl::flPassable))
		*(float*)params				*= material->fVisTransparencyFactor;
	return				!fis_zero(*(float*)params);
}

float smart_cover::leaves_factor(loophole const& place, Fvector const& enemy_position)
{
	static const float	s_look_distance = 4.f;		// leaves near the enemy hide him, not the one who looks

	bool const			lies		= place.m_description && !place.m_description->has_wall();
	Fvector const		eyes		= above(place.m_position, lies ? s_lying_height : s_crouch_height);
	Fvector				direction	= Fvector().sub(above(enemy_position, s_eyes_height), eyes);
	float const			distance	= direction.magnitude();
	if (distance < s_look_distance)
		return			1.f;

	float				result		= 1.f;
	collide::rq_results	storage;
	// the eyes of people count one side of a leaf too
	Level().ObjectSpace.RayQuery(storage, collide::ray_defs(eyes, direction.div(distance), s_look_distance, CDB::OPT_CULL, collide::rqtStatic), leaves_callback, &result, NULL, NULL);
	return				result;
}

float smart_cover::luminocity(Fvector const& position, CObject* object)
{
	static const float	s_sky_distance = 50.f, s_sun_distance = 200.f;
	static const Fvector	s_sky[]	= { { 0.f, 1.f, 0.f }, { .7f, .7f, 0.f }, { -.7f, .7f, 0.f }, { 0.f, .7f, .7f }, { 0.f, .7f, -.7f } };

	CEnvDescriptor const&	environment	= *GamePersistent().Environment().CurrentEnv;
	Fvector const		eyes		= above(position, s_crouch_height);
	auto				open		= [&](Fvector const& direction, float distance) { return !Level().ObjectSpace.RayTest(eyes, direction, distance, collide::rqtStatic, NULL, object); };

	float				sky			= 0.f;
	for (Fvector const& direction : s_sky)
		if (open(direction, s_sky_distance))
			sky			+= 1.f/float(sizeof(s_sky)/sizeof(s_sky[0]));

	Fvector				light		= Fvector(environment.ambient).mad(Fvector().set(environment.hemi_color.x, environment.hemi_color.y, environment.hemi_color.z), sky);
	if (open(Fvector(environment.sun_dir).invert().normalize_safe(), s_sun_distance))
		light.add		(environment.sun_color);
	return				clampr(_max(light.x, _max(light.y, light.z)), 0.f, 1.f);
}

float smart_cover::view_part(loophole const& place, CObject* object)
{
	static const float	s_distance = 25.f;
	static const float	s_angles[]	= { -PI_DIV_6, -PI_DIV_6/2.f, PI_DIV_6/2.f, PI_DIV_6 };

	solid_picker		picker(object);
	float				yaw, pitch;
	place.m_direction.getHP(yaw, pitch);
	float				result		= 0.f;
	for (float angle : s_angles)
		result			+= picker.pick(place.point(0.f, s_lying_height), Fvector().setHP(yaw + angle, 0.f), s_distance)/s_distance;
	return				result/float(sizeof(s_angles)/sizeof(s_angles[0]));
}

float smart_cover::open_part(Fvector const& start, Fvector const& finish, xr_vector<Fvector> const& enemy_positions, CObject* object)
{
	static const int	s_count		= 4;

	solid_picker		picker(object);
	int					open_count	= 0;
	for (int i = 1; i <= s_count; ++i) {
		Fvector const	point		= above(Fvector().lerp(start, finish, float(i)/float(s_count + 1)), s_chest_height);
		if (std::any_of(enemy_positions.begin(), enemy_positions.end(), [&](Fvector const& position) { return picker.free(point, above(position, s_eyes_height), .5f); }))
			++open_count;
	}
	return				float(open_count)/float(s_count);
}

void smart_cover::object_covers(Fvector const& position, float radius, Fvector const& enemy_position, CObject* object, xr_vector<CCoverPoint const*>& result)
{
	static const float	s_min_radius = .5f, s_max_radius = 5.f;
	static const float	s_node_distance	= .8f;	// from the thing to the middle of the node behind it

	CLevelGraph const&	graph		= ai().level_graph();
	solid_picker		picker(object);
	xr_vector<CObject*>	things;
	Level().ObjectSpace.GetNearest(things, position, radius, object);
	for (CObject* thing : things) {
		Fsphere const&	sphere		= thing->spatial.sphere;
		if ((sphere.R < s_min_radius) || (sphere.R > s_max_radius) || !is_obstacle(thing))
			continue;

		Fvector			away		= Fvector().sub(sphere.P, enemy_position);
		away.y			= 0.f;
		if (away.magnitude() < EPS_L)
			continue;
		away.normalize	();

		// a long thing has room for several
		for (float side : { 0.f, -.6f, .6f }) {
			Fvector const	start	= Fvector().mad(sphere.P, away, sphere.R).mad(right_of(away), side*sphere.R);
			float const		range	= picker.pick(start, Fvector(away).invert(), 2.f*sphere.R);
			Fvector const	behind	= Fvector().mad(start, away, s_node_distance - range);
			if ((range >= 2.f*sphere.R) || !graph.valid_vertex_position(behind))
				continue;

			u32 const		vertex	= graph.vertex_id(behind);
			if (!graph.valid_vertex_id(vertex) || (_abs(graph.vertex_position(vertex).y - sphere.P.y) > sphere.R + s_floor_difference))
				continue;

			CCoverPoint const*	cover	= ai().cover_manager().cover_point(vertex);
			if (std::find(result.begin(), result.end(), cover) == result.end())
				result.push_back(cover);
		}
	}
}

void smart_cover::leaves_covers(Fvector const& position, float radius, Fvector const& enemy_position, xr_vector<CCoverPoint const*>& result)
{
	static const float	s_max_height_difference = 1.7f;

	CLevelGraph const&	graph		= ai().level_graph();
	for (Fvector const& leaves : ai().cover_manager().leaves()) {
		if (leaves.distance_to_sqr(position) > _sqr(radius))
			continue;

		Fvector			away		= Fvector().sub(leaves, enemy_position);
		away.y			= 0.f;
		if (away.magnitude() < EPS_L)
			continue;

		Fvector const	behind		= Fvector().mad(leaves, away.normalize(), s_leaves_distance);
		if (!graph.valid_vertex_position(behind))
			continue;

		u32 const		vertex		= graph.vertex_id(behind);
		if (!graph.valid_vertex_id(vertex) || (_abs(graph.vertex_position(vertex).y - leaves.y) > s_max_height_difference))
			continue;

		CCoverPoint const*	cover	= ai().cover_manager().cover_point(vertex);
		if (std::find(result.begin(), result.end(), cover) == result.end())
			result.push_back(cover);
	}
}

//////////////////////////////////////////////////////////////////////////
// hurdle
//////////////////////////////////////////////////////////////////////////

// the jump as it is in the animation
static const float	s_reach				= .5f;		// from the thing to him when he leans on it
static const float	s_flight			= 1.85f;	// from there to the place where he lands
static const float	s_hand_time			= .567f;	// of the motion, his hand is on the wall
static const float	s_landing_time		= 1.433f;	// his foot is on the floor again
static const float	s_finish_time		= 1.6f;		// he is in the pose that the run begins with
static const float	s_flight_time		= s_landing_time - s_hand_time;
static const float	s_run_speed			= 2.05f;
static const float	s_run_up_time		= .56f;		// the longest run up
static const float	s_max_flight_factor	= 1.3f;		// he may fly so many times farther
static const float	s_max_fast_flight_factor	= 2.f;	// the one who runs fast
static const float	s_min_animation_speed	= 1.2f, s_max_animation_speed = 1.8f;
static const float	s_min_lift			= -.3f;		// a low thing needs less than the wall in the animation
static const float	s_max_lift			= .25f;

static const float	s_run_up			= 1.3f;		// to the thing, the best one
static const float	s_min_run_up		= .9f;
static const float	s_knee_height		= .35f;		// what is lower is stepped over
static const float	s_half_width		= .25f;		// of the one who jumps

// the jump out of a pose
static const float	s_pose_landing_part	= .66f;		// of the way, his feet are on the floor then
static const float	s_pose_end_time		= .05f;		// before the end of the motion, it is never reached

// the roll as it is in the animation
static const float	s_roll_length		= 2.86f;
static const float	s_min_roll_length	= 2.4f, s_max_roll_length = 3.9f;	// he slides a little
static const float	s_roll_finish_time	= .967f;	// he is in the pose of the one who crouches
static const float	s_min_roll_speed	= 1.1f, s_max_roll_speed = 1.5f;	// of the motion

// the climb as it is in the motions, probe/anims/climb.js makes them
static const float	s_climb_heights[]	= { 1.1f, 1.4f, 1.7f };	// of the things, there is a motion for each
static const float	s_climb_run_up		= .55f;		// from him to the thing
static const float	s_climb_length		= 1.1f;		// from there to his place on the top
static const float	s_climb_way_start	= .2f, s_climb_way_finish = 1.f;
static const float	s_climb_rise_start	= .3f, s_climb_rise_finish = .85f;
static const float	s_climb_finish_time	= 1.45f;	// he stands, a moment before the end of the motion

// the jump down is the second half of the jump over a wall
static const float	s_jump_down_start_time	= .85f;	// his legs are up
static const float	s_jump_down_lift	= .12f;

static carried_way	s_roll_way;

// probe/anims/leaps.js makes both motions, a library that has not got them has no such jumps
static MotionID roll_motion(IKinematicsAnimated& animated)
{
	static const float	s_crouch_offset		= -.18f;	// the pelvis of the one who crouches is behind his place

	MotionID const		result		= animated.ID_Cycle_Safe("norm_roll_0");
	if (!result)
		return			result;

	CMotion&			root		= *animated.LL_GetRootMotion(result);
	if (take_way_out(root, s_roll_way))
		root._initT.z	= s_crouch_offset;
	return				result;
}

static MotionID run_up_motion(IKinematicsAnimated& animated)
{
	return				animated.ID_Cycle_Safe("norm_jump_over_0");
}

static MotionID climb_motion(IKinematicsAnimated& animated, float height)
{
	u32					nearest		= 0;
	for (u32 i = 1; i < std::size(s_climb_heights); ++i)
		if (_abs(s_climb_heights[i] - height) < _abs(s_climb_heights[nearest] - height))
			nearest		= i;

	string32			name;
	sprintf_s			(name, "norm_climb_%d", nearest);
	return				animated.ID_Cycle_Safe(name);
}

MotionID hurdle::motion(IKinematicsAnimated& animated) const
{
	if (m_motion == eMotionRoll)
		return			roll_motion(animated);
	if (m_motion == eMotionClimb)
		return			climb_motion(animated, m_lift);

	return				m_description ? m_description->motion(animated, "jump") : run_up_motion(animated);
}

// slow at both ends
static float smooth_part(float time, float start, float finish)
{
	float const			part		= clampr((time - start)/(finish - start), 0.f, 1.f);
	return				part*part*(3.f - 2.f*part);
}

Fvector hurdle::position(IKinematicsAnimated& animated, float time) const
{
	Fvector				result;
	if (m_motion == eMotionRoll)
		return			result.lerp(m_start, m_finish, key_part(s_roll_way, time/SAMPLE_SPF));

	if (m_motion == eMotionClimb) {
		result.lerp		(m_start, m_finish, smooth_part(time, s_climb_way_start, s_climb_way_finish));
		result.y		= m_start.y + (m_finish.y - m_start.y)*smooth_part(time, s_climb_rise_start, s_climb_rise_finish);
		return			result;
	}

	if (m_motion == eMotionJumpDown) {
		if (time >= s_landing_time)
			return		result.lerp(m_landing, m_finish, _min((time - s_landing_time)/(s_finish_time - s_landing_time), 1.f));

		float const		flight		= _max((time - s_jump_down_start_time)/(s_landing_time - s_jump_down_start_time), 0.f);
		result.lerp		(m_start, m_landing, flight);
		result.y		= m_landing.y + (m_start.y - m_landing.y)*(1.f - _sqr(flight)) + s_jump_down_lift*_sin(PI*flight);
		return			result;
	}

	float const			length		= m_start.distance_to_xz(m_finish);
	float const			landing_part	= m_start.distance_to_xz(m_landing)/length;
	float				part, flight;
	if (m_description) {
		part			= m_description->way_part(animated, "jump", time/(m_finish_time + s_pose_end_time));
		flight			= part/landing_part;
	}
	else {
		flight			= (time - s_hand_time)/s_flight_time;
		part			= (flight < 0.f ? (time - m_start_time)*m_speed/m_animation_speed : m_run_up + (landing_part*length - m_run_up)*flight)/length;
	}
	result.lerp			(m_start, m_finish, part);
	if (flight >= 1.f)
		result.y		= m_landing.y + (m_finish.y - m_landing.y)*(part - landing_part)/(1.f - landing_part);
	else {
		// his feet leave the floor and come to it slowly, a low jump must not press them into it
		float const		height		= _sin(PI*_max(flight, 0.f));
		result.y		= m_start.y + (m_landing.y - m_start.y)*_max(flight, 0.f) + m_lift*(m_lift < 0.f ? _sqr(height) : height);
	}
	return				result;
}

// of the floor or of the thing that stands there, over the position
static float surface_height(solid_picker& picker, Fvector const& position, Fvector const& direction, float way, float offset, float look_height = 1.75f)
{
	Fvector const		eyes		= Fvector().mad(above(position, look_height), direction, way).mad(right_of(direction), offset);
	return				look_height - picker.pick(eyes, s_down, look_height + 1.f);
}

// there is a floor where he lands, not the edge of a roof
static bool can_land(solid_picker& picker, Fvector const& position, Fvector const& direction, float length, float& landing)
{
	static const float	s_landing_room = .3f;
	landing				= surface_height(picker, position, direction, length, 0.f);
	return				(_abs(landing) <= s_floor_difference) && (_abs(surface_height(picker, position, direction, length + s_landing_room, 0.f) - landing) <= s_landing_room);
}

static bool valid_finish(Fvector const& position)
{
	CLevelGraph const&	graph		= ai().level_graph();
	return				graph.valid_vertex_position(position) && graph.valid_vertex_id(graph.vertex_id(position));
}

// the highest thing that fits under him, so far from its near side
static float clearance(float offset, float flight_factor)
{
	static const float	s_apex_height = 1.11f, s_apex_offset = .35f, s_curvature = 2.2f;
	return				s_apex_height - s_curvature*_sqr((offset + s_reach)/flight_factor - s_reach - s_apex_offset);
}

// is somebody alive on the way
static bool occupied(Fvector const& start, Fvector const& direction, float length, CObject* object)
{
	static const float	s_distance	= .7f;
	static const float	s_max_height_difference	= 2.f;

	xr_vector<CObject*>	things;
	Level().ObjectSpace.GetNearest(things, Fvector().mad(start, direction, .5f*length), .5f*length + s_distance, object);
	return				std::any_of(things.begin(), things.end(), [&](CObject* thing) {
		CEntityAlive const*	entity	= smart_cast<CEntityAlive const*>(thing);
		if (!entity || !entity->g_Alive())
			return		false;

		Fvector			offset		= Fvector().sub(entity->Position(), start);
		if (_abs(offset.y) > s_max_height_difference)
			return		false;

		// the one who runs beside him is not in the way
		offset.y		= 0.f;
		offset.mad		(direction, -clampr(offset.dotproduct(direction), s_distance, length));
		return			offset.magnitude() < s_distance;
	});
}

bool smart_cover::find_near_hurdle(Fvector const& position, Fvector const& direction, float speed, CObject* object, hurdle& result)
{
	static const float	s_min_height = .45f;
	static const float	s_look_height = 1.75f, s_head_height = 2.25f;	// of the one who flies
	static const float	s_foot_tolerance = .1f;		// the legs are bent by the IK
	static const float	s_landing_room = .3f;
	static const float	s_profile_start = .05f, s_profile_step = .15f;
	static const u32	s_min_profile_size = 9;
	static const float	s_flight_step = .15f;

	result.m_motion		= hurdle::eMotionJump;
	result.m_speed		= _max(speed, s_run_speed*s_min_animation_speed);
	result.m_animation_speed	= _min(result.m_speed/s_run_speed, s_max_animation_speed);
	float const			max_run_up	= s_reach + result.m_speed*s_run_up_time/result.m_animation_speed;

	solid_picker		picker(object);
	float const			distance	= picker.pick(above(position, s_knee_height), direction, max_run_up);
	if ((distance < s_min_run_up) || (distance >= max_run_up))
		return			false;
	result.m_start		= position;
	result.m_run_up		= distance - s_reach;
	result.m_start_time	= s_hand_time - result.m_run_up*result.m_animation_speed/result.m_speed;
	result.m_finish_time	= s_finish_time;
	result.m_movable	= picker.object() != 0;

	auto				height		= [&](float way, float offset) { return surface_height(picker, position, direction, way, offset); };

	// what he has to fly over, the longer the flight, the more of it
	xr_vector<float>	profile;
	auto				look_at_profile	= [&](u32 size) {
		while (profile.size() < size) {
			float const	way			= distance + s_profile_start + float(profile.size())*s_profile_step;
			profile.push_back(_max(height(way, 0.f), _max(height(way, s_half_width), height(way, -s_half_width))));
		}
	};
	look_at_profile		(s_min_profile_size);
	if (*std::max_element(profile.begin(), profile.end()) < s_min_height)
		return			false;

	auto				fits		= [&](float flight_factor) {
		float const		landing_way	= result.m_run_up + flight_factor*s_flight;
		float const		length		= result.m_run_up + flight_factor*s_flight*(s_finish_time - s_hand_time)/s_flight_time;
		float			landing, finish;
		if (!can_land(picker, position, direction, landing_way, landing) || !can_land(picker, position, direction, length, finish))
			return		false;
		result.m_landing.mad(above(position, landing), direction, landing_way);
		result.m_finish.mad	(above(position, finish), direction, length);

		u32 const		size		= u32(iCeil((length - distance - s_profile_start)/s_profile_step));
		look_at_profile	(size);
		result.m_lift	= s_min_lift;
		for (u32 i = 0; i < size; ++i)
			if (profile[i] > s_knee_height)
				result.m_lift	= _max(result.m_lift, profile[i] - clearance(s_profile_start + float(i)*s_profile_step, flight_factor) - s_foot_tolerance);
		if (result.m_lift > s_max_lift)
			return		false;

		// nothing hangs over the way
		for (float look_height : { s_look_height, s_head_height })
			for (float offset : { s_half_width, -s_half_width }) {
				Fvector const	eyes	= Fvector().mad(above(position, look_height + result.m_lift), right_of(direction), offset);
				if (picker.pick(eyes, direction, length + s_landing_room) < length + s_landing_room)
					return	false;
			}

		return			valid_finish(result.m_finish) && !occupied(position, direction, length, object);
	};

	IKinematicsAnimated*	animated	= smart_cast<IKinematicsAnimated*>(object->Visual());
	if (!animated || !run_up_motion(*animated))
		return			false;

	// he keeps his speed if he can
	float const			fast_factor	= _min(result.m_speed*s_flight_time/(result.m_animation_speed*s_flight), s_max_fast_flight_factor);
	for (float flight_factor = fast_factor; flight_factor > 1.f; flight_factor -= s_flight_step)
		if (fits(flight_factor))
			return		true;
	for (float flight_factor = 1.f; flight_factor < s_max_flight_factor + EPS_L; flight_factor += s_flight_step)
		if (fits(flight_factor))
			return		true;
	return				false;
}

bool smart_cover::find_roll(Fvector const& start, Fvector const& finish, float speed, CObject* object, hurdle& result)
{
	static const float	s_max_floor_difference = .12f;
	static const float	s_max_slope = .15f;
	static const float	s_landing_room = .4f;			// for his feet
	static const float	s_body_heights[] = { .35f, .9f };

	Fvector const		way			= Fvector().sub(finish, start);
	float const			length		= _sqrt(_sqr(way.x) + _sqr(way.z));
	if ((length < s_min_roll_length) || (length > s_max_roll_length) || (_abs(way.y) > s_max_slope*length))
		return			false;

	IKinematicsAnimated*	animated	= smart_cast<IKinematicsAnimated*>(object->Visual());
	if (!animated || !roll_motion(*animated))
		return			false;

	// along the floor
	Fvector const		direction	= Fvector(way).div(length);
	solid_picker		picker(object);
	for (float height : s_body_heights)
		for (float offset : { s_half_width, -s_half_width })
			if (!picker.free(Fvector().mad(above(start, height), right_of(direction), offset), Fvector().mad(above(finish, height), right_of(direction), offset).mad(direction, s_landing_room)))
				return	false;

	if (!even_floor(picker, start, direction, length, s_max_floor_difference) || occupied(start, direction, length, object))
		return			false;

	result.m_motion		= hurdle::eMotionRoll;
	result.m_description	= 0;
	result.m_start		= start;
	result.m_landing	= finish;
	result.m_finish		= finish;
	result.m_start_time	= 0.f;
	result.m_finish_time	= s_roll_finish_time;
	result.m_run_up		= 0.f;
	result.m_speed		= speed;
	result.m_animation_speed	= clampr(speed*s_roll_finish_time/s_roll_length, s_min_roll_speed, s_max_roll_speed);
	result.m_lift		= 0.f;
	result.m_movable	= false;
	return				true;
}

bool smart_cover::find_cover_hurdle(loophole const& place, CObject* object, hurdle& result)
{
	static const float	s_max_height_difference = .25f;		// he flies so much higher or lower than in the animation
	static const float	s_thing_start = .3f, s_thing_finish = 1.9f, s_step = .15f;	// what is under him while his legs are up
	static const float	s_left = -.3f, s_right = .4f;		// the weapon is in his right hand
	static const float	s_head_height = 1.4f;				// over the thing
	static const float	s_landing = 2.1f, s_landing_room = 1.5f;

	IKinematicsAnimated*	animated	= smart_cast<IKinematicsAnimated*>(object->Visual());
	description const*	pose		= place.m_description;
	if (!animated || !pose || !pose->has_wall() || !pose->motion(*animated, "jump"))
		return			false;

	solid_picker		picker(object);
	Fvector const&		position	= place.m_position;
	Fvector const&		direction	= place.m_direction;
	float				top			= 0.f;
	for (float way = s_thing_start; way <= s_thing_finish; way += s_step)
		for (float offset : { s_left, 0.f, s_right })
			top			= _max(top, surface_height(picker, position, direction, way, offset));
	if (top > pose->m_jump_height + s_max_height_difference)
		return			false;

	// nothing hangs over it
	float const			head		= pose->m_jump_height + _max(top - pose->m_jump_height, -s_max_height_difference) + s_head_height;
	if (picker.pick(above(position, s_crouch_height), Fvector().set(0.f, 1.f, 0.f), head - s_crouch_height) < head - s_crouch_height)
		return			false;
	for (float height : { top + .5f*s_head_height, head })
		for (float offset : { s_left, s_right })
			if (picker.pick(Fvector().mad(above(position, height), right_of(direction), offset), direction, s_landing) < s_landing)
				return	false;

	float const			length		= pose->way_length(*animated, "jump");
	float				landing, finish;
	if (!can_land(picker, position, direction, s_pose_landing_part*length, landing) || !can_land(picker, position, direction, length, finish))
		return			false;
	for (float height : { s_knee_height, s_chest_height })
		if (picker.pick(Fvector().mad(above(position, finish + height), direction, s_landing), direction, s_landing_room) < s_landing_room)
			return		false;

	result.m_motion		= hurdle::eMotionJump;
	result.m_description	= pose;
	result.m_start		= position;
	result.m_start_time	= 0.f;
	result.m_finish_time	= animated->LL_GetRootMotion(pose->motion(*animated, "jump"))->GetLength() - s_pose_end_time;
	result.m_landing.mad(above(position, landing), direction, s_pose_landing_part*length);
	result.m_finish.mad	(above(position, finish), direction, length);
	result.m_run_up		= 0.f;
	result.m_speed		= 0.f;
	result.m_animation_speed	= 1.f;
	result.m_lift		= _max(top - pose->m_jump_height, -s_max_height_difference);
	result.m_movable	= false;
	return				valid_finish(result.m_finish) && !occupied(position, direction, length, object);
}

// straight across the thing if its side is flat, otherwise along the ray
static Fvector across_side(solid_picker& picker, Fvector const& eyes, Fvector const& ray, float near_side)
{
	static const float	s_min_side_cos = .65f;		// how askew it may stand

	Fvector const		side		= right_of(ray).mul(s_half_width);
	float const			side_range	= near_side + 2.f*s_half_width;
	float const			left_side	= picker.pick(Fvector().sub(eyes, side), ray, side_range);
	float const			right_side	= picker.pick(Fvector().add(eyes, side), ray, side_range);
	if (_max(left_side, right_side) >= side_range)
		return			ray;

	Fvector const		across		= right_of(Fvector(side).mul(2.f).mad(ray, right_side - left_side)).normalize().invert();
	return				across.dotproduct(ray) > s_min_side_cos ? across : ray;
}

// the place that he begins from, its height is that of the floor there
static bool find_floor(solid_picker& picker, Fvector& position)
{
	static const float	s_look_height = .7f;
	float const			floor		= s_look_height - picker.pick(above(position, s_look_height), s_down, 2.f*s_look_height);
	position.y			+= floor;
	return				_abs(floor) <= s_floor_difference;
}

bool smart_cover::find_hurdle(Fvector const& position, Fvector const& target, float speed, CObject* object, hurdle& result)
{
	static const float	s_look_distance = 6.f;
	static const float	s_tall_height = 1.5f;		// nobody jumps over such a thing

	Fvector				ray			= Fvector().sub(target, position);
	ray.y				= 0.f;
	float const			range		= _min(ray.magnitude(), s_look_distance);
	if (range < EPS_L)
		return			false;
	ray.normalize		();

	solid_picker		picker(object);
	Fvector const		knee		= above(position, s_knee_height);
	float const			near_side	= picker.pick(knee, ray, range);
	if (near_side >= range)
		return			false;

	// most often it is a real wall
	if (picker.pick(above(position, s_tall_height), ray, near_side + s_body_radius) < near_side + s_body_radius)
		return			false;

	// he jumps from where he is if he can, otherwise he has to run up
	Fvector const		direction	= across_side(picker, knee, ray, near_side);
	if (find_near_hurdle(position, direction, speed, object, result))
		return			true;

	Fvector				start		= Fvector().mad(position, ray, near_side).mad(direction, -s_run_up);
	return				find_floor(picker, start) && find_near_hurdle(start, direction, speed, object, result);
}

// it does not move under the one who stands on it
static bool is_steady(CObject* thing)
{
	static const float	s_min_mass = 150.f, s_min_radius = 1.2f;	// a container weighs little, but it is broad
	CPhysicsShellHolder*	holder	= smart_cast<CPhysicsShellHolder*>(thing);
	return				!thing || (holder && holder->PPhysicsShell() && ((holder->PPhysicsShell()->getMass() >= s_min_mass) || (holder->Radius() >= s_min_radius)));
}

bool smart_cover::find_ledge(Fvector const& position, Fvector const& direction, float range, float min_height, CObject* object, hurdle& result)
{
	static const float	s_look_height = .8f;		// everything that is high enough is higher than that
	static const float	s_max_height = 1.8f;
	static const float	s_eyes_height = 2.2f;
	static const float	s_top_start = .1f, s_top_finish = .9f, s_top_step = .2f;	// from its near side, he stands in the middle of it
	static const float	s_top_half_width = .3f;
	static const float	s_max_top_difference = .12f;
	static const float	s_body_heights[] = { .5f, 1.2f, 1.9f };		// over the top, nothing is in his way there

	IKinematicsAnimated*	animated	= smart_cast<IKinematicsAnimated*>(object->Visual());
	if (!animated || !climb_motion(*animated, min_height) || !run_up_motion(*animated))
		return			false;

	solid_picker		picker(object);
	Fvector const		eyes		= above(position, s_look_height);
	float const			near_side	= picker.pick(eyes, direction, range);
	if (near_side >= range)
		return			false;

	Fvector const		across		= across_side(picker, eyes, direction, near_side);
	result.m_start.mad	(position, direction, near_side).mad(across, -s_climb_run_up);
	if (!find_floor(picker, result.m_start) || !valid_finish(result.m_start))
		return			false;

	auto				height		= [&](float way, float offset) { return surface_height(picker, result.m_start, across, s_climb_run_up + way, offset, s_eyes_height); };
	float const			top			= height(s_climb_length - s_climb_run_up, 0.f);
	if ((top < min_height) || (top > s_max_height))
		return			false;
	for (float way = s_top_start; way < s_top_finish + EPS_L; way += s_top_step)
		for (float offset : { 0.f, s_top_half_width, -s_top_half_width })
			if ((_abs(height(way, offset) - top) > s_max_top_difference) || !is_steady(picker.object()))
				return	false;

	// on the way up and there
	float const			length		= s_climb_run_up + s_top_finish;
	if (!picker.free(above(result.m_start, s_look_height), above(result.m_start, top + s_body_heights[2])))
		return			false;
	for (float body_height : s_body_heights)
		for (float offset : { s_top_half_width, -s_top_half_width })
			if (picker.pick(Fvector().mad(above(result.m_start, top + body_height), right_of(across), offset), across, length) < length)
				return	false;

	result.m_motion		= hurdle::eMotionClimb;
	result.m_description	= 0;
	result.m_finish.mad	(above(result.m_start, top), across, s_climb_length);
	result.m_landing	= result.m_finish;
	result.m_start_time	= 0.f;
	result.m_finish_time	= s_climb_finish_time;
	result.m_run_up		= 0.f;
	result.m_speed		= 0.f;
	result.m_animation_speed	= 1.f;
	result.m_lift		= top;
	result.m_movable	= false;
	return				!occupied(result.m_start, across, s_climb_length, object);
}

bool smart_cover::find_jump_down(Fvector const& position, Fvector const& landing, CObject* object, hurdle& result)
{
	static const float	s_step = .35f;				// after it, if there is room

	Fvector const		way			= Fvector().set(landing.x - position.x, 0.f, landing.z - position.z);
	float const			length		= way.magnitude();
	if (length < EPS_L)
		return			false;

	solid_picker		picker(object);
	Fvector const		direction	= Fvector(way).div(length);
	float				floor;
	result.m_motion		= hurdle::eMotionJumpDown;
	result.m_description	= 0;
	result.m_start		= position;
	result.m_landing	= landing;
	result.m_finish		= landing;
	if (can_land(picker, landing, direction, s_step, floor))
		result.m_finish.mad	(above(landing, floor), direction, s_step);
	if (!valid_finish(result.m_finish))
		result.m_finish	= landing;
	result.m_start_time	= s_jump_down_start_time;
	result.m_finish_time	= s_finish_time;
	result.m_run_up		= 0.f;
	result.m_speed		= 0.f;
	result.m_animation_speed	= 1.f;
	result.m_lift		= 0.f;
	result.m_movable	= false;
	return				!occupied(position, direction, length, object);
}
