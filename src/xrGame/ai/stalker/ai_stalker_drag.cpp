////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_drag.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : The one who lies is dragged by a comrade, for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "ai_stalker.h"
#include "ai_stalker_impl.h"
#include "../../dragged_body.h"
#include "../../stalker_movement_manager.h"
#include "../../memory_manager.h"
#include "../../enemy_manager.h"
#include "../../visual_memory_manager.h"
#include "../../memory_space.h"
#include "../../ai_object_location.h"
#include "../../ai_object_location_impl.h"
#include "../../level_graph.h"
#include "../../agent_manager.h"
#include "../../agent_plan_manager.h"
#include "../../inventory.h"
#include "../../weapon.h"
#include "../../../Include/xrRender/Kinematics.h"

using namespace StalkerSpace;

// where he can be taken by the collar, and where his head lies along the floor
void CAI_Stalker::find_collar(Fvector &position, Fvector &direction) const
{
	IKinematics				*skeleton = smart_cast<IKinematics*>(Visual());
	skeleton->CalculateBones();
	XFORM().transform_tiny(position, skeleton->LL_GetTransform(skeleton->LL_BoneID("bip01_neck")).c);
	XFORM().transform_tiny(direction, skeleton->LL_GetTransform(skeleton->LL_GetBoneRoot()).c);
	direction.sub(position, direction);
	direction.y				= 0.f;
	direction.normalize_safe();
}

// a comrade comes to drag him, he lies down on his back
bool CAI_Stalker::waits_for_drag() const
{
	static const float		distance = 4.f;

	const CAgentPlanManager	&plan = agent_manager().plan();
	return					((plan.helped() == this) && plan.drag_cover() && (plan.helper()->Position().distance_to_sqr(Position()) <= _sqr(distance)));
}

// Somebody leads him by the collar and says in every frame where it should be, when he is silent the man is laid down. false : he does not lie on his back yet
bool CAI_Stalker::drag(const Fvector &collar, float time_delta)
{
	static const u32		hold_time = 200;

	if (!wounded() || !g_Alive())
		return				(false);

	if (!m_dragged_body) {
		m_crawl_pose		= crawls() ? 0 : lying_pose();
		string64			name;
		sprintf_s(name, "wounded_drag_%d", m_crawl_pose);
		MotionID const		motion = m_crawl_pose ? smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe(name) : MotionID();
		if (!motion)
			return			(false);

		m_dragged_body		= xr_new<CDraggedBody>(this, motion);
		StartBloodPool();	// it follows him
		set_crawl_motion(eCrawlMotionDragIn);
	}

	if (m_crawl_motion == eCrawlMotionDragOut)
		return				(false);

	m_drag_end_time			= Device.dwTimeGlobal + hold_time;
	m_dragged_body->lead(collar, time_delta);
	place_dragged_body();
	return					(true);
}

void CAI_Stalker::place_dragged_body()
{
	const Fmatrix			&transform = m_dragged_body->transform();
	CLevelGraph const		&graph = ai().level_graph();
	u32 const				vertex_id = graph.check_position_in_direction(ai_location().level_vertex_id(), Position(), transform.c);
	XFORM().set(transform);
	if (graph.valid_vertex_id(vertex_id))
		ai_location().level_vertex(vertex_id);

	m_crawl_yaw				= -transform.k.getH();
	movement().m_body.current.yaw	= m_crawl_yaw;
	movement().m_body.target.yaw	= m_crawl_yaw;
}

// He fires over his feet if he can, short bursts between the steps of the one who drags him
void CAI_Stalker::update_drag(float time_delta)
{
	static const u32		known_time = 5000;
	static const float		fire_angle = deg2rad(10.f);
	static const float		target_height = 1.f;

	if (Device.dwTimeGlobal > m_drag_end_time)
		set_crawl_motion(eCrawlMotionDragOut);

	bool const				led = m_crawl_motion != eCrawlMotionDragOut;
	Fvector					position = m_dragged_body->collar(), target = position, direction = Fvector().invert(m_dragged_body->back_direction());
	const CWeapon			*weapon = smart_cast<const CWeapon*>(inventory().ActiveItem());
	bool const				fights = led && (m_crawl_motion != eCrawlMotionDragIn) && weapon && find_fight_target(target, known_time);
	if (fights) {
		target.y			+= target_height;
		direction.sub(target, position);
	}

	float const				angle = m_dragged_body->look(direction, time_delta);
	m_dragged_body->update(led, time_delta);
	place_dragged_body();

	float					yaw, pitch;
	direction.getHP(yaw, pitch);
	movement().m_head.current.yaw	= angle_normalize_signed(-yaw);
	movement().m_head.target	= movement().m_head.current;

	if (!led || (m_crawl_motion == eCrawlMotionDragIn))
		return;

	if (!fights) {
		set_crawl_motion(eCrawlMotionDrag);
		return;
	}

	if (weapon->GetState() == CWeapon::eReload) {
		set_crawl_motion(eCrawlMotionDragReload);
		return;
	}

	bool const				waits = Device.dwTimeGlobal < m_crawl_time;
	bool const				can_fire = (angle <= fire_angle) && weapon->GetAmmoElapsed() && memory().visual().visible_now(memory().enemy().selected()) &&
		!can_kill_member(position, Fvector(direction).normalize_safe(), direction.magnitude());
	if (m_crawl_motion == eCrawlMotionDrag)
		set_crawl_motion(eCrawlMotionDragAim);
	else if ((m_crawl_motion == eCrawlMotionDragFire) && (!can_fire || !waits))
		set_crawl_motion(eCrawlMotionDragAim);
	else if ((m_crawl_motion == eCrawlMotionDragAim) && can_fire && !waits)
		set_crawl_motion(eCrawlMotionDragFire);
}
