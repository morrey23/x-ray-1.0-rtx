////////////////////////////////////////////////////////////////////////////
//	Module 		: actor_memory.cpp
//	Created 	: 15.09.2005
//  Modified 	: 15.09.2005
//	Author		: Dmitriy Iassenev
//	Description : actor memory
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "actor_memory.h"
#include "actor.h"
#include "visual_memory_manager.h"
#include "../xrEngine/CameraBase.h"
#include "gamepersistent.h"

CActorMemory::CActorMemory					(CActor *actor) :
	inherited		(
		actor,
		100
	),
	m_actor			(actor)
{
	VERIFY			(m_actor);
}

BOOL CActorMemory::feel_vision_isRelevant	(CObject* O)
{
	CEntityAlive	*entity_alive = smart_cast<CEntityAlive*>(O);
	if (!entity_alive)
		return		(FALSE);

	return			(TRUE);
}

void CActorMemory::camera					(
		Fvector &position,
		Fvector &direction,
		Fvector &normal,
		float &field_of_view,
		float &aspect_ratio,
		float &near_plane,
		float &far_plane
	)
{
	CCameraBase		&camera = *m_actor->cam_Active();
	camera.Get		(position,direction,normal);
	field_of_view	= deg2rad(camera.f_fov);
	aspect_ratio	= camera.f_aspect;
	near_plane		= .1f;
	far_plane = g_pGamePersistent->Environment().CurrentEnv->far_plane;
}

float CActorMemory::attention				(const CGameObject &object) const
{
	static const float	full_size = .1f;		// of the half of the screen, a standing man at 27 m without a scope
	static const float	max_offset = .6f;		// from the middle of the screen, of the same half
	static const float	quickness = 3.f;

	if (!visual().visible_right_now(&object))
		return			(0.f);

	Fvector				position, direction, normal, center;
	m_actor->cam_Active()->Get(position,direction,normal);
	object.Center		(center);
	Fvector const		to_object = Fvector().sub(center,position);
	float const			distance = to_object.magnitude(), depth = to_object.dotproduct(direction);
	if (depth < EPS_L)
		return			(0.f);

	float const			half_screen = depth*tanf(deg2rad(m_actor->cam_Active()->f_fov)/2.f);
	float const			offset = _sqrt(_max(_sqr(distance) - _sqr(depth),0.f))/half_screen;
	float const			size = object.BoundingBox().max.y/half_screen;
	float				view_distance = distance;
	float const			visibility = visual().get_visibility_factor(&object,view_distance);
	return				(quickness*_max(1.f - offset/max_offset,0.f)*_min(size/full_size,1.f)*visibility);
}
