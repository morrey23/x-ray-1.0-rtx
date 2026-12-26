////////////////////////////////////////////////////////////////////////////
//	Module 		: dragged_body.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : A man on his back who is dragged by the collar
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "dragged_body.h"
#include "bone_turn.h"
#include "motion_room.h"
#include "level.h"
#include "ai_space.h"
#include "level_graph.h"
#include "../xrEngine/bone.h"
#include "../Include/xrRender/Kinematics.h"

using namespace StalkerSpace;

static const float	s_stiffness			= 11.f;		// of the spring at the collar, radians a second : a lag of a tenth of a second and a little swing
static const float	s_damping			= .75f;
static const float	s_max_step			= .02f;		// seconds, the spring is not stable with longer ones
static const float	s_max_speed			= 2.5f;		// of the collar
static const float	s_max_lift			= .95f;		// of the length of the back
static const float	s_min_collar_height	= .3f;		// on a slope the one who leads him stands higher or lower
static const float	s_max_collar_height	= .62f;
static const float	s_floor_speed		= 15.f;		// he slides over an edge and does not jump
static const float	s_max_floor_shift	= .5f;		// from one place of him to another, deeper is a hole
static const float	s_hip_width			= .18f;
static const float	s_max_tilt			= PI_DIV_6;
static const float	s_max_leg_angle		= deg2rad(60.f);	// to a side of his back
static const float	s_take_time			= .6f;		// seconds till all of him is led
static const float	s_look_speed		= 1.5f;		// radians a second
static const float	s_max_look_yaw		= PI_DIV_6;
static const float	s_max_look_pitch	= deg2rad(15.f);

static Fvector const	s_up			= { 0.f, 1.f, 0.f };

static Fvector flat(const Fvector &way)
{
	return				(Fvector().set(way.x, 0.f, way.z).normalize_safe());
}

CDraggedBody::CDraggedBody(CObject *object, MotionID motion) :
	m_object			(*object),
	m_skeleton			(*object->Visual()->dcast_PKinematics()),
	m_floor				(object->Position().y),
	m_tilt				(0.f),
	m_yaw				(0.f),
	m_pitch				(0.f),
	m_weight			(0.f)
{
	xr_vector<Fmatrix>	bones;
	motion_room::get_bones	(m_object, motion, bones);
	m_pelvis_bone		= m_skeleton.LL_GetBoneRoot();
	m_neck_bone			= m_skeleton.LL_BoneID("bip01_neck");
	m_rest_pelvis		= bones[m_pelvis_bone].c;
	m_rest_back.sub		(bones[m_neck_bone].c, m_rest_pelvis);

	static LPCSTR const	names[][2] = { { "bip01_l_thigh", "bip01_l_foot" }, { "bip01_r_thigh", "bip01_r_foot" } };
	Fvector				feet[2];
	for (u32 i = 0; i < 2; ++i)
		feet[i]			= bones[m_skeleton.LL_BoneID(names[i][1])].c;
	Fvector				legs = Fvector().average(feet[0], feet[1]).sub(m_rest_pelvis);
	legs.y				= 0.f;
	m_leg_length		= legs.magnitude();
	legs.normalize_safe	();
	for (u32 i = 0; i < 2; ++i) {
		leg				&leg = m_legs[i];
		Fvector const	way = Fvector().sub(feet[i], m_rest_pelvis);
		leg.m_body		= this;
		leg.m_bone		= m_skeleton.LL_BoneID(names[i][0]);
		leg.m_way.sub	(feet[i], bones[leg.m_bone].c);
		leg.m_length	= way.dotproduct(legs);
		leg.m_side		= way.dotproduct(Fvector().crossproduct(s_up, legs));
		leg.m_height	= feet[i].y;
		m_object.XFORM().transform_tiny	(leg.m_place, feet[i]);
	}

	m_object.XFORM().transform_tiny	(m_pelvis, m_rest_pelvis);
	m_object.XFORM().transform_tiny	(m_collar, bones[m_neck_bone].c);
	m_object.XFORM().transform_dir	(m_legs_direction, legs);
	m_velocity.set		(0.f, 0.f, 0.f);
	update_transform	();

	m_skeleton.LL_GetBoneInstance(m_pelvis_bone).set_callback	(bctCustom, &callback_pelvis, this);
	m_skeleton.LL_GetBoneInstance(m_neck_bone).set_callback		(bctCustom, &callback_neck, this);
	for (leg &leg : m_legs)
		m_skeleton.LL_GetBoneInstance(leg.m_bone).set_callback	(bctCustom, &callback_thigh, &leg);
}

// if he has died, the bones belong to the physics
CDraggedBody::~CDraggedBody()
{
	auto				release = [this](u16 bone_id, const void *owner) {
		CBoneInstance	&bone = m_skeleton.LL_GetBoneInstance(bone_id);
		if (bone.callback_param() == owner)
			bone.reset_callback	();
	};
	release				(m_pelvis_bone, this);
	release				(m_neck_bone, this);
	for (const leg &leg : m_legs)
		release			(leg.m_bone, &leg);
	m_skeleton.CalculateBones_Invalidate	();
}

Fvector CDraggedBody::back_direction() const
{
	return				(flat(Fvector().sub(m_collar, m_pelvis)));
}

float CDraggedBody::floor(const Fvector &position) const
{
	Fvector const		start = Fvector().set(position.x, m_floor + s_max_floor_shift, position.z);
	collide::rq_result	result;
	if (!Level().ObjectSpace.RayPick(start, Fvector().set(0.f, -1.f, 0.f), 2.f*s_max_floor_shift, collide::rqtStatic, result, &m_object))
		return			(m_floor);

	return				(start.y - result.range);
}

void CDraggedBody::lead(const Fvector &collar, float time_delta)
{
	Fvector				target = collar;
	float const			ground = floor(m_collar);
	clamp				(target.y, ground + s_min_collar_height, ground + s_max_collar_height);
	for (float rest = time_delta; rest > EPS_S; rest -= s_max_step) {
		float const		step = _min(rest, s_max_step);
		m_velocity.mul	(1.f - _min(2.f*s_damping*s_stiffness*step, 1.f));
		m_velocity.mad	(Fvector().sub(target, m_collar), _sqr(s_stiffness)*step);
		float const		speed = m_velocity.magnitude();
		if (speed > s_max_speed)
			m_velocity.mul	(s_max_speed/speed);
		m_collar.mad	(m_velocity, step);
	}

	Fvector const		trail = flat(Fvector().sub(m_pelvis, m_collar));
	m_floor				+= (floor(m_pelvis) - m_floor)*_min(s_floor_speed*time_delta, 1.f);
	m_pelvis.y			= m_floor + m_rest_pelvis.y;

	float const			length = m_rest_back.magnitude();
	float const			lift = clampr(m_collar.y - m_pelvis.y, -s_max_lift*length, s_max_lift*length);
	m_collar.y			= m_pelvis.y + lift;
	m_pelvis.mad		(Fvector().set(m_collar.x, m_pelvis.y, m_collar.z), trail, _sqrt(_sqr(length) - _sqr(lift)));

	Fvector				heels = Fvector().average(m_legs[0].m_place, m_legs[1].m_place);
	float const			yaw = trail.getH();
	float const			angle = angle_normalize_signed(flat(Fvector().sub(heels, m_pelvis)).getH() - yaw);
	m_legs_direction.setHP	(yaw + clampr(angle, -s_max_leg_angle, s_max_leg_angle), 0.f);
	for (leg &leg : m_legs) {
		leg.m_place.mad	(m_pelvis, m_legs_direction, leg.m_length);
		leg.m_place.mad	(Fvector().crossproduct(s_up, m_legs_direction), leg.m_side);
		leg.m_place.y	= floor(leg.m_place) + leg.m_height;
	}

	// one side of him may be higher
	Fvector const		side = Fvector().crossproduct(s_up, back_direction());
	float const			difference = floor(Fvector().mad(m_pelvis, side, s_hip_width)) - floor(Fvector().mad(m_pelvis, side, -s_hip_width));
	float const			tilt = clampr(atan2f(difference, 2.f*s_hip_width), -s_max_tilt, s_max_tilt);
	m_tilt				+= (tilt - m_tilt)*_min(s_floor_speed*time_delta, 1.f);

	update_transform	();
}

void CDraggedBody::update(bool led, float time_delta)
{
	m_weight			= clampr(m_weight + (led ? time_delta : -time_delta)/s_take_time, 0.f, 1.f);
	update_transform	();
}

float CDraggedBody::look(const Fvector &direction, float time_delta)
{
	float				yaw, pitch;
	direction.getHP		(yaw, pitch);
	yaw					= angle_normalize_signed(yaw - Fvector().invert(back_direction()).getH());

	float const			shift = s_look_speed*time_delta;
	m_yaw				+= clampr(clampr(yaw, -s_max_look_yaw, s_max_look_yaw) - m_yaw, -shift, shift);
	m_pitch				+= clampr(clampr(pitch, -s_max_look_pitch, s_max_look_pitch) - m_pitch, -shift, shift);
	return				(_abs(yaw - m_yaw));
}

void CDraggedBody::update_transform()
{
	Fvector				pelvis, back;
	m_transform.rotateY	(m_rest_back.getH() - back_direction().getH());
	m_transform.transform_dir	(pelvis, m_rest_pelvis);
	m_transform.c.sub	(m_pelvis, pelvis);

	Fmatrix().invert(m_transform).transform_dir	(back, Fvector().sub(m_collar, m_pelvis));
	m_pelvis_turn.identity	();
	bone_turn::turn		(m_pelvis_turn, m_rest_back, back, m_weight);
	bone_turn::rotate	(m_pelvis_turn, back.normalize_safe(), m_tilt*m_weight);

	// the back is higher on a slope, he looks over his feet all the same
	Fvector const		forward = flat(Fvector().invert(m_rest_back));
	Fvector				from;
	m_pelvis_turn.transform_dir	(from, forward);
	m_neck_turn.identity	();
	bone_turn::turn		(m_neck_turn, from, Fvector().setHP(forward.getH() + m_yaw, m_pitch), m_weight);

	m_skeleton.CalculateBones_Invalidate	();
}

static void turn(CBoneInstance *bone, const Fmatrix &rotation)
{
	Fvector const		position = bone->mTransform.c;
	bone->mTransform.mulA_43	(rotation);
	bone->mTransform.c	= position;
}

void CDraggedBody::callback_pelvis(CBoneInstance *bone)
{
	turn				(bone, static_cast<const CDraggedBody*>(bone->callback_param())->m_pelvis_turn);
}

void CDraggedBody::callback_neck(CBoneInstance *bone)
{
	turn				(bone, static_cast<const CDraggedBody*>(bone->callback_param())->m_neck_turn);
}

// the heels lie on the floor behind him
void CDraggedBody::callback_thigh(CBoneInstance *bone)
{
	const leg			&leg = *static_cast<const CDraggedBody::leg*>(bone->callback_param());
	const CDraggedBody	&body = *leg.m_body;
	Fvector				way, place;
	body.m_pelvis_turn.transform_dir	(way, leg.m_way);
	Fmatrix().invert(body.m_transform).transform_tiny	(place, leg.m_place);
	bone_turn::turn		(bone->mTransform, way, place.sub(bone->mTransform.c), body.m_weight);
}

static bool pick(const SBoneShape &shape, const Fvector &start, const Fvector &direction, float &distance)
{
	switch (shape.type) {
	case SBoneShape::stBox:
		return			(shape.box.intersect(start, direction, distance));
	case SBoneShape::stSphere:
		return			(shape.sphere.intersect(start, direction, distance) == Fsphere::rpOriginOutside);
	case SBoneShape::stCylinder:
		return			(shape.cylinder.intersect(start, direction, distance) == Fcylinder::rpOriginOutside);
	default:
		return			(false);
	}
}

// By the strap between his neck and his arm : the palm lies on that very man, his clothes may be thick. The fingers go to him from the shoulder of the one
// who holds him, the palm looks along the way
Fmatrix CDraggedBody::grip(EHand hand, const Fvector &shoulder) const
{
	static LPCSTR const	names[][5] = {
		{ "bip01_neck", "bip01_l_upperarm", "bip01_l_clavicle", "bip01_spine2", "bip01_spine1" },
		{ "bip01_neck", "bip01_r_upperarm", "bip01_r_clavicle", "bip01_spine2", "bip01_spine1" }
	};
	static const float	start_distance = .4f;
	static const float	strap_distance = .07f;		// from the bones, if there are no shapes
	static const float	palm_length = .115f;		// from the wrist to what the hand holds

	m_skeleton.CalculateBones	(TRUE);
	Fvector				neck, arm;
	m_object.XFORM().transform_tiny	(neck, m_skeleton.LL_GetTransform(m_skeleton.LL_BoneID(names[hand][0])).c);
	m_object.XFORM().transform_tiny	(arm, m_skeleton.LL_GetTransform(m_skeleton.LL_BoneID(names[hand][1])).c);
	Fvector const		strap = Fvector().average(neck, arm);
	Fvector const		outside = Fvector().sub(shoulder, strap).normalize_safe();
	Fvector const		start = Fvector().mad(strap, outside, start_distance);
	Fvector const		inside = Fvector().invert(outside);

	float				distance = start_distance;
	for (LPCSTR name : names[hand]) {
		u16 const		bone_id = m_skeleton.LL_BoneID(name);
		Fmatrix			bone;
		bone.mul_43		(m_object.XFORM(), m_skeleton.LL_GetTransform(bone_id));
		bone.invert		();
		Fvector			local_start, local_direction;
		bone.transform_tiny	(local_start, start);
		bone.transform_dir	(local_direction, inside);
		pick			(m_skeleton.LL_GetData(bone_id).shape, local_start, local_direction, distance);
	}
	if (distance >= start_distance)
		distance		= start_distance - strap_distance;

	Fvector const		way = back_direction();
	Fmatrix				result;
	result.identity		();
	result.i			= inside;
	result.k.mad		(way, inside, -way.dotproduct(inside)).normalize_safe();
	result.j.crossproduct	(result.k, result.i);
	result.c.mad		(start, inside, distance - palm_length);
	return				(result);
}

float CDraggedBody::PROBE_depth() const { float result = -flt_max; m_skeleton.CalculateBones(TRUE); for (u16 i = 0; i < m_skeleton.LL_BoneCount(); ++i) { Fvector place; m_object.XFORM().transform_tiny(place, m_skeleton.LL_GetTransform(i).c); result = _max(result, floor(place) - place.y); } return result; } // PROBE

bool can_drag_body(const Fvector &start, u32 start_vertex_id, const Fvector &finish, float width, const std::function<bool (u32)> &accessible)
{
	const CLevelGraph	&graph = ai().level_graph();
	Fvector const		direction = flat(Fvector().sub(finish, start));
	Fvector const		side = Fvector().set(direction.z, 0.f, -direction.x);
	for (float offset : { 0.f, -width, width }) {
		Fvector const	to = Fvector().mad(finish, side, offset);
		if (!graph.valid_vertex_position(to))
			return		(false);

		// he may stand by a wall now
		Fvector			from = Fvector().mad(start, side, offset);
		u32				vertex_id = graph.check_position_in_direction(start_vertex_id, start, from);
		if (!graph.valid_vertex_id(vertex_id)) {
			from		= start;
			vertex_id	= start_vertex_id;
		}

		vertex_id		= graph.check_position_in_direction(vertex_id, from, to);
		if (!graph.valid_vertex_id(vertex_id) || !accessible(vertex_id))
			return		(false);
	}
	return				(true);
}
