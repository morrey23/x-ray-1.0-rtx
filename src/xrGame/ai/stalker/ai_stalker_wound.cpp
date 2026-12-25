////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_wound.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stages of a wound for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "ai_stalker.h"
#include "ai_stalker_impl.h"
#include "../../entitycondition.h"
#include "../../wound.h"
#include "../../script_game_object.h"
#include "../../stalker_planner.h"
#include "../../stalker_decision_space.h"
#include "../../stalker_movement_manager.h"
#include "../../stalker_animation_names.h"
#include "../../stalker_animation_manager.h"
#include "../../memory_manager.h"
#include "../../enemy_manager.h"
#include "../../hit_memory_manager.h"
#include "../../ai_object_location.h"
#include "../../level_graph.h"
#include "../../ai_object_location_impl.h"
#include "../../restricted_object.h"
#include "../../cover_manager.h"
#include "../../cover_point.h"
#include "../../Actor.h"
#include "../../agent_manager.h"
#include "../../agent_plan_manager.h"
#include "../../../Include/xrRender/Kinematics.h"

using namespace StalkerSpace;

void CAI_Stalker::load_wound_stages(LPCSTR section)
{
	m_wound_light_health = READ_IF_EXISTS(pSettings, r_float, section, "wound_light_health", 0.f);
	m_wound_heavy_health = READ_IF_EXISTS(pSettings, r_float, section, "wound_heavy_health", 0.f);
	m_wound_heavy_bleeding = READ_IF_EXISTS(pSettings, r_float, section, "wound_heavy_bleeding", 1.f);
	m_wound_light_speed = READ_IF_EXISTS(pSettings, r_float, section, "wound_light_speed", 1.f);
	m_wound_heavy_speed = READ_IF_EXISTS(pSettings, r_float, section, "wound_heavy_speed", 1.f);
	m_wound_light_delay = READ_IF_EXISTS(pSettings, r_float, section, "wound_light_delay", 1.f);
	m_wound_heavy_delay = READ_IF_EXISTS(pSettings, r_float, section, "wound_heavy_delay", 1.f);
	m_wound_stagger_interval = READ_IF_EXISTS(pSettings, r_u32, section, "wound_stagger_interval", 0);
	m_wound_recovery_time = READ_IF_EXISTS(pSettings, r_u32, section, "wound_recovery_time", 0);
	m_wound_recovery_bleeding = READ_IF_EXISTS(pSettings, r_float, section, "wound_recovery_bleeding", 0.f);
	m_wound_help_health = READ_IF_EXISTS(pSettings, r_float, section, "wound_help_health", .25f);
	m_wound_crawl_speed = READ_IF_EXISTS(pSettings, r_float, section, "wound_crawl_speed", .35f);
	m_wound_crawl_distance = READ_IF_EXISTS(pSettings, r_float, section, "wound_crawl_distance", 0.f);
}

// till the wound has healed
bool CAI_Stalker::leg_wounded() const
{
	static const float		min_size = .1f;

	xr_vector<CWound*> const	&wounds = conditions().wounds();
	return					(std::any_of(wounds.begin(), wounds.end(), [&](CWound *wound) {
		BODY_PART::const_iterator	part = m_bones_body_parts.find(wound->GetBoneNum());
		return				(
			(part != m_bones_body_parts.end()) && (wound->TotalSize() > min_size) &&
			(((*part).second == critical_wound_type_leg_left) || ((*part).second == critical_wound_type_leg_right))
		);
	}));
}

EWoundStage CAI_Stalker::calc_wound_stage() const
{
	static const float		recover_health = .05f;		// he does not change his stage to and fro

	if (wounded())
		return				(eWoundStageDown);

	// the story needs its people as they are
	if (story_id() != INVALID_STORY_ID)
		return				(eWoundStageNone);

	auto					weak = [&](EWoundStage stage, float health) { return GetfHealth() < health + (m_wound_stage >= stage ? recover_health : 0.f); };
	if (!fis_zero(m_wound_heavy_health) && (weak(eWoundStageHeavy, m_wound_heavy_health) || (conditions().BleedingSpeed() > m_wound_heavy_bleeding)))
		return				(eWoundStageHeavy);

	if (!fis_zero(m_wound_light_health) && (weak(eWoundStageLight, m_wound_light_health) || leg_wounded()))
		return				(eWoundStageLight);

	return					(eWoundStageNone);
}

void CAI_Stalker::update_wound_stage()
{
	EWoundStage const		stage = calc_wound_stage();
	if (stage != m_wound_stage) {
		static LPCSTR const PROBE_names[] = { "none", "light", "heavy", "down" }; Msg("PROBE_WOUNDED %s: %s -> %s after %.0f s, health %.2f, bleeding %.2f, leg %d, rank %d", *cName(), PROBE_names[m_wound_stage], PROBE_names[stage], float(Device.dwTimeGlobal - m_wound_stage_time)/1000.f, GetfHealth(), conditions().BleedingSpeed(), leg_wounded(), Rank()); // PROBE
		// the one who falls is reported by wounded()
		if (m_wound_stage < stage && (stage == eWoundStageHeavy))
			notify_comrades();

		m_wound_stage		= stage;
		m_wound_stage_time	= Device.dwTimeGlobal;
		m_wound_stagger_time	= Device.dwTimeGlobal + m_wound_stagger_interval;
	}

	if (!hardly_stands() || !m_wound_stagger_interval || (Device.dwTimeGlobal < m_wound_stagger_time))
		return;

	m_wound_stagger_time	= Device.dwTimeGlobal + ::Random.randI(m_wound_stagger_interval/2, 3*m_wound_stagger_interval/2);
	if (critically_wounded() || !critical_wound_external_conditions_suitable())
		return;

	// he stops, holds the wound or goes down on a knee, and gets up again
	m_critical_wound_type	= ::Random.randI(critical_wound_type_torso, critical_wound_type_leg_right + 1);
	critical_wounded_state_start();
}

// he who lies still, has stopped bleeding and is let alone gathers strength. The scheme of the wounded sees his health and lets him get up,
// it never comes back farther than to where he hardly stands
void CAI_Stalker::update_wound_recovery(float time_delta)
{
	if ((wound_stage() != eWoundStageDown) || !wound_recovery_enabled() || crawls() || (story_id() != INVALID_STORY_ID))
		return;

	if ((GetfHealth() >= m_wound_heavy_health) || (conditions().BleedingSpeed() > m_wound_recovery_bleeding))
		return;

	if (Device.dwTimeGlobal < _max(m_wound_stage_time, memory().hit().last_hit_time()) + m_wound_recovery_time)
		return;

	if (m_medkit_time > m_wound_stage_time)
		recover();
	else
		conditions().ChangeHealth(rank_recovery()*time_delta);
}

// A comrade can get him up. The one whom a scheme of a script or the story needs as he is, and the one with whom the actor talks, are not touched
bool CAI_Stalker::needs_help() const
{
	if ((wound_stage() != eWoundStageDown) || !g_Alive() || !wound_recovery_enabled() || (story_id() != INVALID_STORY_ID) || const_cast<CAI_Stalker*>(this)->IsTalking())
		return				(false);

	return					((GetfHealth() < m_wound_heavy_health) && (m_medkit_time <= m_wound_stage_time));
}

// he stops the blood at once and gets up when he is let alone
void CAI_Stalker::on_medkit_given()
{
	m_medkit_time			= Device.dwTimeGlobal;
	conditions().ChangeBleeding(1.f);
}

// his wounds are bound up. The scheme of the wounded lets him get up, but he hardly stands
void CAI_Stalker::recover()
{
	conditions().ChangeBleeding(1.f);
	conditions().ChangeHealth(_max(m_wound_help_health - GetfHealth(), 0.f));
}

// in a fight and on his way through the Zone, a scheme of a script that leads him sets his walk itself
bool CAI_Stalker::limps() const
{
	if (((wound_stage() != eWoundStageLight) && (wound_stage() != eWoundStageHeavy)) || wounded() || !brain().initialized())
		return				(false);

	return					(brain().current_action_id() < StalkerDecisionSpace::eWorldOperatorScript);
}

bool CAI_Stalker::hardly_stands() const
{
	return					((wound_stage() == eWoundStageHeavy) && limps());
}

// the part of his usual speed
float CAI_Stalker::wound_speed() const
{
	if (!limps())
		return				(1.f);

	return					(hardly_stands() ? m_wound_heavy_speed : m_wound_light_speed);
}

// he stays behind a cover so many times longer
float CAI_Stalker::wound_delay() const
{
	if (!limps())
		return				(1.f);

	return					(hardly_stands() ? m_wound_heavy_delay : m_wound_light_delay);
}

static LPCSTR const			crawl_names[] = { "wounded_crawl_in_%d", "wounded_crawl_%d", "wounded_crawl_out_%d" };

// the poses of the badly wounded, the scheme puts him into one of them. 0 : another one, or the library of motions has no crawl, see probe/anims/crawl.js
u32 CAI_Stalker::lying_pose() const
{
	static LPCSTR const		names[] = { "waunded_1_idle_0", "wounded_2_idle_0", "wounded_3_idle_0" };

	if (animation().script_animations().empty())
		return				(0);

	MotionID const			motion = animation().script_animations().front().animation();
	IKinematicsAnimated		*skeleton = smart_cast<IKinematicsAnimated*>(Visual());
	for (u32 i = 0; i < sizeof(names)/sizeof(names[0]); ++i) {
		if (skeleton->ID_Cycle_Safe(names[i]) != motion)
			continue;

		string64			name;
		sprintf_s(name, crawl_names[eCrawlMotionMove], i + 1);
		return				(skeleton->ID_Cycle_Safe(name) ? i + 1 : 0);
	}

	return					(0);
}

bool CAI_Stalker::can_crawl() const
{
	static const u32		fight_time = 120000;		// after that nobody is after him
	static const float		help_distance = 3.f;

	if (!wounded() || (story_id() != INVALID_STORY_ID) || (m_crawl_distance >= m_wound_crawl_distance) || const_cast<CAI_Stalker*>(this)->IsTalking())
		return				(false);

	u32 const				last_hit_time = memory().hit().last_hit_time();
	if (!last_hit_time || (Device.dwTimeGlobal > last_hit_time + fight_time))
		return				(false);

	// somebody has come to help him
	const CAgentPlanManager	&plan = agent_manager().plan();
	if ((plan.helped() == this) && (plan.helper()->Position().distance_to_sqr(Position()) <= _sqr(help_distance)))
		return				(false);

	const CActor			*actor = Actor();
	return					(!actor || is_relation_enemy(actor) || (actor->Position().distance_to_sqr(Position()) > _sqr(help_distance)));
}

// the nearest cover that he sees straight before him, or just away from the enemy
bool CAI_Stalker::find_crawl_target(Fvector &result) const
{
	static const float		cover_value = 6.f;			// an open place is worth so many metres
	static const float		min_distance = 1.5f;
	static const float		angles[] = { 0.f, PI_DIV_4, -PI_DIV_4, PI_DIV_2, -PI_DIV_2 };

	const CObject			*enemy = memory().enemy().selected();
	Fvector					enemy_position;
	if (enemy)
		enemy_position		= memory().memory_position(enemy);
	else {
		enemy				= Level().Objects.net_Find(memory().hit().last_hit_object_id());
		if (!enemy || (enemy == this))
			return			(false);
		enemy_position		= enemy->Position();
	}

	CLevelGraph const		&graph = ai().level_graph();
	u32 const				vertex_id = ai_location().level_vertex_id();
	float const				distance = m_wound_crawl_distance - m_crawl_distance;
	auto					openness = [&](const Fvector &position, u32 id) {
		float				yaw, pitch;
		Fvector().sub(enemy_position, position).getHP(yaw, pitch);
		return				(cover_value*graph.cover_in_direction(angle_normalize(yaw), id));
	};
	auto					reachable = [&](const Fvector &position) {
		u32 const			id = graph.check_position_in_direction(vertex_id, Position(), position);
		return				(graph.valid_vertex_id(id) && movement().restrictions().accessible(id));
	};

	bool					found = false;
	float					best_value = openness(Position(), vertex_id);
	xr_vector<CCoverPoint*>	covers;
	ai().cover_manager().covers().nearest(Position(), distance, covers);
	for (const CCoverPoint *cover : covers) {
		float const			way = cover->position().distance_to(Position());
		float const			value = way + openness(cover->position(), cover->level_vertex_id());
		if ((value >= best_value) || (way < min_distance) || (cover->position().distance_to(enemy_position) < Position().distance_to(enemy_position)) || !reachable(cover->position()))
			continue;

		best_value			= value;
		result				= cover->position();
		found				= true;
	}
	if (found)
		return				(true);

	float					yaw, pitch;
	Fvector().sub(Position(), enemy_position).getHP(yaw, pitch);
	for (float way = distance; way >= min_distance; way *= .5f)
		for (float angle : angles) {
			result.mad		(Position(), Fvector().setHP(yaw + angle, 0.f), way);
			if (reachable(result))
				return		(true);
		}

	return					(false);
}

void CAI_Stalker::set_crawl_motion(ECrawlMotion motion)
{
	if (m_crawl_motion == motion)
		return;

	m_crawl_motion			= motion;
	if (!crawls()) {
		animation().global_selector(CStalkerAnimationManager::AnimationSelector());
		animation().global_callback(CStalkerAnimationManager::AnimationCallback());
		return;
	}

	string64				name;
	sprintf_s(name, crawl_names[motion], m_crawl_pose);
	m_crawl_animation		= smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe(name);
	animation().global_selector(CStalkerAnimationManager::AnimationSelector(this, &CAI_Stalker::select_crawl_animation));
	animation().global_callback(CStalkerAnimationManager::AnimationCallback(this, &CAI_Stalker::on_crawl_animation_end));
}

MotionID CAI_Stalker::select_crawl_animation(bool &animation_movement_controller)
{
	animation_movement_controller	= false;
	return					(m_crawl_animation);
}

void CAI_Stalker::on_crawl_animation_end()
{
	if (m_crawl_motion == eCrawlMotionOut) {
		m_crawl_time		= Device.dwTimeGlobal + ::Random.randI(5000, 12000);
		set_crawl_motion(eCrawlMotionNone);
		return;
	}

	if (m_crawl_motion != eCrawlMotionIn)
		return;

	IKinematics				*skeleton = smart_cast<IKinematics*>(Visual());
	skeleton->CalculateBones();
	m_crawl_direction.sub(skeleton->LL_GetTransform(skeleton->LL_BoneID("bip01_head")).c, skeleton->LL_GetTransform(skeleton->LL_BoneID("bip01_pelvis")).c);
	m_crawl_direction.y		= 0.f;
	m_crawl_direction.normalize_safe();
	m_crawl_time			= Device.dwTimeGlobal + ::Random.randI(4000, 9000);
	set_crawl_motion(eCrawlMotionMove);
}

// one step after his head, he turns to the target on the way. Nothing else moves him : he has no body for the physics while he lies
bool CAI_Stalker::crawl(float time_delta)
{
	static const float		turn_speed = .6f;
	static const float		precision = .5f;

	Fvector					way = Fvector().sub(m_crawl_target, Position());
	way.y					= 0.f;
	if (!can_crawl() || (way.magnitude() < precision) || (Device.dwTimeGlobal > m_crawl_time))
		return				(false);

	Fvector					direction;
	XFORM().transform_dir(direction, m_crawl_direction);

	float					yaw, target_yaw, pitch;
	direction.getHP(yaw, pitch);
	way.getHP(target_yaw, pitch);
	m_crawl_yaw				= angle_normalize_signed(m_crawl_yaw - clampr(angle_normalize_signed(target_yaw - yaw), -turn_speed*time_delta, turn_speed*time_delta));

	float const				step = m_wound_crawl_speed*time_delta;
	Fvector					position = Fvector().mad(Position(), direction, step);
	CLevelGraph const		&graph = ai().level_graph();
	u32 const				vertex_id = graph.check_position_in_direction(ai_location().level_vertex_id(), Position(), position);
	if (!graph.valid_vertex_id(vertex_id) || !movement().restrictions().accessible(vertex_id))
		return				(false);

	position.y				= graph.vertex_plane_y(vertex_id, position.x, position.z);
	Position()				= position;
	ai_location().level_vertex(vertex_id);
	m_crawl_distance		+= step;
	return					(true);
}

void CAI_Stalker::update_crawl()
{
	if (!wounded()) {
		set_crawl_motion(eCrawlMotionNone);
		m_crawl_distance	= 0.f;
		m_crawl_time		= 0;
		return;
	}

	if (!crawls()) {
		// he comes to himself first
		if (!m_crawl_time)
			m_crawl_time	= Device.dwTimeGlobal + ::Random.randI(3000, 7000);
		if (Device.dwTimeGlobal < m_crawl_time)
			return;

		m_crawl_time		= Device.dwTimeGlobal + ::Random.randI(2000, 4000);
		m_crawl_pose		= can_crawl() ? lying_pose() : 0;
		if (!m_crawl_pose || !find_crawl_target(m_crawl_target))
			return;

		m_crawl_yaw			= movement().m_body.current.yaw;
		set_crawl_motion(eCrawlMotionIn);
		Msg("PROBE_WOUNDED %s crawls: pose %d, %.1f m to go, %.1f m behind him", *cName(), m_crawl_pose, m_crawl_target.distance_to(Position()), m_crawl_distance); // PROBE
		return;
	}

	if ((m_crawl_motion == eCrawlMotionMove) && !crawl(client_update_fdelta()))
		set_crawl_motion(eCrawlMotionOut);

	// the head and the back do not turn after what he has looked at
	movement().m_body.current.yaw	= m_crawl_yaw;
	movement().m_body.target.yaw	= m_crawl_yaw;
	movement().m_head.current	= movement().m_body.current;
	movement().m_head.target	= movement().m_body.current;
}
