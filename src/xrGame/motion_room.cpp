#include "stdafx.h"
#include "motion_room.h"
#include "level.h"
#include "entity_alive.h"
#include "../xrEngine/bone.h"
#include "../xrEngine/gamemtllib.h"
#include "../xrEngine/SkeletonMotions.h"
#include "../xrEngine/SkeletonMotionDefs.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"

using namespace motion_room;

static const float	s_turn_step			= PI_DIV_6;
static const float	s_wall_depth		= .05f;		// the clothes, the cheek and the elbows give way
static const float	s_floor_depth		= .1f;		// a knee and a foot go into the floor by so much in many motions
static const float	s_max_start_depth	= .2f;		// he may lean on a wall when he begins
static const u32	s_max_count			= 16;		// of the attempts in a frame, then nobody looks for anything better

//////////////////////////////////////////////////////////////////////////
// shape
//////////////////////////////////////////////////////////////////////////

static const u32	s_moment_keys		= 3;		// from one moment to the next
static const float	s_support_height	= .06f;		// over the floor, what is lower rests on it
static const float	s_support_distance	= .25f;		// two of them are one if they are nearer

static Fmatrix key_transform(CMotion const& motion, u32 key)
{
	CKeyQR const&		rotation	= motion._keysR[motion.test_flag(flRKeyAbsent) ? 0 : key];
	Fvector				place		= motion._initT;
	if (motion.test_flag(flTKeyPresent)) {
		if (motion.test_flag(flTKey16IsBit)) {
			CKeyQT16 const&	shift	= motion._keysT16[key];
			place.add		(Fvector().set(float(shift.x1), float(shift.y1), float(shift.z1)).mul(motion._sizeT));
		}
		else {
			CKeyQT8 const&	shift	= motion._keysT8[key];
			place.add		(Fvector().set(float(shift.x1), float(shift.y1), float(shift.z1)).mul(motion._sizeT));
		}
	}
	return				Fmatrix().mk_xform(Fquaternion().set(float(rotation.w), float(rotation.x), float(rotation.y), float(rotation.z)).normalize(), place);
}

static void lay_out(IKinematics& kinematics, IKinematicsAnimated& animated, MotionID motion, u32 key, u16 bone, Fmatrix const& parent, xr_vector<Fmatrix>& result)
{
	result[bone].mul_43	(parent, key_transform(*animated.LL_GetMotion(motion, bone), key));
	for (CBoneData* child : kinematics.LL_GetData(bone).children)
		lay_out			(kinematics, animated, motion, key, child->GetSelfID(), result[bone], result);
}

// a box is a capsule along its longest side, so thick as the other two are on the average
static bool bone_capsule(SBoneShape const& bone, Fmatrix const& transform, capsule& result)
{
	Fvector				center, axis;
	switch (bone.type) {
	case SBoneShape::stBox: {
		Fvector const&	size		= bone.box.m_halfsize;
		u32 const		longest		= size.x >= _max(size.y, size.z) ? 0 : (size.y >= size.z ? 1 : 2);
		Fmatrix			box;
		bone.box.xform_get	(box);
		center			= box.c;
		axis			= longest == 0 ? box.i : (longest == 1 ? box.j : box.k);
		result.m_radius	= .5f*(size.x + size.y + size.z - size[longest]);
		axis.mul		(_max(size[longest] - result.m_radius, 0.f));
		break;
	}
	case SBoneShape::stSphere:
		center			= bone.sphere.P;
		axis.set		(0.f, 0.f, 0.f);
		result.m_radius	= bone.sphere.R;
		break;
	case SBoneShape::stCylinder:
		center			= bone.cylinder.m_center;
		result.m_radius	= bone.cylinder.m_radius;
		axis.mul		(bone.cylinder.m_direction, _max(.5f*bone.cylinder.m_height - result.m_radius, 0.f));
		break;
	default:
		return			false;
	}

	transform.transform_tiny	(result.m_start, Fvector().sub(center, axis));
	transform.transform_tiny	(result.m_finish, Fvector().add(center, axis));
	return				true;
}

// a rifle as CWeapon::UpdateXForm holds it, from the right hand to the left one and farther
static capsule weapon_capsule(IKinematics& kinematics, xr_vector<Fmatrix> const& bones)
{
	static const float	s_min_grip = .12f, s_max_grip = .6f, s_length = .66f, s_height = .04f, s_radius = .04f;

	capsule				result;
	result.m_start.set	(0.f, 0.f, 0.f);
	result.m_finish		= result.m_start;
	result.m_radius		= 0.f;
	u16 const			right		= kinematics.LL_BoneID("bip01_r_finger1"), left = kinematics.LL_BoneID("bip01_l_finger1");
	if ((right == BI_NONE) || (left == BI_NONE))
		return			result;

	Fvector				barrel		= Fvector().sub(bones[left].c, bones[right].c);
	float const			grip		= barrel.magnitude();
	if ((grip < s_min_grip) || (grip > s_max_grip))
		return			result;

	result.m_start		= bones[right].c;
	result.m_start.y	+= s_height;
	result.m_finish.mad	(result.m_start, barrel.div(grip), s_length);
	result.m_radius		= s_radius;
	return				result;
}

static void add_support(xr_vector<Fvector>& supports, Fvector const& position, float radius)
{
	if (position.y - radius > s_support_height)
		return;

	Fvector const		support		= Fvector().set(position.x, 0.f, position.z);
	if (std::none_of(supports.begin(), supports.end(), [&](Fvector const& other) { return other.distance_to(support) < s_support_distance; }))
		supports.push_back	(support);
}

static shape calc_shape(IKinematics& kinematics, MotionID motion)
{
	IKinematicsAnimated&	animated	= *smart_cast<IKinematicsAnimated*>(&kinematics);
	u16 const			root		= kinematics.LL_GetBoneRoot();
	u32 const			last		= animated.LL_GetMotion(motion, root)->get_count() - 1;

	shape				result;
	result.m_length		= animated.LL_GetMotion(motion, root)->GetLength();
	result.m_radius		= 0.f;
	result.m_bottom		= flt_max;
	result.m_top		= -flt_max;
	auto				extend		= [&](Fvector const& position, float radius) {
		result.m_radius	= _max(result.m_radius, _sqrt(_sqr(position.x) + _sqr(position.z)) + radius);
		result.m_bottom	= _min(result.m_bottom, position.y - radius);
		result.m_top	= _max(result.m_top, position.y + radius);
	};

	xr_vector<Fmatrix>	bones(kinematics.LL_BoneCount(), Fidentity);
	for (u32 key = 0;; key = _min(key + s_moment_keys, last)) {
		lay_out			(kinematics, animated, motion, key, root, Fidentity, bones);

		result.m_moments.push_back(moment());
		moment&			now			= result.m_moments.back();
		now.m_time		= float(key)*SAMPLE_SPF;
		for (u16 i = 0, n = kinematics.LL_BoneCount(); i < n; ++i) {
			capsule		part;
			if (!bone_capsule(kinematics.LL_GetData(i).shape, bones[i], part))
				continue;

			now.m_body.push_back	(part);
			for (Fvector const& end : { part.m_start, part.m_finish }) {
				extend		(end, part.m_radius);
				add_support	(now.m_supports, end, part.m_radius);
			}
		}
		now.m_weapon	= weapon_capsule(kinematics, bones);
		if (key == last)
			return		result;
	}
}

shape const& motion_room::get_shape(CObject& object, MotionID motion)
{
	static xr_map<std::pair<shared_str, u32>, shape>	s_shapes;	// by the models

	std::pair<shared_str, u32> const	id(object.cNameVisual(), motion.val);
	auto const			found		= s_shapes.find(id);
	if (found != s_shapes.end())
		return			found->second;

	return				s_shapes.insert(std::make_pair(id, calc_shape(*object.Visual()->dcast_PKinematics(), motion))).first->second;
}

// the foot that stands goes back under the body
static Fvector calc_step(IKinematics& kinematics, MotionID motion)
{
	static const float	s_max_height = .035f;	// over the lowest place of the foot

	IKinematicsAnimated&	animated	= *smart_cast<IKinematicsAnimated*>(&kinematics);
	u16 const			root		= kinematics.LL_GetBoneRoot();
	xr_vector<Fmatrix>	bones(kinematics.LL_BoneCount(), Fidentity);
	xr_vector<float>	ways[2];				// by x and by z, from key to key
	for (LPCSTR name : { "bip01_l_foot", "bip01_r_foot" }) {
		u16 const		foot		= kinematics.LL_BoneID(name);
		if (foot == BI_NONE)
			return		Fvector().set(0.f, 0.f, 0.f);

		xr_vector<Fvector>	places;
		float			lowest		= flt_max;
		for (u32 key = 0, count = animated.LL_GetMotion(motion, root)->get_count(); key < count; ++key) {
			lay_out		(kinematics, animated, motion, key, root, Fidentity, bones);
			places.push_back	(bones[foot].c);
			lowest		= _min(lowest, bones[foot].c.y);
		}
		for (u32 i = 1; i < places.size(); ++i)
			if (_max(places[i - 1].y, places[i].y) < lowest + s_max_height) {
				ways[0].push_back	(places[i - 1].x - places[i].x);
				ways[1].push_back	(places[i - 1].z - places[i].z);
			}
	}
	if (ways[0].empty())
		return			Fvector().set(0.f, 0.f, 0.f);

	for (xr_vector<float>& way : ways)
		std::nth_element(way.begin(), way.begin() + way.size()/2, way.end());
	return				Fvector().set(ways[0][ways[0].size()/2], 0.f, ways[1][ways[1].size()/2]).mul(1.f/SAMPLE_SPF);
}

Fvector const& motion_room::get_step(CObject& object, MotionID motion)
{
	static xr_map<std::pair<shared_str, u32>, Fvector>	s_steps;	// by the models

	std::pair<shared_str, u32> const	id(object.cNameVisual(), motion.val);
	auto const			found		= s_steps.find(id);
	if (found != s_steps.end())
		return			found->second;

	return				s_steps.insert(std::make_pair(id, calc_step(*object.Visual()->dcast_PKinematics(), motion))).first->second;
}

void motion_room::get_bones(CObject& object, MotionID motion, xr_vector<Fmatrix>& result)
{
	IKinematics&		kinematics	= *object.Visual()->dcast_PKinematics();
	result.assign		(kinematics.LL_BoneCount(), Fidentity);
	lay_out				(kinematics, *object.Visual()->dcast_PKinematicsAnimated(), motion, 0, kinematics.LL_GetBoneRoot(), Fidentity, result);
}

//////////////////////////////////////////////////////////////////////////
// distances
//////////////////////////////////////////////////////////////////////////

static float segments_distance_sqr(Fvector const& start0, Fvector const& finish0, Fvector const& start1, Fvector const& finish1)
{
	Fvector const		way0		= Fvector().sub(finish0, start0);
	Fvector const		way1		= Fvector().sub(finish1, start1);
	Fvector const		offset		= Fvector().sub(start0, start1);
	float const			length0		= way0.square_magnitude(), length1 = way1.square_magnitude();
	float const			along1		= way1.dotproduct(offset);
	float				part0		= 0.f, part1 = 0.f;
	if (length0 <= EPS_S)
		part1			= length1 <= EPS_S ? 0.f : clampr(along1/length1, 0.f, 1.f);
	else {
		float const		along0		= way0.dotproduct(offset);
		if (length1 <= EPS_S)
			part0		= clampr(-along0/length0, 0.f, 1.f);
		else {
			float const	both		= way0.dotproduct(way1);
			float const	cross		= length0*length1 - _sqr(both);
			part0		= cross > EPS_S ? clampr((both*along1 - along0*length1)/cross, 0.f, 1.f) : 0.f;
			part1		= (both*part0 + along1)/length1;
			if ((part1 < 0.f) || (part1 > 1.f)) {
				part1	= clampr(part1, 0.f, 1.f);
				part0	= clampr((both*part1 - along0)/length0, 0.f, 1.f);
			}
		}
	}
	return				Fvector().mad(start0, way0, part0).distance_to_sqr(Fvector().mad(start1, way1, part1));
}

struct wall {
	Fvector				m_points[3];
	Fvector				m_normal;
	Fbox				m_box;

	bool				is_floor	() const	{ return m_normal.y > M_SQRT1_2; }
	float				soft_depth	() const	{ return is_floor() ? s_floor_depth : s_wall_depth; }
	float				height		(Fvector const& position) const	{ return m_normal.dotproduct(Fvector().sub(position, m_points[0])); }	// over its plane

	// is the point over the triangle or under it
	bool				covers		(Fvector const& position) const
	{
		for (u32 i = 0; i < 3; ++i) {
			Fvector const&	start	= m_points[i];
			Fvector const	side	= Fvector().crossproduct(Fvector().sub(m_points[(i + 1) % 3], start), Fvector().sub(position, start));
			if (side.dotproduct(m_normal) < 0.f)
				return	false;
		}
		return			true;
	}
};

// how deep the capsule is in the wall, more than it may be
static float wall_depth(wall const& side, capsule const& part)
{
	float const			start		= side.height(part.m_start), finish = side.height(part.m_finish);
	float const			radius		= part.m_radius - side.soft_depth();
	if ((_min(start, finish) >= radius) || (_max(start, finish) <= -radius))
		return			0.f;

	Fbox				box;
	box.invalidate		();
	box.modify			(part.m_start);
	box.modify			(part.m_finish);
	box.grow			(part.m_radius);
	if (!box.intersect(side.m_box))
		return			0.f;

	// it goes through it
	if ((start < 0.f) != (finish < 0.f)) {
		Fvector const	crossing	= Fvector().lerp(part.m_start, part.m_finish, start/(start - finish));
		if (side.covers(crossing))
			return		radius - _min(start, finish);
	}

	float				distance	= flt_max;
	for (u32 i = 0; i < 3; ++i)
		distance		= _min(distance, _sqrt(segments_distance_sqr(part.m_start, part.m_finish, side.m_points[i], side.m_points[(i + 1) % 3])));
	for (Fvector const& end : { part.m_start, part.m_finish })
		if (side.covers(end))
			distance	= _min(distance, _abs(side.height(end)));
	return				_max(radius - distance, 0.f);
}

// a box with round edges : a crate, a door, a man
struct thing {
	Fmatrix				m_transform;	// from the world
	Fvector				m_half_size;
	float				m_radius;
};

// the same
static float thing_depth(thing const& thing, capsule const& part)
{
	static const u32	s_count = 4;	// of the points along the capsule

	Fvector				start, finish;
	thing.m_transform.transform_tiny	(start, part.m_start);
	thing.m_transform.transform_tiny	(finish, part.m_finish);
	float				result		= 0.f;
	for (u32 i = 0; i <= s_count; ++i) {
		Fvector			point		= Fvector().lerp(start, finish, float(i)/float(s_count));
		Fvector const	outside		= { _abs(point.x) - thing.m_half_size.x, _abs(point.y) - thing.m_half_size.y, _abs(point.z) - thing.m_half_size.z };
		float const		inside		= _min(_max(outside.x, _max(outside.y, outside.z)), 0.f);
		float const		distance	= Fvector().set(_max(outside.x, 0.f), _max(outside.y, 0.f), _max(outside.z, 0.f)).magnitude() + inside;
		result			= _max(result, part.m_radius + thing.m_radius - s_wall_depth - distance);
	}
	return				result;
}

//////////////////////////////////////////////////////////////////////////
// obstacles
//////////////////////////////////////////////////////////////////////////

class obstacles {
	xr_vector<wall>		m_walls;
	xr_vector<thing>	m_things;

	void				add_walls	(Fvector const& center, Fvector const& half_size);
	void				add_things	(Fvector const& center, float radius, CObject* object, CObject const* ignore_object);
	void				add_bones	(CObject& object);
	void				add_man		(CEntityAlive const& man);

public:
						obstacles	(Fvector const& center, Fvector const& half_size, CObject* object, CObject const* ignore_object);
	// how deep the deepest of them is
	float				depth		(xr_vector<capsule> const& parts) const;
	// is there a floor under the position, so far from it at the most
	bool				has_floor	(Fvector const& position, float max_difference) const;
	u32					count		() const	{ return m_walls.size() + m_things.size(); }
};

obstacles::obstacles(Fvector const& center, Fvector const& half_size, CObject* object, CObject const* ignore_object)
{
	add_walls			(center, half_size);
	add_things			(center, half_size.magnitude(), object, ignore_object);
}

void obstacles::add_walls(Fvector const& center, Fvector const& half_size)
{
	static CDB::COLLIDER	s_collider;

	s_collider.box_options	(0);
	s_collider.box_query	(Level().ObjectSpace.GetStaticModel(), center, half_size);
	if (!s_collider.r_count())
		return;

	Fbox				region		= Fbox().setb(center, half_size);
	CDB::TRI const*		triangles	= Level().ObjectSpace.GetStaticTris();
	for (CDB::RESULT const* i = s_collider.r_begin(), * const end = s_collider.r_end(); i != end; ++i) {
		SGameMtl const*	material	= GMLib.GetMaterialByIdx(triangles[i->id].material);
		if (material && material->Flags.is(SGameMtl::flPassable))
			continue;

		wall			side;
		side.m_box.invalidate();
		for (u32 j = 0; j < 3; ++j) {
			side.m_points[j]	= i->verts[j];
			side.m_box.modify	(i->verts[j]);
		}
		if (!region.intersect(side.m_box))
			continue;

		side.m_normal.mknormal_non_normalized	(side.m_points[0], side.m_points[1], side.m_points[2]);
		if (side.m_normal.square_magnitude() < EPS_S*EPS_S)
			continue;

		side.m_normal.normalize	();
		m_walls.push_back(side);
	}
}

void obstacles::add_things(Fvector const& center, float radius, CObject* object, CObject const* ignore_object)
{
	xr_vector<CObject*>	objects;
	Level().ObjectSpace.GetNearest(objects, center, radius, object);
	for (CObject* other : objects) {
		if ((other == ignore_object) || other->H_Parent())
			continue;

		CEntityAlive const*	man		= smart_cast<CEntityAlive const*>(other);
		if (man && man->g_Alive())
			add_man		(*man);
		else {
			CGameObject const*	game_object	= smart_cast<CGameObject const*>(other);
			if (game_object && game_object->is_ai_obstacle())
				add_bones	(*other);
		}
	}
}

void obstacles::add_bones(CObject& object)
{
	IKinematics*		kinematics	= object.Visual() ? object.Visual()->dcast_PKinematics() : 0;
	if (!kinematics)
		return;

	for (u16 i = 0, n = kinematics->LL_BoneCount(); i < n; ++i) {
		SBoneShape const&	shape	= kinematics->LL_GetData(i).shape;
		if (!kinematics->LL_GetBoneVisible(i) || shape.flags.is(SBoneShape::sfNoPhysics))
			continue;

		thing			part;
		part.m_radius	= 0.f;
		Fmatrix			box;
		if (shape.type == SBoneShape::stBox) {
			shape.box.xform_get	(box);
			part.m_half_size	= shape.box.m_halfsize;
		}
		else {
			capsule		round;
			if (!bone_capsule(shape, Fidentity, round))
				continue;

			Fvector		axis		= Fvector().sub(round.m_finish, round.m_start);
			part.m_radius		= round.m_radius;
			part.m_half_size.set(0.f, 0.f, .5f*axis.magnitude());
			box.identity		();
			if (part.m_half_size.z > EPS_L) {
				Fvector	up, right;
				Fvector::generate_orthonormal_basis_normalized	(axis.normalize(), up, right);
				box.set			(right, up, axis, Fvector().set(0.f, 0.f, 0.f));
			}
			box.c.average		(round.m_start, round.m_finish);
		}

		Fmatrix			transform;
		transform.mul_43		(object.XFORM(), kinematics->LL_GetTransform(i));
		transform.mulB_43		(box);
		part.m_transform.invert	(transform);
		m_things.push_back(part);
	}
}

void obstacles::add_man(CEntityAlive const& man)
{
	static const float	s_radius = .25f;

	Fvector				center;
	man.Center			(center);
	thing				body;
	body.m_radius		= s_radius;
	body.m_half_size.set(0.f, _max(center.y - man.Position().y - s_radius, 0.f), 0.f);
	body.m_transform.translate	(Fvector().set(-man.Position().x, -center.y, -man.Position().z));
	m_things.push_back	(body);
}

float obstacles::depth(xr_vector<capsule> const& parts) const
{
	Fbox				body;
	body.invalidate		();
	for (capsule const& part : parts)
		for (Fvector const& end : { part.m_start, part.m_finish })
			body.merge	(Fbox().setb(end, Fvector().set(part.m_radius, part.m_radius, part.m_radius)));

	float				result		= 0.f;
	for (wall const& side : m_walls)
		if (body.intersect(side.m_box))
			for (capsule const& part : parts)
				result	= _max(result, wall_depth(side, part));
	for (thing const& other : m_things)
		for (capsule const& part : parts)
			result		= _max(result, thing_depth(other, part));
	return				result;
}

bool obstacles::has_floor(Fvector const& position, float max_difference) const
{
	return				std::any_of(m_walls.begin(), m_walls.end(), [&](wall const& side) {
		return			side.is_floor() && side.covers(position) && (_abs(side.height(position)/side.m_normal.y) <= max_difference);
	});
}

//////////////////////////////////////////////////////////////////////////
// find_place
//////////////////////////////////////////////////////////////////////////

static capsule moved(capsule const& part, Fmatrix const& transform)
{
	capsule				result;
	transform.transform_tiny	(result.m_start, part.m_start);
	transform.transform_tiny	(result.m_finish, part.m_finish);
	result.m_radius		= part.m_radius;
	return				result;
}

static Fvector turned(Fvector const& direction, float angle)
{
	return				Fvector().set(direction.x*_cos(angle) + direction.z*_sin(angle), 0.f, direction.z*_cos(angle) - direction.x*_sin(angle));
}

// till he meets something, flt_max if he does not
static float free_time(request const& wish, shape const& motion, way const* led, obstacles const& things, Fvector const& direction)
{
	bool const			on_floor	= !fis_zero(wish.m_max_floor_difference) && things.has_floor(wish.m_position, wish.m_max_floor_difference);
	float				max_depth	= wish.m_max_depth;
	float				time		= -1.f;		// of the last moment when he was free
	Fvector				middle;					// of him then
	xr_vector<capsule>	parts;
	for (moment const& now : motion.m_moments) {
		if (now.m_time > wish.m_finish_time)
			break;
		if (now.m_time < wish.m_start_time)
			continue;

		Fmatrix			transform;
		transform.set	(turned(direction, PI_DIV_2), Fvector().set(0.f, 1.f, 0.f), direction, led ? (*led)(now.m_time) : wish.m_position);

		Fbox			body;
		body.invalidate	();
		parts.clear		();
		for (capsule const& part : now.m_body) {
			parts.push_back	(moved(part, transform));
			body.modify	(parts.back().m_start);
			body.modify	(parts.back().m_finish);
		}
		if (wish.m_weapon && !fis_zero(now.m_weapon.m_radius))
			parts.push_back	(moved(now.m_weapon, transform));

		// he does not go through a thin wall from one moment to the next
		bool const		first		= time < 0.f;
		capsule			way;
		body.getcenter	(way.m_finish);
		way.m_start		= first ? way.m_finish : middle;
		way.m_radius	= s_wall_depth;
		middle			= way.m_finish;
		parts.push_back	(way);

		float const		depth		= things.depth(parts);
		if (first)
			max_depth	= _max(max_depth, _min(depth, s_max_start_depth));

		auto			hangs		= [&](Fvector const& support) {
			Fvector		position;
			transform.transform_tiny	(position, support);
			return		!things.has_floor(position, wish.m_max_floor_difference);
		};
		if ((depth > max_depth + EPS_L) || (on_floor && std::any_of(now.m_supports.begin(), now.m_supports.end(), hangs)))
			return		_max(time, 0.f);
		time			= now.m_time;
	}
	return				flt_max;
}

// where he may be while he plays any of the motions, turned as he likes
static Fbox region(request const& wish)
{
	Fbox				result;
	result.invalidate	();
	for (MotionID motion : wish.m_motions) {
		shape const&	volume		= get_shape(*wish.m_object, motion);
		Fbox const		body		= Fbox().set(-volume.m_radius, _min(volume.m_bottom, 0.f) - wish.m_max_floor_difference, -volume.m_radius, volume.m_radius, volume.m_top, volume.m_radius);
		if (wish.m_ways.empty())
			result.merge(Fbox().add(body, wish.m_position));
		for (way const& led : wish.m_ways)
			for (moment const& now : volume.m_moments)
				if ((now.m_time >= wish.m_start_time) && (now.m_time <= wish.m_finish_time))
					result.merge	(Fbox().add(body, led(now.m_time)));
	}
	return				result;
}

static u32& attempt_count()
{
	static u32			s_frame		= u32(-1), s_count = 0;
	if (s_frame != Device.dwFrame) {
		s_frame			= Device.dwFrame;
		s_count			= 0;
	}
	return				s_count;
}

static LPCSTR PROBE_name(request const& wish, MotionID motion) { accel_map* names = const_cast<shared_motions&>(wish.m_object->Visual()->dcast_PKinematicsAnimated()->LL_MotionsSlot(motion.slot)).cycle(); for (auto const& name : *names) if (name.second == motion.idx) return *name.first; return "-"; } // PROBE

bool motion_room::find_place(request const& wish, place& result)
{
	VERIFY				(!wish.m_motions.empty());
	CTimer PROBE_timer; PROBE_timer.Start(); u32 PROBE_count = attempt_count(); // PROBE
	Fbox const			around		= region(wish);
	Fvector				center, half_size;
	around.get_CD		(center, half_size);
	obstacles const		things(center, half_size, wish.m_object, wish.m_ignore_object);

	result.m_motion		= wish.m_motions.front();
	result.m_way		= 0;
	result.m_direction	= wish.m_direction;
	result.m_free_time	= -1.f;
	auto				fits		= [&](MotionID motion, u32 way, Fvector const& direction) {
		++attempt_count	();
		float const		time		= free_time(wish, get_shape(*wish.m_object, motion), wish.m_ways.empty() ? 0 : &wish.m_ways[way], things, direction);
		if (time > result.m_free_time) {
			result.m_motion		= motion;
			result.m_way		= way;
			result.m_direction	= direction;
			result.m_free_time	= time;
		}
		return			time == flt_max;
	};
	auto				any_fits	= [&](Fvector const& direction) {
		for (MotionID motion : wish.m_motions)
			for (u32 way = 0; way < _max(u32(wish.m_ways.size()), 1u); ++way)
				if (fits(motion, way, direction))
					return	true;
		return			false;
	};
	auto				look_round	= [&]() {
		if (any_fits(wish.m_direction))
			return		true;

		for (float turn = s_turn_step; turn < wish.m_max_turn + EPS_L; turn += s_turn_step)
			for (float side : { turn, -turn })
				if ((attempt_count() < s_max_count) && any_fits(turned(wish.m_direction, side)))
					return	true;
		return			false;
	};

	bool const			found		= look_round() || (result.m_free_time >= wish.m_min_time);
	Msg("PROBE_ROOM %s %s : %s, turned by %.0f, free for %.2f of %.2f s, %d attempts, %d walls and things, %.2f ms", *wish.m_object->cName(), PROBE_name(wish, wish.m_motions.front()), found ? PROBE_name(wish, result.m_motion) : "no room", rad2deg(angle_difference(result.m_direction.getH(), wish.m_direction.getH())), _min(result.m_free_time, get_shape(*wish.m_object, result.m_motion).m_length), get_shape(*wish.m_object, result.m_motion).m_length, attempt_count() - PROBE_count, things.count(), PROBE_timer.GetElapsed_sec()*1000.f); // PROBE
	return				found;
}
