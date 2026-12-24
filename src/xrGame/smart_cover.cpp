#include "stdafx.h"
#include "smart_cover.h"
#include "level.h"
#include "../xrEngine/gamemtllib.h"
#include "../Include/xrRender/KinematicsAnimated.h"

using namespace smart_cover;

static const float	s_wall_distance		= 1.5f;		// from a cover point to its wall
static const float	s_back_distance		= .35f;		// from the wall to the one who has his back to it
static const float	s_side_step			= .1f;
static const int	s_side_step_count	= 10;		// in both directions
static const float	s_floor_difference	= .4f;
static const float	s_fov_cos			= .8f;		// how far the barrel can be turned from the straight direction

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

description::description(CInifile& config, LPCSTR id) :
	m_id				(id),
	m_hidden			(config.r_float(id, "hidden")),
	m_leaned			(config.r_float(id, "leaned")),
	m_crouch			(!!config.r_bool(id, "crouch"))
{
	read_heights		(config, id, "closed", m_closed);
	read_heights		(config, id, "open", m_open);
}

shared_str description::motion_name(LPCSTR action) const
{
	string128			name;
	sprintf_s			(name, "%s_%s_0", m_id.c_str(), action);
	return				name;
}

MotionID description::motion(IKinematicsAnimated& animated, LPCSTR action) const
{
	return				animated.ID_Cycle_Safe(motion_name(action));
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
	for (CInifile::SectCIt i = section.Data.begin(); i != section.Data.end(); ++i)
		m_descriptions.push_back(description(config, i->first.c_str()));
}

storage const& storage::instance()
{
	static storage const	s_storage;
	return				s_storage;
}

//////////////////////////////////////////////////////////////////////////
// loophole
//////////////////////////////////////////////////////////////////////////

Fvector loophole::point(float offset, float height) const
{
	return				Fvector().set(m_position.x + m_direction.z*offset, m_position.y + height, m_position.z - m_direction.x*offset);
}

bool loophole::in_fov(Fvector const& position) const
{
	Fvector				direction	= Fvector().sub(position, m_position);
	direction.y			= 0.f;
	return				direction.dotproduct(m_direction) > s_fov_cos*direction.magnitude();
}

// what is solid : grass, bushes and wire nets are not
struct solid_params {
	float				m_range;
	CDB::TRI const*		m_triangle;
};

static BOOL solid_callback(collide::rq_result& result, LPVOID params)
{
	solid_params&		solid		= *static_cast<solid_params*>(params);
	solid.m_triangle	= 0;
	if (!result.O) {
		solid.m_triangle			= Level().ObjectSpace.GetStaticTris() + result.element;
		SGameMtl const*	material	= GMLib.GetMaterialByIdx(solid.m_triangle->material);
		if (material->Flags.is(SGameMtl::flPassable) || (material->fVisTransparencyFactor > .5f))
			return		TRUE;
	}
	solid.m_range		= result.range;
	return				FALSE;
}

class solid_picker {
	collide::rq_results	m_results;
	CObject*			m_ignore_object;

public:
	explicit			solid_picker(CObject* ignore_object) : m_ignore_object(ignore_object) {}

	// the distance to the nearest solid thing, range if there is none
	float				pick		(Fvector const& start, Fvector const& direction, float range, collide::rq_target target = collide::rqtStatic, CDB::TRI const** triangle = 0)
	{
		solid_params	solid		= { range, 0 };
		m_results.r_clear();
		Level().ObjectSpace.RayQuery(m_results, collide::ray_defs(start, direction, range, 0, target), solid_callback, &solid, NULL, m_ignore_object);
		if (triangle)
			*triangle	= (solid.m_range < range) ? solid.m_triangle : 0;
		return			solid.m_range;
	}

	bool				free		(Fvector const& start, Fvector const& finish, float gap = 0.f, collide::rq_target target = collide::rqtStatic)
	{
		Fvector			direction	= Fvector().sub(finish, start);
		float const		range		= direction.magnitude() - gap;
		return			(range <= EPS_L) || (pick(start, direction.normalize(), range, target) >= range);
	}
};

// does the pose fit where the loophole is : the wall covers him, the way to the enemy is free when he leans out
static bool fits(solid_picker& picker, loophole const& place, Fvector const& enemy_position)
{
	description const&	pose		= *place.m_description;
	for (float height : pose.m_closed)
		if (picker.pick(place.point(pose.m_hidden, height), place.m_direction, .8f) >= .8f)
			return		false;

	if (_abs(pose.m_leaned - pose.m_hidden) > .3f) {
		float const		side		= pose.m_leaned > 0.f ? 1.f : -1.f;
		float const		range		= _abs(pose.m_leaned) + .25f;
		if (picker.pick(place.point(0.f, .8f), Fvector().set(place.m_direction.z*side, 0.f, -place.m_direction.x*side), range, collide::rqtStatic) < range)
			return		false;

		Fvector const	down		= Fvector().set(0.f, -1.f, 0.f);
		if (_abs(picker.pick(place.point(pose.m_leaned, .7f), down, 1.3f) - .7f) > .3f)
			return		false;
	}

	Fvector const		chest		= Fvector().add(enemy_position, Fvector().set(0.f, 1.2f, 0.f));
	for (float height : pose.m_open)
		if (!picker.free(place.point(pose.m_leaned, height), chest, .7f))
			return		false;

	Fvector const		eyes		= Fvector().add(enemy_position, Fvector().set(0.f, 1.6f, 0.f));
	return				!picker.free(place.point(pose.m_hidden, pose.m_closed.back() - .1f), eyes, .5f);
}

loophole smart_cover::best_loophole(Fvector const& position, Fvector const& enemy_position, CObject* ignore_object)
{
	solid_picker		picker(ignore_object);
	Fvector const		down		= Fvector().set(0.f, -1.f, 0.f);
	Fvector				to_enemy	= Fvector().sub(enemy_position, position);
	to_enemy.y			= 0.f;
	if (to_enemy.magnitude() < EPS_L)
		return			loophole();
	to_enemy.normalize	();

	xr_vector<Fvector>	directions;
	xr_vector<loophole>	places;		// a place for every pose that fits, the poses take turns
	for (int k = 0; k < 16; ++k) {
		Fvector const	ray			= Fvector().setHP(k*PI/8.f, 0.f);
		if (ray.dotproduct(to_enemy) < .1f)
			continue;

		CDB::TRI const*	triangle;
		float const		range		= picker.pick(Fvector().set(position.x, position.y + .7f, position.z), ray, s_wall_distance, collide::rqtStatic, &triangle);
		if (!triangle)
			continue;

		Fvector const*	vertices	= Level().ObjectSpace.GetStaticVerts();
		Fvector			direction	= Fvector().mknormal(vertices[triangle->verts[0]], vertices[triangle->verts[1]], vertices[triangle->verts[2]]);
		if (_abs(direction.y) > .5f)
			continue;
		direction.y		= 0.f;
		direction.normalize();
		if (direction.dotproduct(ray) < 0.f)
			direction.invert();
		if ((direction.dotproduct(ray) < .7f) || (direction.dotproduct(to_enemy) < s_fov_cos))
			continue;
		if (std::find_if(directions.begin(), directions.end(), [&direction](Fvector const& other) { return other.dotproduct(direction) > .95f; }) != directions.end())
			continue;
		directions.push_back(direction);

		loophole		place;
		place.m_position			= Fvector().mad(position, ray, range).mad(direction, -s_back_distance);
		place.m_direction			= direction;
		loophole const	middle		= place;
		for (description const& pose : storage::instance().descriptions()) {
			place.m_description		= &pose;
			for (int step = 0; step <= 2*s_side_step_count; ++step) {
				float const	offset	= ((step & 1) ? 1.f : -1.f)*float((step + 1)/2)*s_side_step;
				place.m_position	= middle.point(offset, .7f);
				float const	floor	= .7f - picker.pick(place.m_position, down, 1.3f);
				if (_abs(floor) > s_floor_difference)
					continue;
				place.m_position.y	+= floor - .7f;
				if (!fits(picker, place, enemy_position))
					continue;
				if (picker.free(Fvector().set(position.x, position.y + .7f, position.z), place.point(0.f, .7f), 0.f, collide::rqtBoth))
					places.push_back(place);
				break;
			}
		}
	}

	return				places.empty() ? loophole() : places[::Random.randI(places.size())];
}
