#include "stdafx.h"
#include "ActorHands.h"
#include "Actor.h"
#include "loose_things.h"
#include "thrown_things.h"
#include "PhysicsShellHolder.h"
#include "PhysicsShell.h"
#include "PHWorld.h"
#include "PHSkeleton.h"
#include "ExtendedGeom.h"
#include "PHMovementControl.h"
#include "CharacterPhysicsSupport.h"
#include "inventory_space.h"
#include "Level.h"
#include "../xrEngine/CameraBase.h"

static const float	s_min_radius		= .05f, s_max_radius = 1.f;		// a tin, a barrel has .9
static const float	s_gap				= .55f;		// from his eyes to the side of the thing
static const float	s_lower				= .2f;		// than his look, or he would see nothing else
static const float	s_max_pitch			= deg2rad(60.f);
static const float	s_follow_factor		= 12.f;		// of the distance in a second
static const float	s_max_follow_speed	= 9.f;
static const float	s_turn_factor		= 12.f;
static const float	s_max_turn_speed	= 8.f;
static const float	s_max_lag			= .9f;
static const u32	s_max_lag_time		= 500;
static const u32	s_release_time		= 4000;		// he does not stand in it for ever
static const float	s_free_distance		= .5f;		// from its side
static const float	s_throw_lift		= .1f;		// of the speed
static const float	s_throw_spin		= 3.f;

static void limit(Fvector& value, float max)
{
	float const				magnitude	= value.magnitude();
	if (magnitude > max)
		value.mul			(max/magnitude);
}

// it neither pushes him nor lifts him up while it is in his hands
static void pass_actor(bool& do_collide, bool, dContact& contact, SGameMtl*, SGameMtl*)
{
	dxGeomUserData* const	first		= retrieveGeomUserData(contact.geom.g1);
	dxGeomUserData* const	second		= retrieveGeomUserData(contact.geom.g2);
	if ((first && smart_cast<CActor*>(first->ph_ref_object)) || (second && smart_cast<CActor*>(second->ph_ref_object)))
		do_collide			= false;
}

CActorHands::~CActorHands()
{
	Deactivate				();
}

void CActorHands::Load(LPCSTR section)
{
	m_max_mass				= READ_IF_EXISTS(pSettings, r_float, section, "hands_max_mass", m_max_mass);
	m_burden_mass			= READ_IF_EXISTS(pSettings, r_float, section, "hands_burden_mass", m_burden_mass);
	m_force					= READ_IF_EXISTS(pSettings, r_float, section, "hands_force", m_force);
	m_throw_energy			= READ_IF_EXISTS(pSettings, r_float, section, "hands_throw_energy", m_throw_energy);
	m_throw_max_speed		= READ_IF_EXISTS(pSettings, r_float, section, "hands_throw_max_speed", m_throw_max_speed);
}

bool CActorHands::CanTake(CObject* object) const
{
	return					!m_thing && m_actor.g_Alive() && !m_actor.Holder() && loose_things::get_thing(object, m_max_mass, s_min_radius, s_max_radius);
}

void CActorHands::Take(CObject* object)
{
	if (!CanTake(object))
		return;

	m_thing					= loose_things::get_thing(object, m_max_mass, s_min_radius, s_max_radius);
	m_distance				= s_gap + m_thing->Radius();
	m_lag_time				= 0;

	// he has let it go a moment ago
	auto const				released	= std::find_if(m_released.begin(), m_released.end(), [this](const SReleased& other) { return other.m_thing == m_thing; });
	if (released != m_released.end())
		m_released.erase	(released);
	else
		m_thing->PPhysicsShell()->add_ObjectContactCallback(pass_actor);

	Fmatrix					view, transform;
	view.rotateY			(-m_actor.cam_Active()->GetWorldYaw());
	m_thing->PPhysicsShell()->get_ElementByStoreOrder(0)->GetGlobalTransformDynamic(&transform);
	m_turn.mul_43			(view.invert(), transform);

	// a plank does not vanish out of his hands
	if (CPHSkeleton* skeleton = m_thing->PHSkeleton())
		skeleton->ClearAutoRemove();

	// awake before the next step looks for contacts : what lies on it has to notice that it goes
	m_thing->PPhysicsShell()->Enable();

	m_actor.SetWeaponHideState(INV_STATE_BLOCK_ALL, true);
	Activate				();
}

void CActorHands::Drop()
{
	if (!m_thing)
		return;

	if (CPhysicsShell* shell = m_thing->PPhysicsShell()) {
		Fvector				velocity;
		shell->get_LinearVel(velocity);
		limit				(velocity, s_max_follow_speed/2.f);
		shell->set_LinearVel(velocity);
	}
	Release					();
}

void CActorHands::Throw()
{
	if (!m_thing)
		return;

	if (CPhysicsShell* shell = m_thing->PPhysicsShell()) {
		float const			speed		= _min(_sqrt(2.f*m_throw_energy/_max(shell->getMass(), EPS_L)), m_throw_max_speed);
		Fvector				velocity	= Fvector().mul(m_actor.cam_Active()->vDirection, speed);
		velocity.y			+= s_throw_lift*speed;
		velocity.add		(m_actor.character_physics_support()->movement()->GetVelocity());
		shell->set_AngularVel(Fvector().random_dir().mul(s_throw_spin));
		Level().thrown_things().Throw(*m_thing, velocity, m_actor);
	}
	Release					();
}

void CActorHands::Release()
{
	if (m_thing->PPhysicsShell())
		m_released.push_back({ m_thing, Device.dwTimeGlobal + s_release_time });
	m_thing					= 0;
	Deactivate				();
	m_actor.SetWeaponHideState(INV_STATE_BLOCK_ALL, false);
}

bool CActorHands::IsHolding(const CPhysicsShellHolder& thing) const
{
	return					(m_thing == &thing) || std::any_of(m_released.begin(), m_released.end(), [&thing](const SReleased& released) { return released.m_thing == &thing; });
}

bool CActorHands::IsBurdened() const
{
	return					m_thing && m_thing->PPhysicsShell() && (m_thing->PPhysicsShell()->getMass() > m_burden_mass);
}

Fvector CActorHands::GetPlace() const
{
	CCameraBase&			camera		= *m_actor.cam_Active();
	float					yaw, pitch;
	Fvector(camera.vDirection).getHP(yaw, pitch);
	Fvector					result		= Fvector().mad(camera.vPosition, Fvector().setHP(yaw, clampr(pitch, -s_max_pitch, s_max_pitch)), m_distance);
	result.y				-= s_lower;
	return					result;
}

void CActorHands::PhTune(dReal step)
{
	if (!m_thing || !m_thing->PPhysicsShell() || !m_thing->PPhysicsShell()->isActive())
		return;

	CPhysicsElement&		element		= *m_thing->PPhysicsShell()->get_ElementByStoreOrder(0);
	element.Enable			();

	Fmatrix					transform, wanted;
	Fvector					position, velocity;
	element.GetGlobalTransformDynamic(&transform);
	element.GetGlobalPositionDynamic(&position);
	element.get_LinearVel	(velocity);

	// so much of the speed that is missing as the hands can give in a step, and they carry the weight
	Fvector					push		= Fvector().sub(GetPlace(), position).mul(s_follow_factor);
	limit					(push, s_max_follow_speed);
	push.add				(m_actor.character_physics_support()->movement()->GetVelocity()).sub(velocity);
	limit					(push, m_force/element.getMass()*step);
	velocity.add			(push);
	velocity.y				+= ph_world->Gravity()*step;
	element.set_LinearVel	(velocity);

	// every axis turns to where it has to be
	wanted.rotateY			(-m_actor.cam_Active()->GetWorldYaw());
	wanted.mulB_43			(m_turn);
	Fvector					turn		= Fvector().crossproduct(transform.i, wanted.i);
	turn.add				(Fvector().crossproduct(transform.j, wanted.j)).add(Fvector().crossproduct(transform.k, wanted.k));
	turn.mul				(s_turn_factor/2.f);
	limit					(turn, s_max_turn_speed);
	element.set_AngularVel	(turn);
}

void CActorHands::Update()
{
	for (u32 i = 0; i < m_released.size(); )
		if (UpdateReleased(m_released[i]))
			++i;
		else
			m_released.erase(m_released.begin() + i);

	if (!m_thing)
		return;

	if (!m_actor.g_Alive() || m_actor.Holder() || !loose_things::get_thing(m_thing, flt_max, 0.f, flt_max)) {
		Drop				();
		return;
	}

	// it has caught on something
	Fvector					position;
	m_thing->PPhysicsShell()->get_ElementByStoreOrder(0)->GetGlobalPositionDynamic(&position);
	if (position.distance_to(GetPlace()) < s_max_lag)
		m_lag_time			= 0;
	else if (!m_lag_time)
		m_lag_time			= Device.dwTimeGlobal;
	else if (Device.dwTimeGlobal > m_lag_time + s_max_lag_time)
		Drop				();
}

bool CActorHands::UpdateReleased(SReleased& released)
{
	CPhysicsShell*			shell		= released.m_thing->PPhysicsShell();
	if (!shell || !shell->isActive())
		return				false;

	Fvector					center;
	released.m_thing->Center(center);
	if ((center.distance_to_xz(m_actor.Position()) <= released.m_thing->Radius() + s_free_distance) && (Device.dwTimeGlobal < released.m_end_time))
		return				true;

	shell->remove_ObjectContactCallback(pass_actor);
	return					false;
}

void CActorHands::remove_links(CObject* object)
{
	m_released.erase		(std::remove_if(m_released.begin(), m_released.end(), [object](const SReleased& released) { return released.m_thing == object; }), m_released.end());
	if (m_thing != object)
		return;

	m_thing					= 0;
	Deactivate				();
	m_actor.SetWeaponHideState(INV_STATE_BLOCK_ALL, false);
}
