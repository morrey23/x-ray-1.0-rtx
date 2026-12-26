#include "stdafx.h"
#include "weapon_room.h"
#include "../xrEngine/bone.h"
#include "../xrEngine/xr_object.h"
#include "../xrEngine/EnnumerateVertices.h"
#include "../Include/xrRender/Kinematics.h"

using namespace weapon_room;

static const float	s_slice				= .04f;		// along a bone and along the barrel
static const int	s_sectors			= 24;
static const float	s_grain				= .015f;	// between the points that a triangle of the skin is measured by
static const float	s_cell				= .04f;		// one point for so much of the weapon

static const float	s_max_shift			= .12f;
static const float	s_shift_step		= .015f;
static const float	s_depth				= .01f;		// the clothes give way
static const float	s_shoulder_depth	= .05f;		// to the stock
static const float	s_back_depth		= .03f;		// the strap pulls it to the back
static const float	s_shoulder_radius	= .2f;
static const float	s_aim_distance		= .33f;		// from the head to the line of the weapon
static const float	s_turn_factor		= .02f;		// metres for a radian
static const float	s_strict_turn_factor	= .1f;	// his eye must stay behind the barrel, and what is on the back hangs behind it and not beside the arm

//////////////////////////////////////////////////////////////////////////
// skin and surface
//////////////////////////////////////////////////////////////////////////

struct vertices_collector : public SEnumVerticesCallback {
	xr_vector<Fvector>&	m_result;

						vertices_collector	(xr_vector<Fvector>& result) : m_result(result)	{}
	virtual void		operator ()			(Fvector const& vertex)							{ m_result.push_back(vertex); }
};

// points of the triangles, the distance between them is not longer than that
template <typename action_type>
static void for_each_point(xr_vector<Fvector> const& triangles, float distance, action_type const& action)
{
	for (u32 i = 0; i + 2 < triangles.size(); i += 3) {
		Fvector const*	corners		= &triangles[i];
		float const		longest		= _max(corners[0].distance_to(corners[1]), _max(corners[1].distance_to(corners[2]), corners[2].distance_to(corners[0])));
		int const		count		= _max(iCeil(longest/distance), 1);
		for (int a = 0; a <= count; ++a)
			for (int b = 0; b <= count - a; ++b) {
				Fvector	point		= Fvector().mul(corners[0], float(a));
				point.mad			(corners[1], float(b)).mad(corners[2], float(count - a - b)).div(float(count));
				action	(point);
			}
	}
}

// they are not equal, but there is no need of a tangent
static int sector(float y, float z)
{
	float const			sum			= _abs(y) + _abs(z);
	if (sum < EPS_S)
		return			0;

	float const			turn		= y >= 0.f ? 1.f + z/sum : 3.f - z/sum;
	return				clampr(iFloor(turn*float(s_sectors)/4.f), 0, s_sectors - 1);
}

static bool calc_skin(IKinematics& kinematics, LPCSTR name, skin& result)
{
	result.m_bone		= kinematics.LL_BoneID(name);
	if (result.m_bone == BI_NONE)
		return			false;

	xr_vector<Fvector>	triangles;
	vertices_collector	collector(triangles);
	kinematics.EnumBoneVertices	(collector, result.m_bone);
	if (triangles.empty())
		return			false;

	int					last		= -0x7fffffff;
	result.m_first		= 0x7fffffff;
	result.m_max_radius	= 0.f;
	Fmatrix const&		to_bone		= kinematics.LL_GetData(result.m_bone).m2b_transform;
	for (Fvector& vertex : triangles) {
		to_bone.transform_tiny	(vertex);
		result.m_first	= _min(result.m_first, iFloor(vertex.x/s_slice));
		last			= _max(last, iFloor(vertex.x/s_slice));
	}
	result.m_count		= last - result.m_first + 1;
	result.m_radii.assign	(result.m_count*s_sectors, 0.f);
	for_each_point		(triangles, s_grain, [&](Fvector const& point) {
		float&			radius		= result.m_radii[clampr(iFloor(point.x/s_slice) - result.m_first, 0, result.m_count - 1)*s_sectors + sector(point.y, point.z)];
		radius			= _max(radius, _sqrt(_sqr(point.y) + _sqr(point.z)));
		result.m_max_radius	= _max(result.m_max_radius, radius);
	});
	return				true;
}

xr_vector<skin> const& weapon_room::get_skin(CObject& owner)
{
	static xr_map<shared_str, xr_vector<skin>>	s_skins;	// by the models

	auto const			found		= s_skins.find(owner.cNameVisual());
	if (found != s_skins.end())
		return			found->second;

	// the arms go with the weapon or swing, it would swing with them
	static LPCSTR const	s_bones[]	= { "bip01_pelvis", "bip01_spine", "bip01_spine1", "bip01_spine2", "bip01_neck", "bip01_head", "bip01_l_thigh", "bip01_r_thigh" };
	xr_vector<skin>&	result		= s_skins[owner.cNameVisual()];
	IKinematics&		kinematics	= *owner.Visual()->dcast_PKinematics();
	skin				part;
	for (LPCSTR name : s_bones)
		if (calc_skin(kinematics, name, part))
			result.push_back	(part);
	return				result;
}

static surface calc_surface(IKinematics& kinematics)
{
	xr_vector<Fvector>	triangles;
	vertices_collector	collector(triangles);
	for (u16 i = 0, n = kinematics.LL_BoneCount(); i < n; ++i)
		if (kinematics.LL_GetBoneVisible(i))
			kinematics.EnumBoneVertices	(collector, i);

	struct cell { Fvector m_sum; float m_count; };
	xr_map<u32, cell>	cells;
	xr_map<int, Fvector2>	heights;
	for_each_point		(triangles, .5f*s_cell, [&](Fvector const& point) {
		auto			index		= [](float value) { return u32(iFloor(value/s_cell + .5f) + 512) & 1023; };
		cell&			place		= cells.insert(std::make_pair(index(point.x) | (index(point.y) << 10) | (index(point.z) << 20), cell{ { 0.f, 0.f, 0.f }, 0.f })).first->second;
		place.m_sum.add	(point);
		place.m_count	+= 1.f;

		Fvector2&		height		= heights.insert(std::make_pair(iFloor(point.z/s_slice), Fvector2().set(flt_max, -flt_max))).first->second;
		height.x		= _min(height.x, point.y);
		height.y		= _max(height.y, point.y);
	});

	surface				result;
	result.m_first		= heights.empty() ? 0 : heights.begin()->first;
	for (auto const& i : cells)
		result.m_points.push_back	(Fvector().div(i.second.m_sum, i.second.m_count));
	for (auto const& i : heights) {
		result.m_heights.resize	(i.first - result.m_first, Fvector2().set(flt_max, -flt_max));
		result.m_heights.push_back	(i.second);
	}
	return				result;
}

bool surface::get_heights(float along, Fvector2& result) const
{
	int const			slice		= iFloor(along/s_slice) - m_first;
	if ((slice < 0) || (slice >= int(m_heights.size())) || (m_heights[slice].x > m_heights[slice].y))
		return			false;

	result				= m_heights[slice];
	return				true;
}

surface const& weapon_room::get_surface(CObject& weapon)
{
	static xr_map<std::pair<shared_str, u64>, surface>	s_surfaces;	// by the models and by what is on them

	IKinematics&		kinematics	= *weapon.Visual()->dcast_PKinematics();
	std::pair<shared_str, u64> const	id(weapon.cNameVisual(), kinematics.LL_GetBonesVisible());
	auto const			found		= s_surfaces.find(id);
	if (found != s_surfaces.end())
		return			found->second;

	return				s_surfaces.insert(std::make_pair(id, calc_surface(kinematics))).first->second;
}

//////////////////////////////////////////////////////////////////////////
// contact
//////////////////////////////////////////////////////////////////////////

contact::contact(CObject& owner, CObject& weapon, Fmatrix const& place, bool strapped)
{
	IKinematics&		kinematics	= *owner.Visual()->dcast_PKinematics();
	auto				bone		= [&](LPCSTR name) -> Fmatrix const& { return kinematics.LL_GetTransform(kinematics.LL_BoneID(name)); };
	Fvector const		shoulder	= bone("bip01_r_upperarm").c;
	m_right.sub			(shoulder, bone("bip01_l_upperarm").c).normalize_safe();
	m_forward.crossproduct	(m_right, bone("bip01_spine2").i).normalize_safe();
	m_turn_factor		= s_turn_factor;
	Fvector const		head		= Fvector().sub(bone("bip01_head").c, place.c);
	if (strapped) {
		m_forward.invert	();
		m_turn_factor	= s_strict_turn_factor;
	}
	else if (Fvector().mad(head, place.k, -head.dotproduct(place.k)).magnitude() < s_aim_distance) {
		m_forward		= place.k;
		m_right.mad		(m_forward, -m_right.dotproduct(m_forward)).normalize_safe();
		m_turn_factor	= s_strict_turn_factor;
	}
	m_up.crossproduct	(m_forward, m_right);

	xr_vector<Fvector> const&	points	= get_surface(weapon).m_points;
	xr_vector<skin> const&	skins	= get_skin(owner);
	m_parts.reserve		(skins.size());
	m_points.reserve	(2*points.size());
	for (skin const& i : skins) {
		part			now;
		now.m_skin		= &i;
		now.m_count		= 0;
		now.m_inverse.invert	(kinematics.LL_GetTransform(i.m_bone));
		Fmatrix const	to_bone		= Fmatrix().mul_43(now.m_inverse, place);
		float const		low			= float(i.m_first)*s_slice - s_max_shift, high = float(i.m_first + i.m_count)*s_slice + s_max_shift, radius_sqr = _sqr(i.m_max_radius + s_max_shift);
		for (Fvector const& vertex : points) {
			point		local;
			to_bone.transform_tiny	(local.m_position, vertex);
			if ((local.m_position.x < low) || (local.m_position.x > high) || (_sqr(local.m_position.y) + _sqr(local.m_position.z) > radius_sqr))
				continue;

			Fvector		position;
			place.transform_tiny	(position, vertex);
			local.m_allowed	= strapped ? s_back_depth : (position.distance_to_sqr(shoulder) < _sqr(s_shoulder_radius) ? s_shoulder_depth : s_depth);
			m_points.push_back	(local);
			++now.m_count;
		}
		if (now.m_count)
			m_parts.push_back	(now);
	}
}

float contact::depth(Fvector const& shift, float enough) const
{
	float				result		= -s_depth;
	point const*		points		= m_points.empty() ? 0 : &m_points.front();
	for (part const& i : m_parts) {
		skin const&		skin		= *i.m_skin;
		Fvector			local;
		i.m_inverse.transform_dir	(local, shift);
		for (point const* last = points + i.m_count; points != last; ++points) {
			Fvector const	position	= Fvector().add(points->m_position, local);
			int const	slice		= iFloor(position.x/s_slice) - skin.m_first;
			float const	radius_sqr	= _sqr(position.y) + _sqr(position.z);
			if ((slice < 0) || (slice >= skin.m_count) || (radius_sqr >= _sqr(skin.m_max_radius)))
				continue;

			float const	radius		= skin.m_radii[slice*s_sectors + sector(position.y, position.z)];
			if (_sqr(radius) <= radius_sqr)
				continue;

			result		= _max(result, radius - _sqrt(radius_sqr) - points->m_allowed);
			if (result > enough)
				return	result;
		}
	}
	return				result;
}

Fvector contact::way_out(Fvector const& used) const
{
	static const float	s_yaws[]	= { 0.f, -PI/6.f, PI/6.f, -PI/3.f, PI/3.f, -PI_DIV_2, PI_DIV_2 }, s_pitches[] = { 0.f, -PI/6.f, PI/6.f };
	static const float	s_rest_factor = 2.f, s_change_factor = .25f;	// what is worth a metre of the way

	Fvector				result		= { 0.f, 0.f, 0.f };
	if (depth(result) <= 0.f)
		return			result;

	float const			used_length	= used.magnitude();
	if (used_length > EPS_L)
		for (float length = used_length; length < s_max_shift;) {
			length		= _min(length + s_shift_step, s_max_shift);
			result.mul	(used, length/used_length);
			if (depth(result, 0.f) <= 0.f)
				return	result;
		}

	float				best		= flt_max;
	for (float yaw : s_yaws)
		for (float pitch : s_pitches) {
			Fvector		direction	= Fvector().mul(m_forward, _cos(yaw)*_cos(pitch));
			direction.mad	(m_right, _sin(yaw)*_cos(pitch)).mad(m_up, _sin(pitch));

			float		length		= 0.f, rest = flt_max;
			while ((rest > 0.f) && (length < s_max_shift) && (length + m_turn_factor*_abs(yaw) < best)) {
				length	= _min(length + s_shift_step, s_max_shift);
				rest	= depth(Fvector().mul(direction, length), length < s_max_shift ? 0.f : flt_max);
			}
			float const	cost		= length + s_rest_factor*_max(rest, 0.f) + m_turn_factor*_abs(yaw) + s_change_factor*Fvector().mul(direction, length).distance_to(used);
			if (cost >= best)
				continue;

			best		= cost;
			result.mul	(direction, length);
		}
	return				result;
}
