////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_plan_manager.cpp
//	Created 	: 25.12.2026
//  Modified 	: 25.12.2026
//	Description : Agent plan manager, what a squad does with its enemy
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "agent_plan_manager.h"
#include "probe_cost.h" // PROBE
#include "agent_manager.h"
#include "agent_enemy_manager.h"
#include "agent_memory_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/stalker/ai_stalker_space.h"
#include "memory_manager.h"
#include "visual_memory_manager.h"
#include "hit_memory_manager.h"
#include "enemy_manager.h"
#include "stalker_movement_manager.h"
#include "restricted_object.h"
#include "sound_player.h"
#include "cover_point.h"
#include "inventory.h"
#include "weapon.h"
#include "ai_space.h"
#include "level_graph.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"

using namespace StalkerSpace;

// of a squad of the quality 1, the worse the squad, the later it thinks of something
static const float	s_think_time			= 1500.f;		// before it has any plan
static const float	s_press_time			= 7000.f;		// before it tries to go round the enemy
static const float	s_run_time				= 3500.f;		// between two runs

static const u32	s_cover_time			= 6000;			// he waits until the enemy is held down not longer than that
static const u32	s_start_time			= 12000;		// nobody has gone in so long, there will be nothing of it
static const u32	s_wait_time				= 30000;		// the others wait for those who go round
static const u32	s_attack_time			= 10000;
static const u32	s_strike_time			= 8000;
static const u32	s_rest_time				= 8000;		// of those who have broken away
static const u32	s_max_rest_time			= 25000;		// the same, there are few of them left
static const u32	s_death_time			= 20000;		// a comrade has fallen not long ago
static const float	s_death_value			= .5f;			// so many times more enemies
static const float	s_losing_odds			= 2.f;			// enemies for a man, for those who give ground neither easily nor hard
static const float	s_too_strong_danger		= 2.f;			// nobody attacks such enemies
static const u32	s_fall_back_time		= 25000;
static const u32	s_lost_time				= 12000;		// nobody has seen or heard the enemy
static const u32	s_unnoticed_time		= 8000;			// the enemy has not seen a man, he does not know any more where he is
static const u32	s_hit_time				= 5000;			// a man who has been hit does not leave his cover
static const float	s_enemy_run_speed		= 3.f;

static const float	s_order_quality			= .5f;			// worse squads do not wait for each other
static const float	s_detour_angle			= 5.f*PI/9.f;	// a bit behind the enemy
static const float	s_min_detour_distance	= 10.f;
static const float	s_max_detour_distance	= 70.f;
static const float	s_rank_angle			= PI;			// so much farther round the enemy the best of them goes instead of one who can not steal up at all
static const u32	s_big_squad_size		= 8;			// four of them go round the enemy and not two
static const u32	s_runner_part			= 4;			// one of so many runs forward
static const u32	s_max_runner_count		= 6;
static const float	s_repeat_value			= .3f;			// so many times seldomer they do what they have just done
static const float	s_unnoticed_value		= 2.f;			// so many times oftener they go round an enemy who has noticed nobody
static const u32	s_max_way_count			= 4;			// the search costs rays

static const float	s_run_distance			= 3.f;			// a cover that is nearer is reached
static const float	s_min_run_distance		= 3.f;			// so much he passes the last of the others
static const float	s_max_run_distance		= 10.f;			// and not more than so much the first of them
static const float	s_unsuitable_weight		= .05f;			// of a cover that does not serve the plan
static const float	s_held_down_factor		= .5f;			// of the time before they do something
static const float	s_near_distance			= 20.f;			// it is time to give ground
static const float	s_far_distance			= 35.f;			// far enough

static const float	s_help_time				= 10000.f;		// between two tries to get a wounded comrade up
static const u32	s_max_help_time			= 25000;		// the way and the work, something has stopped him
static const u32	s_max_drag_time			= 45000;		// the same with the way to a safe place
static const float	s_max_help_distance		= 25.f;
static const float	s_help_risk				= 2.5f;			// he may be so many times farther from the wounded than the enemy is, his people are behind him
static const float	s_min_wounded_distance	= 5.f;			// from the enemy to the wounded, nobody goes nearer
static const float	s_exposed_value			= 10.f;			// so many metres nearer is the one who stays first, if his place hides him
static const u32	s_min_go_time			= 1500;			// those who go back have started by then
static const u32	s_max_go_time			= 10000;		// something has stopped them
static const float	s_min_go_distance		= 5.f;			// so much they pass the last of those who cover them
static const float	s_max_go_distance		= 15.f;			// and not more than so much the first of them

static const u32	s_smoke_time			= 25000;		// one cloud is enough for so long
static const u32	s_thing_time			= 12000;		// between two barrels
static const u32	s_smoke_start_time		= 5000;			// later they have run already
static const u32	s_smoke_wait_time		= 1500;			// nobody has taken it out by then, they go back without it
static const u32	s_smoke_throw_time		= 4000;			// something has stopped the one who throws it
static const float	s_min_smoke_way			= 15.f;			// from the enemy, there is no room for a cloud before him
static const float	s_smoke_way_factor		= .4f;			// of the way, the nearer to the enemy, the more is hidden from him
static const float	s_close_smoke_distance	= 4.f;			// before the feet of the enemy, for the one who comes through it with a shotgun
static const float	s_max_smoke_distance	= 12.f;			// from him

static const u32	s_launch_start_time		= 1500;			// after the beginning of an attack, nobody launches anything by then
static const u32	s_max_launch_time		= 7000;			// the same, and they wait no longer
static const u32	s_burst_time			= 3000;			// after the grenade has left the hand or the barrel

static const u32	s_pair_time				= 2000;			// after the beginning of a fight, the others join it by then
static const float	s_max_pair_distance		= 30.f;			// those who are farther from each other do not become a pair
static const float	s_part_distance			= 50.f;			// and those who are a pair remain one no longer
static const float	s_same_rank_value		= 10.f;			// so many metres nearer is a novice for an experienced man than another experienced one
static const float	s_no_bursts_value		= 20.f;			// farther are two of whom neither can cover the other
static const float	s_gunner_value			= 15.f;			// nearer is a machine gunner for the odd one
static const u32	s_pair_period			= 15000;		// for such a time those who are not strict about it forget their partners
static const float	s_min_partner_distance	= 4.f;			// one burst must not hit both
static const float	s_max_partner_distance	= 9.f;			// and each can help the other at once
static const float	s_sector_distance		= 13.f;			// so near they look after the backs of each other
static const float	s_near_partner_value	= 10.f;			// a metre nearer than that is worth so many
static const float	s_far_partner_value		= 2.f;			// and a metre farther
static const float	s_partner_help_factor	= 1.5f;			// so many times oftener he goes to his partner than to another wounded one
static const u32	s_avenge_time			= 8000;

static const u32	s_sign_times[]			= {0,3400,1900,1900,2600,1600};	// of ESign, nearly as long as the motions

static Fvector center					(const CAgentPlanManager::MEMBER_STORAGE &fighters)
{
	Fvector								result = Fvector().set(0.f,0.f,0.f);
	for (const CMemberOrder *order : fighters)
		result.add						(order->object().Position());
	return								(result.div(float(fighters.size())));
}

static bool weapon_state				(const CAI_Stalker &stalker, u32 state)
{
	const CWeapon						*weapon = smart_cast<const CWeapon*>(stalker.inventory().ActiveItem());
	return								(weapon && (weapon->GetState() == state));
}

static bool fires						(const CAI_Stalker &stalker)
{
	return								(weapon_state(stalker,CWeapon::eFire));
}

// he has not reached his cover yet
static bool runs						(const CMemberOrder &order)
{
	return								(order.cover() && (order.object().Position().distance_to(order.object().target_cover().position()) > s_run_distance));
}

// they fire from behind the others : they neither go round the enemy nor run first
static bool keeps_back					(const CAI_Stalker &stalker)
{
	return								(stalker.range_style().m_line == eLineBack);
}

// his weapon is good only near the enemy : he runs first, and round the enemy too, and the others fire for him
static bool goes_first					(const CAI_Stalker &stalker)
{
	return								(stalker.range_style().m_line == eLineFront);
}

static bool hit_lately					(const CAI_Stalker &stalker)
{
	u32 const							last_hit_time = stalker.memory().hit().last_hit_time();
	return								(last_hit_time && (Device.dwTimeGlobal < last_hit_time + s_hit_time));
}

// the one who sees the enemy fires at him; a machine gunner, a sniper and a man under fire stay where they are
static bool ready_to_go_round			(CAI_Stalker &stalker)
{
	const CEntityAlive					*enemy = stalker.memory().enemy().selected();
	if (!enemy || stalker.memory().visual().visible_now(enemy) || !stalker.ready_to_detour() || stalker.critically_wounded() || stalker.limps() || stalker.outmatched())
		return							(false);

	return								(!keeps_back(stalker) && !hit_lately(stalker) && !stalker.suppressed());
}

// he leaves his place last, his weapon is good for that
static bool goes_last					(const CAI_Stalker &stalker)
{
	return								(stalker.machine_gunner() || stalker.waits_for_enemy());
}

// neither a grenadier nor the one with a shotgun has bursts
static bool has_covering_weapon			(const CAI_Stalker &stalker)
{
	return								(stalker.range_style().m_has_bursts);
}

// while another one runs. The one who hardly stands needs help himself, the one who helps or heals himself is busy
static bool can_cover					(CAI_Stalker &stalker)
{
	return								(stalker.ready_to_kill() && !stalker.hardly_stands() && !stalker.heals() && has_covering_weapon(stalker) && (stalker.agent_manager().plan().helper() != &stalker));
}

// he can leave the fire to the others. The story needs its people as they are
static bool ready_to_help				(CAI_Stalker &stalker)
{
	if (stalker.waits_for_enemy() || (stalker.story_id() != INVALID_STORY_ID))
		return							(false);

	return								(stalker.ready_to_kill() && !stalker.critically_wounded() && !stalker.stunned() && !stalker.limps() && !hit_lately(stalker) && !stalker.suppressed());
}

static bool sees						(const CEntityAlive &enemy, const CAI_Stalker &stalker)
{
	return								(enemy.g_Alive() && enemy.visual_memory() && enemy.visual_memory()->visible_now(&stalker));
}

static bool has_radio					(const CAI_Stalker &stalker)
{
	static LPCSTR const					communities = READ_IF_EXISTS(pSettings,r_string,"ranks_properties","radio_communities","");
	return								(!!strstr(communities,*stalker.CharacterInfo().Community().id()));
}

static u32 last_death_time				(const CAgentPlanManager::MEMBER_STORAGE &fighters)
{
	u32									result = 0;
	for (const CMemberOrder *order : fighters)
		result							= _max(result,order->object().last_member_death_time());
	return								(result);
}

// the enemy does not know where he is
static bool unnoticed					(const CEntityAlive &enemy, const CAI_Stalker &stalker)
{
	if (!enemy.g_Alive() || !enemy.visual_memory() || sees(enemy,stalker))
		return							(false);

	u32 const							last_time_seen = enemy.visual_memory()->visible_object_time_last_seen(&stalker);
	return								((last_time_seen == u32(-1)) || (Device.dwTimeGlobal > last_time_seen + s_unnoticed_time));
}

void CAgentPlanManager::clear			()
{
	m_plan								= ePlanNone;
	m_last_manoeuvre					= ePlanNone;
	m_start_time						= Device.dwTimeGlobal;
	m_enemy								= 0;
	m_direction.set						(0.f,0.f,0.f);
	m_detour_masks[0]					= 0;
	m_detour_masks[1]					= 0;
	m_run_mask							= 0;
	m_passed_mask						= 0;
	m_run_time							= 0;
	m_helper_mask						= 0;
	m_helped_mask						= 0;
	m_help_time							= 0;
	m_drag_cover						= 0;
	m_sign								= eSignNone;
	m_sign_mask							= 0;
}

// how many men there are in it
static u32 member_count				(CAgentPlanManager::squad_mask_type mask)
{
	u32									result = 0;
	for ( ; mask; mask &= mask - 1)
		++result;
	return								(result);
}

// a member has gone, the masks of the others move. Without the one who was going round there is no plan any more
void CAgentPlanManager::update_masks	(const squad_mask_type &mask)
{
	if (!can_change_enemy() && ((m_detour_masks[0] | m_detour_masks[1]) & mask))
		clear							();

	for (squad_mask_type &detour_mask : m_detour_masks)
		object().memory().update_memory_mask	(mask,detour_mask);
	for (squad_mask_type &pair_mask : m_pair_masks)
		object().memory().update_memory_mask	(mask,pair_mask);
	object().memory().update_memory_mask	(mask,m_run_mask);
	object().memory().update_memory_mask	(mask,m_passed_mask);
	object().memory().update_memory_mask	(mask,m_avenger_mask);
	object().memory().update_memory_mask	(mask,m_helper_mask);
	object().memory().update_memory_mask	(mask,m_helped_mask);
	object().memory().update_memory_mask	(mask,m_sign_mask);
}

void CAgentPlanManager::remove_links	(CObject *object)
{
	if (m_enemy && (m_enemy->ID() == object->ID()))
		clear							();
}

// a script has plans of its own for its people
bool CAgentPlanManager::holds_ground	(const CAI_Stalker &stalker) const
{
	return								(stalker.g_Alive() && !stalker.wounded() && !stalker.GetScriptControl() && (!stalker.retreating() || (m_plan == ePlanRest)));
}

CAgentPlanManager::MEMBER_STORAGE CAgentPlanManager::fighters	() const
{
	MEMBER_STORAGE						result;
	for (CMemberOrder *order : object().member().combat_members())
		if (holds_ground(order->object()))
			result.push_back			(order);
	// the most experienced of those who are left
	std::stable_sort					(result.begin(),result.end(),[](const CMemberOrder *order0, const CMemberOrder *order1) { return order0->object().Rank() > order1->object().Rank(); });
	return								(result);
}

float CAgentPlanManager::quality		() const
{
	const MEMBER_STORAGE				&members = object().member().combat_members();
	float								result = 0.f;
	for (const CMemberOrder *order : members)
		result							+= order->object().rank_cover()/order->object().rank_delay();
	return								(members.empty() ? 1.f : result/float(members.size()));
}

// the nearest one, but those who go round somebody do not change their minds on the way. Beasts are another matter
const CMemberEnemy *CAgentPlanManager::find_enemy	(const MEMBER_STORAGE &fighters) const
{
	if (fighters.empty())
		return							(0);

	bool const							on_the_way = !can_change_enemy();
	Fvector const						position = center(fighters);
	const CMemberEnemy					*result = 0;
	for (const CMemberEnemy &enemy : object().enemy().enemies()) {
		const CAI_Stalker				*stalker = smart_cast<const CAI_Stalker*>(enemy.m_object);
		if (!enemy.m_object->human_being() || (stalker && stalker->helpless()))
			continue;

		if (on_the_way && (enemy.m_object == m_enemy))
			return						(&enemy);

		if (!result || (position.distance_to_sqr(enemy.m_enemy_position) < position.distance_to_sqr(result->m_enemy_position)))
			result						= &enemy;
	}
	return								(result);
}

bool CAgentPlanManager::can_change_enemy	() const
{
	return								((m_plan != ePlanPincer) && (m_plan != ePlanSearch) && (m_plan != ePlanRaid));
}

Fvector CAgentPlanManager::enemy_position	() const
{
	u32									level_time = 0;
	Fvector								result = m_enemy->Position();
	object().memory().object_information	(m_enemy,level_time,result);
	return								(result);
}

bool CAgentPlanManager::enemy_lost		() const
{
	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								(members.empty() || (Device.dwTimeGlobal > members.front()->object().memory().memory_time(m_enemy) + s_lost_time));
}

bool CAgentPlanManager::enemy_runs		(const MEMBER_STORAGE &fighters) const
{
	Fvector const						from_squad = Fvector().sub(m_enemy->Position(),center(fighters)).normalize_safe();
	CPHMovementControl					&movement = *m_enemy->character_physics_support()->movement();
	return								((from_squad.dotproduct(m_enemy->Direction()) > 0.f) && (from_squad.dotproduct(movement.GetVelocity()) > s_enemy_run_speed));
}

float CAgentPlanManager::delay			(float time) const
{
	return								(time*(enemy_held_down() ? s_held_down_factor : 1.f)/quality());
}

// one of them fights already
bool CAgentPlanManager::in_contact		(const MEMBER_STORAGE &fighters) const
{
	return								(std::any_of(fighters.begin(),fighters.end(),[this](const CMemberOrder *order) {
		return							(sees(*m_enemy,order->object()) || fires(order->object()) || hit_lately(order->object()));
	}));
}

bool CAgentPlanManager::losing			(const MEMBER_STORAGE &fighters) const
{
	u32 const							death_time = last_death_time(fighters);
	float								odds = danger(fighters);
	if (death_time && (Device.dwTimeGlobal < death_time + s_death_time))
		odds							+= s_death_value;
	return								(preference(fighters).m_fall_back*odds >= s_losing_odds);
}

float CAgentPlanManager::danger			(const MEMBER_STORAGE &fighters) const
{
	float								result = 0.f;
	for (const CMemberOrder *order : fighters)
		result							+= order->object().enemy_danger();
	return								(result/float(fighters.size()));
}

CAgentPlanManager::CPreference CAgentPlanManager::preference	(const CAI_Stalker &stalker) const
{
	CPreference							result = {1.f,.5f,0.f,1.f,20.f,.7f,1.f,0.f};
	LPCSTR								community = *stalker.CharacterInfo().Community().id();
	if (pSettings->section_exist("communities_plans") && pSettings->line_exist("communities_plans",community))
		sscanf							(pSettings->r_string("communities_plans",community)," %f , %f , %f , %f , %f , %f , %f , %f",&result.m_press,&result.m_pincer,&result.m_raid,&result.m_fall_back,&result.m_distance,&result.m_help,&result.m_courage,&result.m_pairs);
	return								(result);
}

CAgentPlanManager::CPreference CAgentPlanManager::preference	(const MEMBER_STORAGE &fighters) const
{
	return								(preference(fighters.front()->object()));
}

float CAgentPlanManager::courage		(const CAI_Stalker *stalker) const
{
	return								(preference(*stalker).m_courage);
}

CAgentPlanManager::EPlan CAgentPlanManager::favourite_plan	(const MEMBER_STORAGE &fighters) const
{
	// novices seldom think of anything but the fire
	CPreference							value = preference(fighters);
	value.m_pincer						*= _min(quality(),1.f);
	if (std::all_of(fighters.begin(),fighters.end(),[this](const CMemberOrder *order) { return unnoticed(*m_enemy,order->object()); }))
		value.m_pincer					*= s_unnoticed_value;
	// the weak neither go to the strong nor steal up to them, they stay behind their covers; the strong are bolder
	bool const							fearless = fis_zero(fighters.front()->object().rank_panic());
	float const							confidence = fearless ? 1.f : clampr(s_too_strong_danger - danger(fighters),0.f,1.5f);
	value.m_press						*= _min(2.f*confidence,1.f);
	value.m_pincer						*= confidence;
	value.m_raid						*= confidence;
	if (m_plan == ePlanPress)
		value.m_press					*= s_repeat_value;
	if (m_last_manoeuvre == ePlanPincer)
		value.m_pincer					*= s_repeat_value;
	else if (m_last_manoeuvre == ePlanRaid)
		value.m_raid					*= s_repeat_value;
	float const							total_value = value.m_press + value.m_pincer + value.m_raid;
	if (fis_zero(total_value))
		return							(ePlanNone);

	float const							random = ::Random.randF(total_value);
	if (random < value.m_raid)
		return							(ePlanRaid);
	return								(random < value.m_raid + value.m_pincer ? ePlanPincer : ePlanPress);
}

// novices do not look at him, and he himself has no time for it under fire
CAgentPlanManager::ESign CAgentPlanManager::choose_sign	(EPlan plan, const MEMBER_STORAGE &fighters) const
{
	const CAI_Stalker					&leader = fighters.front()->object();
	if ((plan == m_plan) || (fighters.size() < 2) || (quality() < s_order_quality) || !leader.can_give_sign())
		return							(eSignNone);

	// somebody has found them, they fire at once
	if ((plan == ePlanStrike) && in_contact(fighters))
		return							(eSignNone);

	switch (plan) {
		case ePlanPincer :
		case ePlanSearch :
		case ePlanRaid :
			return						(eSignRound);
		case ePlanAttack :
		case ePlanStrike :
			return						(object().member().cover_detouring() && has_radio(leader) ? eSignRadio : eSignForward);
		case ePlanBreakAway :
		case ePlanFallBack :
			return						(eSignBack);
		// it is the end of an attack or of a retreat
		case ePlanPress :
			return						((m_plan == ePlanAttack) || (m_plan == ePlanFallBack) ? eSignStop : eSignNone);
		default :
			return						(eSignNone);
	}
}

CAgentPlanManager::ESign CAgentPlanManager::sign	(const CAI_Stalker *stalker) const
{
	if (Device.dwTimeGlobal >= m_start_time + s_sign_times[m_sign])
		return							(eSignNone);

	return								((m_sign_mask & object().member().mask(stalker)) && stalker->can_give_sign() ? m_sign : eSignNone);
}

// if something has disturbed him, or he is dead, they do not wait
bool CAgentPlanManager::waits_for_sign	() const
{
	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								((m_sign != eSignNone) && std::any_of(members.begin(),members.end(),[this](const CMemberOrder *order) { return sign(&order->object()) != eSignNone; }));
}

void CAgentPlanManager::set_plan		(EPlan plan, const MEMBER_STORAGE &fighters)
{
	m_sign								= choose_sign(plan,fighters);
	m_sign_mask							= object().member().mask(&fighters.front()->object());
	// they see that somebody knows what to do
	if (m_sign != eSignNone)
		for (const CMemberOrder *order : fighters)
			order->object().calm_down	();
	if (m_sign != eSignNone) { static LPCSTR const names[] = {"","round","forward","back","stop","radio"}; const CAI_Stalker &leader = fighters.front()->object(); Msg("PROBE_SIGN %d (%s) rank %d the leader of %d men : %s, plan %d -> %d, in a pose %d",leader.ID(),*leader.CharacterInfo().Community().id(),leader.Rank(),fighters.size(),names[m_sign],int(m_plan),int(plan),leader.smart_cover_action() != 0); } // PROBE
	m_plan								= plan;
	m_start_time						= Device.dwTimeGlobal;
	m_run_mask							= 0;
	m_passed_mask						= 0;

	// it is the end of what those who go round have begun
	if ((plan == ePlanAttack) || (plan == ePlanStrike))
		return;

	m_detour_masks[0]					= 0;
	m_detour_masks[1]					= 0;
	m_direction.sub						(center(fighters),enemy_position());
	m_direction.y						= 0.f;
	m_direction.normalize_safe			();
}

// a plan that cannot be carried out gives place to a simpler one
void CAgentPlanManager::start_plan		(EPlan plan, const MEMBER_STORAGE &fighters)
{
	if ((plan == ePlanPincer) || (plan == ePlanRaid))
		m_last_manoeuvre				= plan;

	if ((plan == ePlanRaid) && in_contact(fighters))
		plan							= ePlanStrike;

	set_plan							(plan,fighters);
	switch (plan) {
		case ePlanPincer : {
			if (!choose_detour(fighters))
				set_plan				(fighters.size() > 1 ? ePlanPress : ePlanNone,fighters);
			break;
		}
		case ePlanSearch :
		case ePlanRaid : {
			choose_sides				(fighters);
			break;
		}
	}
}

void CAgentPlanManager::choose_plan		()
{
	PROBE_COST("plan"); // PROBE
	MEMBER_STORAGE const				fighters = this->fighters();
	const CMemberEnemy					*enemy = find_enemy(fighters);
	if (!enemy) {
		clear							();
		return;
	}

	update_pairs						(fighters);

	EPlan const							previous = m_plan; // PROBE
	bool const							same_enemy = (m_enemy == enemy->m_object);
	m_enemy								= enemy->m_object;
	// the one whom they were going round is gone, now the next one
	if (!same_enemy && !can_change_enemy())
		start_plan						(m_plan,fighters);

	if (helper())
		update_helper					();
	else
		choose_helper					(fighters);

	u32 const							time = Device.dwTimeGlobal - m_start_time;
	// they go in when the last grenade has burst
	u32 const							attack_time = _min(time,Device.dwTimeGlobal - object().member().last_throw_time());
	switch (m_plan) {
		case ePlanNone : {
			// they do not waste the time when nobody has noticed them
			if (helper() || ((float(time) < delay(s_think_time)) && in_contact(fighters)))
				break;

			// alone against several of them he gives ground, and so do several men before one who is too strong
			if (losing(fighters) && (center(fighters).distance_to(enemy_position()) < s_near_distance)) {
				set_plan				(ePlanFallBack,fighters);
				break;
			}

			// the others will join a raid, but the one who is alone has a chance only from behind
			EPlan const					plan = favourite_plan(fighters);
			if ((fighters.size() > 1) || ((plan == ePlanRaid) && object().member().group_behaviour()))
				start_plan				(plan,fighters);
			else if ((plan != ePlanNone) && unnoticed(*m_enemy,fighters.front()->object()))
				start_plan				(ePlanPincer,fighters);
			break;
		}
		case ePlanPress : {
			CPreference const			value = preference(fighters);
			if (fighters.size() < 2)
				set_plan				(ePlanNone,fighters);
			else if (enemy_lost())
				start_plan				(ePlanSearch,fighters);
			else if (losing(fighters)) {
				// those who like raids do not leave one by one
				if (value.m_raid > value.m_press)
					set_plan			(ePlanBreakAway,fighters);
				else if (center(fighters).distance_to(enemy_position()) < s_near_distance)
					set_plan			(ePlanFallBack,fighters);
			}
			// they stay where they are and cover the one who has gone to a wounded comrade
			else if (helper())
				break;
			else if (float(time) >= delay(s_press_time))
				start_plan				(favourite_plan(fighters),fighters);
			else
				choose_runner			(fighters);
			break;
		}
		case ePlanFallBack : {
			bool const					alone = fighters.size() < 2;
			if (gone_far(fighters) || (alone && !losing(fighters)))
				set_plan				(alone ? ePlanNone : ePlanPress,fighters);
			else
				choose_withdrawal		(fighters);
			break;
		}
		case ePlanPincer :
		case ePlanSearch : {
			update_detour				(fighters);
			break;
		}
		case ePlanRaid : {
			// it is no secret any more
			if (in_contact(fighters))
				set_plan				(ePlanStrike,fighters);
			else
				update_detour			(fighters);
			break;
		}
		case ePlanStrike : {
			if ((attack_time >= s_strike_time) || (last_death_time(fighters) > m_start_time))
				set_plan				(fighters.size() > 1 ? ePlanBreakAway : ePlanNone,fighters);
			break;
		}
		case ePlanBreakAway : {
			if (gone_far(fighters))
				set_plan				(ePlanRest,fighters);
			else
				choose_withdrawal		(fighters);
			break;
		}
		case ePlanRest : {
			if ((time >= s_max_rest_time) || ((time >= s_rest_time) && !losing(fighters)))
				start_plan				((fighters.size() > 1) && (danger(fighters) < s_too_strong_danger) ? favourite_plan(fighters) : ePlanNone,fighters);
			break;
		}
		case ePlanAttack : {
			// they look for the one whom they have not found there, everybody by himself
			if ((attack_time >= s_attack_time) && !enemy_lost())
				set_plan				(fighters.size() > 1 ? ePlanPress : ePlanNone,fighters);
			break;
		}
	}

	bool const							attacks = (m_plan == ePlanPress) || (m_plan == ePlanPincer) || (m_plan == ePlanAttack) || (m_plan == ePlanStrike);
	if (attacks && (fighters.size() > 1) && enemy_runs(fighters))
		for (const CMemberOrder *order : fighters)
			if (order->object().memory().visual().visible_now(m_enemy) && object().member().cry_noninfo_phrase(&order->object(),eStalkerSoundAttackAlliesSingleEnemy))
				break;

	answer_partner						(fighters);

	for (squad_mask_type pair_mask : m_pair_masks) { // PROBE what everybody of a pair does, once in a second, see probe/covers/pairs.js
		string512 PROBE_line = ""; const CAI_Stalker *PROBE_first = 0; float PROBE_distance = 0.f; // PROBE
		for (const CMemberOrder *order : fighters) if (pair_mask & object().member().mask(&order->object())) { // PROBE
			CAI_Stalker &man = order->object(); const CWeapon *weapon = smart_cast<const CWeapon*>(man.best_weapon()); // PROBE
			LPCSTR state = weapon_state(man,CWeapon::eReload) ? "loads" : (man.heals() ? "heals" : ((helper() == &man) ? "helps" : (runs(*order) && (man.movement().speed() > 1.5f) ? "runs" : (weapon && (Device.fTimeGlobal < weapon->m_fPredBulletTime + 1.5f) ? "fires" : (man.looked_out() || man.memory().visual().visible_now(m_enemy) ? "aims" : "hides"))))); // PROBE
			if (PROBE_first) PROBE_distance = _max(PROBE_distance,PROBE_first->Position().distance_to(man.Position())); else PROBE_first = &man; // PROBE
			sprintf_s(PROBE_line + xr_strlen(PROBE_line),sizeof(PROBE_line) - xr_strlen(PROBE_line),"%s%d %s%s",PROBE_line[0] ? ", " : "",man.ID(),state,can_run(&man) ? "*" : ""); } // PROBE
		if (PROBE_first) Msg("PROBE_PAIR state %d.%d.%d %s plan %d keeps %d : %s : %.1f m, enemy %.1f m",PROBE_first->g_Team(),PROBE_first->g_Squad(),PROBE_first->g_Group(),*PROBE_first->CharacterInfo().Community().id(),int(m_plan),partner_mask(PROBE_first) != 0,PROBE_line,PROBE_distance,PROBE_first->Position().distance_to(enemy_position())); } // PROBE
	if (m_plan != previous) { // PROBE
		static LPCSTR const names[] = {"none","press","pincer","search","attack","raid","strike","break away","fall back","rest"}; const CAI_Stalker &first = fighters.front()->object(); // PROBE
		Msg("PROBE_PLAN squad %d.%d.%d (%s) %s -> %s : %d men of the quality %.2f against %d, enemy %d %.1f m off, lost %d losing %d",first.g_Team(),first.g_Squad(),first.g_Group(),*first.CharacterInfo().Community().id(),names[previous],names[m_plan],fighters.size(),quality(),object().enemy().enemies().size(),m_enemy->ID(),center(fighters).distance_to(enemy_position()),enemy_lost(),losing(fighters)); // PROBE
		for (const CMemberOrder *order : fighters) if (!can_change_enemy()) for (u32 side = 0; side < 2; ++side) if (m_detour_masks[side] & object().member().mask(&order->object())) Msg("PROBE_PLAN squad %d.%d.%d %d goes round by the %s",first.g_Team(),first.g_Squad(),first.g_Group(),order->object().ID(),side ? "right" : "left"); } // PROBE
}

// the most experienced of them, if the way of another one is not much shorter, the two do not take the same side
bool CAgentPlanManager::choose_detour	(const MEMBER_STORAGE &fighters)
{
	struct way {
		float							m_angle;		// that is left to go, less for the experienced
		u32								m_side;
		CMemberOrder					*m_order;
	};

	Fvector const						position = enemy_position();
	float const							distance = center(fighters).distance_to(position);
	if ((distance < s_min_detour_distance) || (distance > s_max_detour_distance))
		return							(false);

	xr_vector<way>						ways;
	for (CMemberOrder *order : fighters)
		if (ready_to_go_round(order->object()) && (helper() != &order->object()))
			for (u32 side = 0; side < 2; ++side)
				ways.push_back			({angle_difference(detour_angle(order->object().Position()),side ? s_detour_angle : -s_detour_angle) - s_rank_angle*order->object().rank_cover(),side,order});
	std::sort							(ways.begin(),ways.end(),[](const way &way0, const way &way1) {
		bool const						first0 = goes_first(way0.m_order->object()), first1 = goes_first(way1.m_order->object());
		return							(first0 != first1 ? first0 : way0.m_angle < way1.m_angle);
	});

	// the others fire, novices are glad when one of them goes
	u32 const							max_count = quality() < s_order_quality ? 1 : clampr(u32(fighters.size()/2),u32(1),u32(fighters.size() < s_big_squad_size ? 2 : 4));
	u32									count = 0, way_count = 0;
	for (const way &way : ways) {
		if ((count >= max_count) || (way_count == s_max_way_count))
			break;

		squad_mask_type const			mask = object().member().mask(&way.m_order->object());
		if (m_detour_masks[way.m_side] || ((m_detour_masks[0] | m_detour_masks[1]) & mask))
			continue;

		++way_count;
		if (!way.m_order->object().find_detour_cover(position,side_direction(way.m_side)))
			continue;

		// his partner goes with him if there are others to fire
		squad_mask_type const			partners = partner_mask(&way.m_order->object());
		m_detour_masks[way.m_side]		= mask;
		++count;
		for (const CMemberOrder *order : fighters)
			if ((partners & object().member().mask(&order->object())) && (count < max_count) && ready_to_go_round(order->object()) && (helper() != &order->object())) {
				m_detour_masks[way.m_side]	|= object().member().mask(&order->object());
				++count;
			}
	}
	return								(count > 0);
}

// everybody goes, those who are on the left by the left side. A machine gunner stays and covers the others if there are any
void CAgentPlanManager::choose_sides	(const MEMBER_STORAGE &fighters)
{
	typedef std::pair<float,const CAI_Stalker*>	MEMBER;
	xr_vector<MEMBER>					members;
	bool const							only_gunners = std::all_of(fighters.begin(),fighters.end(),[](const CMemberOrder *order) { return keeps_back(order->object()); });
	for (const CMemberOrder *order : fighters)
		if (!order->object().waits_for_enemy() && !order->object().limps() && (only_gunners || !keeps_back(order->object())) && (helper() != &order->object()))
			members.push_back			(MEMBER(detour_angle(order->object().Position()),&order->object()));
	std::sort							(members.begin(),members.end());

	squad_mask_type						all_mask = 0;
	for (const MEMBER &member : members)
		all_mask						|= object().member().mask(member.second);
	for (const MEMBER &member : members) {
		squad_mask_type const			went_mask = m_detour_masks[0] | m_detour_masks[1], mask = object().member().mask(member.second);
		if (went_mask & mask)
			continue;

		// partners go by the same side, and when there is nobody else, by the nearer one
		squad_mask_type const			partners = partner_mask(member.second) & all_mask & ~went_mask;
		bool const						left = partners && ((mask | partners) == all_mask) ? (member.first < 0.f) : (2*member_count(went_mask) < members.size());
		m_detour_masks[left ? 0 : 1]	|= mask | partners;
	}
}

// all at once when they are in place, when one of them is seen there, or when the others are tired of waiting
void CAgentPlanManager::update_detour	(const MEMBER_STORAGE &fighters)
{
	u32 const							time = Device.dwTimeGlobal - m_start_time;
	bool const							can_start = time < s_start_time;
	u32									detour_count = 0, in_place_count = 0, not_started_count = 0;
	bool								hit = false, seen = false;
	for (const CMemberOrder *order : fighters) {
		const CAI_Stalker				&stalker = order->object();
		if (!goes_round(&stalker)) {
			if ((m_plan == ePlanPincer) || keeps_back(stalker) || stalker.waits_for_enemy() || stalker.limps() || (helper() == &stalker))
				continue;

			// he has joined them later
			squad_mask_type const		partners = partner_mask(&stalker);
			bool const					left = partners & (m_detour_masks[0] | m_detour_masks[1]) ? !!(partners & m_detour_masks[0]) : (detour_angle(stalker.Position()) < 0.f);
			m_detour_masks[left ? 0 : 1]	|= object().member().mask(&stalker);
		}

		hit								= hit || (stalker.memory().hit().last_hit_time() > m_start_time);
		if (!order->detour()) {
			// he has met the enemy near the end of the way and fights already
			Fvector const				from_enemy = Fvector().sub(stalker.Position(),enemy_position()).normalize_safe();
			if (stalker.memory().visual().visible_now(m_enemy) && (from_enemy.dotproduct(detour_direction(&stalker)) > _cos(s_detour_angle/2.f)))
				seen					= true;
			else
				++not_started_count;
			continue;
		}

		++detour_count;
		if (in_place(&stalker)) {
			++in_place_count;
			seen						= seen || sees(*m_enemy,stalker);
		}
	}

	bool const							raid = m_plan == ePlanRaid;
	if (hit || ((m_plan == ePlanSearch) && !enemy_lost()) || (!detour_count && !seen && (!not_started_count || !can_start))) {
		set_plan						(raid ? ePlanStrike : ePlanPress,fighters);
		return;
	}

	bool const							ready = detour_count && (in_place_count == detour_count) && (!not_started_count || !can_start);
	if (!ready && !seen && (time < s_wait_time))
		return;

	set_plan							(raid ? ePlanStrike : ePlanAttack,fighters);
	if (fighters.size() < 2)
		return;

	// the one who has stolen up keeps silent
	for (const CMemberOrder *order : fighters)
		if (!order->detour() && object().member().cry_info_phrase(&order->object(),eStalkerSoundAttackAlliesSingleEnemy))
			return;
}

// An experienced man and a novice who are near each other. The odd one stays with the machine gunner or joins the nearest two, and so does the one whose partner has been killed
void CAgentPlanManager::update_pairs	(const MEMBER_STORAGE &fighters)
{
	if (fis_zero(preference(fighters).m_pairs)) {
		m_pair_masks.clear				();
		return;
	}

	squad_mask_type						paired_mask = 0;
	for (squad_mask_type &pair_mask : m_pair_masks) {
		for (const CMemberOrder *order : fighters)
			if (!goes_round(&order->object()) && (pair_distance(order->object(),pair_mask) > s_part_distance))
				pair_mask				&= ~object().member().mask(&order->object());
		if (member_count(pair_mask) < 2)
			pair_mask					= 0;
		paired_mask						|= pair_mask;
	}
	m_pair_masks.erase					(std::remove(m_pair_masks.begin(),m_pair_masks.end(),squad_mask_type(0)),m_pair_masks.end());

	if (Device.dwTimeGlobal < m_start_time + s_pair_time)
		return;

	// a sniper and a grenadier have places of their own, far from the others
	MEMBER_STORAGE						singles, odd;
	for (CMemberOrder *order : fighters)
		if (!(paired_mask & object().member().mask(&order->object())) && !order->object().sniper() && !order->object().grenadier())
			singles.push_back			(order);

	while (!singles.empty()) {
		CMemberOrder					*first = singles.front();
		u32								second = 0;
		float							best_value = flt_max;
		for (u32 i = 1, n = singles.size(); i < n; ++i) {
			const CAI_Stalker			&stalker = singles[i]->object();
			float const					distance = first->object().Position().distance_to(stalker.Position());
			float const					value = distance + (i < n/2 ? s_same_rank_value : 0.f) + (has_covering_weapon(first->object()) || has_covering_weapon(stalker) ? 0.f : s_no_bursts_value);
			if ((distance > s_max_pair_distance) || (value >= best_value))
				continue;

			second						= i;
			best_value					= value;
		}

		if (second) {
			m_pair_masks.push_back		(object().member().mask(&first->object()) | object().member().mask(&singles[second]->object()));
			Msg("PROBE_PAIR squad %d.%d.%d (%s) %d rank %d and %d rank %d are a pair, %.1f m from each other",first->object().g_Team(),first->object().g_Squad(),first->object().g_Group(),*first->object().CharacterInfo().Community().id(),first->object().ID(),first->object().Rank(),singles[second]->object().ID(),singles[second]->object().Rank(),first->object().Position().distance_to(singles[second]->object().Position())); // PROBE
			singles.erase				(singles.begin() + second);
		}
		else
			odd.push_back				(first);
		singles.erase					(singles.begin());
	}

	for (const CMemberOrder *order : odd) {
		const CAI_Stalker				&stalker = order->object();
		squad_mask_type					*best = 0;
		float							best_value = flt_max;
		for (squad_mask_type &pair_mask : m_pair_masks) {
			float const					distance = pair_distance(stalker,pair_mask);
			bool const					gunner = std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *other) { return (pair_mask & object().member().mask(&other->object())) && other->object().machine_gunner(); });
			// three have no room for him, but one of them can go with him
			float const					value = distance - (gunner ? s_gunner_value : 0.f) + (member_count(pair_mask) < 3 ? 0.f : s_max_pair_distance);
			if ((distance > s_max_pair_distance) || (value >= best_value))
				continue;

			best						= &pair_mask;
			best_value					= value;
		}
		if (!best)
			continue;

		squad_mask_type const			mask = object().member().mask(&stalker);
		Msg("PROBE_PAIR squad %d.%d.%d (%s) %d rank %d joins %d others, %.1f m from them",stalker.g_Team(),stalker.g_Squad(),stalker.g_Group(),*stalker.CharacterInfo().Community().id(),stalker.ID(),stalker.Rank(),member_count(*best),pair_distance(stalker,*best)); // PROBE
		if (member_count(*best) < 3) {
			*best						|= mask;
			continue;
		}

		squad_mask_type					other_mask = 0;
		for (const CMemberOrder *other : fighters)
			if ((*best & object().member().mask(&other->object())) && (!other_mask || (stalker.Position().distance_to(other->object().Position()) < pair_distance(stalker,other_mask))))
				other_mask				= object().member().mask(&other->object());
		*best							&= ~other_mask;
		m_pair_masks.push_back			(mask | other_mask);
	}
}

float CAgentPlanManager::pair_distance	(const CAI_Stalker &stalker, squad_mask_type pair_mask) const
{
	float								result = flt_max;
	pair_mask							&= ~object().member().mask(&stalker);
	for (const CMemberOrder *order : object().member().members())
		if (pair_mask & object().member().mask(&order->object()))
			result						= _min(result,stalker.Position().distance_to(order->object().Position()));
	return								(result);
}

// the less strict the faction and the worse the squad, the oftener a pair forgets that it is one
CAgentPlanManager::squad_mask_type CAgentPlanManager::partner_mask	(const CAI_Stalker *stalker) const
{
	if (m_pair_masks.empty())
		return							(0);

	squad_mask_type const				mask = object().member().mask(stalker);
	for (squad_mask_type pair_mask : m_pair_masks) {
		if (!(pair_mask & mask))
			continue;

		const CAI_Stalker				&first = (*object().member().member(pair_mask & ~(pair_mask - 1)))->object();
		CRandom							random(s32(u32(first.ID())*73856093 ^ (Device.dwTimeGlobal/s_pair_period)*19349663));
		return							(random.randF() < preference(first).m_pairs*_min(quality()/s_order_quality,1.f) ? pair_mask & ~mask : 0);
	}
	return								(0);
}

xr_vector<CAI_Stalker*> CAgentPlanManager::partners	(const CAI_Stalker *stalker) const
{
	xr_vector<CAI_Stalker*>				result;
	if (squad_mask_type const mask = partner_mask(stalker))
		for (const CMemberOrder *order : object().member().combat_members())
			if ((mask & object().member().mask(&order->object())) && holds_ground(order->object()))
				result.push_back		(&order->object());
	return								(result);
}

void CAgentPlanManager::answer_partner	(const MEMBER_STORAGE &fighters)
{
	CAgentMemberManager					&member = object().member();
	for (const CMemberOrder *order : fighters)
		for (const CAI_Stalker *partner : partners(&order->object()))
			if (member.waits_for_answer(partner,eStalkerSoundBackup) && can_cover(order->object()) && member.cry_info_phrase(&order->object(),eStalkerSoundNeedBackup))
				return;
}

bool CAgentPlanManager::needs_cover		(const CAI_Stalker &stalker) const
{
	return								((can_run(&stalker) && runs(object().member().member(&stalker))) || weapon_state(stalker,CWeapon::eReload) || stalker.heals() || (helper() == &stalker));
}

// One after another, the last of them first, and only when somebody is there to cover him.
// In a pair the second goes as soon as the first is in his cover and can fire, then it is the turn of another pair
void CAgentPlanManager::choose_runner	(const MEMBER_STORAGE &fighters)
{
	CPreference const					value = preference(fighters);
	u32 const							time = Device.dwTimeGlobal - m_run_time;
	// one of a small squad and several of a big one
	u32 const							max_count = clampr(u32(fighters.size()/s_runner_part),u32(1),s_max_runner_count);
	bool const							pause = float(time) < clampr(danger(fighters),.5f,1.f)*delay(s_run_time)/(_max(value.m_press,EPS_L)*float(max_count));
	if (pause && ((time < s_min_go_time) || (m_pair_masks.empty() && !m_avenger_mask)))
		return;

	Fvector const						position = enemy_position();
	CMemberOrder						*result = 0;
	float								result_distance = 0.f;
	s32									result_turn = 0;
	squad_mask_type						run_mask = 0;
	for (CMemberOrder *order : fighters) {
		CAI_Stalker						&stalker = order->object();
		// he may not have left his place yet
		bool const						leaves = pause && can_run(&stalker) && order->cover() && (stalker.Position().distance_to(order->cover()->position()) > s_run_distance);
		if (leaves || runs(*order)) {
			// novices do not wait until the one before them is in his cover
			run_mask					|= object().member().mask(&stalker);
			if ((quality() >= s_order_quality) && (member_count(run_mask) >= max_count))
				return;
			continue;
		}

		// it has just been his turn, or he has something else to do
		if (can_run(&stalker) || order->detour() || !order->cover() || stalker.waits_for_enemy() || stalker.limps() || stalker.outmatched())
			continue;

		squad_mask_type const			mask = object().member().mask(&stalker), partners = partner_mask(&stalker);
		bool const						passed = m_passed_mask & mask, second = !passed && (m_passed_mask & partners);
		bool const						avenges = this->avenges(&stalker,m_enemy);
		if (!avenges && (passed || (pause && !second)))
			continue;

		float const						distance = stalker.Position().distance_to(position);
		bool const						near_enemy = goes_first(stalker) ? !stalker.comes_closer(position) : (distance <= _max(value.m_distance,stalker.range().m_best));
		if (near_enemy || !stalker.ready_to_detour() || hit_lately(stalker) || stalker.suppressed())
			continue;

		// a machine gunner or a grenadier goes only when there is nobody else
		s32 const						turn = avenges ? 4 : (second ? 3 : (goes_first(stalker) ? 2 : (keeps_back(stalker) ? 0 : 1)));
		if (!result || (turn == result_turn ? distance > result_distance : turn > result_turn)) {
			result						= order;
			result_distance				= distance;
			result_turn					= turn;
		}
	}

	if (!result) {
		// the second is not ready yet
		if (pause)
			return;
		// everybody has had his turn, they begin anew
		m_passed_mask					= 0;
	}

	// his partner loads his weapon or binds up his wounds, he will cover him in a moment
	squad_mask_type const				partners = result ? partner_mask(&result->object()) : 0;
	if (partners && (time < s_max_go_time) && std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *order) {
			CAI_Stalker					&stalker = order->object();
			return						((partners & object().member().mask(&stalker)) && has_covering_weapon(stalker) && (!stalker.ready_to_kill() || stalker.heals()));
		}))
		return;

	// if all of them have shotguns they go without it
	bool const							can_be_covered = std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *order) { return (order != result) && has_covering_weapon(order->object()); });
	bool const							covered = (result && goes_first(result->object()) && !can_be_covered) || std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *order) {
		return							((order != result) && !order->detour() && can_cover(order->object()));
	});
	m_run_mask							= run_mask;
	if (!result || !covered)
		return;

	m_run_mask							|= object().member().mask(&result->object());
	if (!m_pair_masks.empty())
		m_passed_mask					|= object().member().mask(&result->object());
	m_run_time							= Device.dwTimeGlobal;
	// he looks for another cover now, but if there is no better one he stays
	result->object().on_cover_blocked	(result->cover());
	Msg("PROBE_PLAN squad %d.%d.%d %d runs forward, %.1f m from the enemy, %s",result->object().g_Team(),result->object().g_Squad(),result->object().g_Group(),result->object().ID(),result_distance,result_turn == 4 ? "avenges his partner" : (partners ? (result_turn == 3 ? "the second of a pair" : "the first of a pair") : "by himself")); // PROBE
}

bool CAgentPlanManager::gone_far		(const MEMBER_STORAGE &fighters) const
{
	return								(enemy_lost() || (Device.dwTimeGlobal >= m_start_time + s_fall_back_time) || (center(fighters).distance_to(enemy_position()) >= s_far_distance));
}

// By turns : some of them go back while the others fire, and when they are there and can fire, the others go past them.
// First stay the one who has thrown a grenade, those who are nearest to the enemy and those whom their places hide.
// Those who hardly stand do not wait for their turn, they go with everyone who goes
void CAgentPlanManager::choose_withdrawal	(const MEMBER_STORAGE &fighters)
{
	// novices do not wait until those before them are in their covers
	u32 const							time = Device.dwTimeGlobal - m_run_time;
	bool const							on_the_way = std::any_of(fighters.begin(),fighters.end(),[this](const CMemberOrder *order) {
		return							(can_run(&order->object()) && (runs(*order) || (!order->object().ready_to_kill() && !order->object().hardly_stands())));
	});
	if (m_run_mask && ((time < s_min_go_time) || (on_the_way && (quality() >= s_order_quality) && (time < s_max_go_time))))
		return;

	typedef std::pair<float,CMemberOrder*>	MEMBER;
	xr_vector<MEMBER>					members;
	Fvector const						position = enemy_position();
	squad_mask_type						first_mask = 0, last_mask = 0, all_mask = 0, weak_mask = 0;
	for (CMemberOrder *order : fighters) {
		CAI_Stalker						&stalker = order->object();
		if (helper() == &stalker)
			continue;

		if (stalker.hardly_stands())
			weak_mask					|= object().member().mask(&stalker);
		else if (stalker.last_throw_time() >= m_start_time)
			members.push_back			(MEMBER(0.f,order));
		else
			members.push_back			(MEMBER(stalker.Position().distance_to(position) + (stalker.best_cover_exposed() ? s_exposed_value : 0.f),order));
	}
	std::sort							(members.begin(),members.end());

	for (u32 i = 0, n = members.size(); i < n; ++i) {
		CAI_Stalker const				&stalker = members[i].second->object();
		squad_mask_type const			mask = object().member().mask(&stalker);
		all_mask						|= mask;
		// one of every pair goes, the other fires for him
		squad_mask_type const			partners = partner_mask(&stalker);
		auto							partner = [&](const MEMBER &member) { return !!(partners & object().member().mask(&member.second->object())); };
		u32 const						partner_count = std::count_if(members.begin(),members.end(),partner);
		u32 const						index = partner_count ? std::count_if(members.begin(),members.begin() + i,partner) : i;
		u32 const						count = partner_count ? partner_count + 1 : n;
		if (index >= (weak_mask ? count + 1 : count)/2)
			first_mask					|= mask;
		// till all the others have passed him
		if (goes_last(stalker) && std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *order) { return order->object().Position().distance_to(position) < stalker.Position().distance_to(position); }))
			last_mask					|= mask;
	}

	squad_mask_type						mask = (all_mask & ~(m_run_mask ? m_run_mask : all_mask & ~first_mask) & ~last_mask) | weak_mask;
	if (!mask)
		mask							= all_mask & ~last_mask;

	bool const							covered = std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *order) {
		return							(!(mask & object().member().mask(&order->object())) && can_cover(order->object()));
	});
	// they wait for those who reload, but not for ever
	if (!mask || waits_for_sign() || waits_for_smoke(fighters) || (!covered && (all_mask & ~mask) && (Device.dwTimeGlobal < _max(m_run_time,m_start_time) + s_max_go_time)))
		return;

	m_run_mask							= mask;
	m_run_time							= Device.dwTimeGlobal;
	for (const CMemberOrder *order : fighters)
		if (can_run(&order->object())) {
			order->object().best_cover_invalidate	();
			Msg("PROBE_PLAN squad %d.%d.%d %d runs back, %.1f m from the enemy, covered %d smoke %d",order->object().g_Team(),order->object().g_Squad(),order->object().g_Group(),order->object().ID(),order->object().Position().distance_to(position),covered,m_smoke_time >= m_start_time); // PROBE
		}
}

// His partner or else the nearest one gets a wounded comrade up, if he has nothing else to do and is there sooner than the enemy; those who keep back go when there is nobody else.
// The experienced wait until the way is hidden, or until the others can cover it and nobody looks there. Novices think long and go without a look
void CAgentPlanManager::choose_helper	(const MEMBER_STORAGE &fighters)
{
	// they come near unseen or are far away already. Those who give ground take him with them
	bool const							busy = (m_plan == ePlanRaid) || (m_plan == ePlanRest);
	if (busy || (float(Device.dwTimeGlobal - m_help_time) < delay(s_help_time)))
		return;

	Fvector const						position = enemy_position();
	u32 PROBE_down = 0, PROBE_near_enemy = 0, PROBE_no_need = 0, PROBE_far = 0, PROBE_not_ready = 0, PROBE_other = 0; // PROBE
	CAI_Stalker							*helper = 0, *helped = 0;
	float								distance = 0.f;
	s32									helper_turn = 0;
	for (const CMemberOrder *wounded : object().member().members()) {
		CAI_Stalker						&comrade = wounded->object();
		float const						enemy_distance = comrade.Position().distance_to(position);
		if (comrade.wounded()) { ++PROBE_down; PROBE_no_need += !comrade.needs_help(); PROBE_near_enemy += enemy_distance < s_min_wounded_distance; } // PROBE
		if (!comrade.needs_help() || (enemy_distance < s_min_wounded_distance) || (float(Device.dwTimeGlobal - comrade.wound_stage_time()) < delay(s_think_time)))
			continue;

		for (const CMemberOrder *order : fighters) {
			CAI_Stalker					&stalker = order->object();
			float const					way = stalker.Position().distance_to(comrade.Position());
			PROBE_far += way >= _min(s_max_help_distance,s_help_risk*enemy_distance); PROBE_not_ready += !ready_to_help(stalker); // PROBE
			if ((way >= _min(s_max_help_distance,s_help_risk*enemy_distance)) || !ready_to_help(stalker) || (can_run(&stalker) && runs(*order)))
				continue;

			s32 const					turn = partner_mask(&comrade) & object().member().mask(&stalker) ? 2 : (keeps_back(stalker) ? 0 : 1);
			if (helper && (turn == helper_turn ? way >= distance : turn < helper_turn))
				continue;

			// while they look for the enemy everybody goes round
			if (((m_plan != ePlanSearch) && goes_round(&stalker)) || !stalker.movement().restrictions().accessible(comrade.Position()))
				continue;

			helper						= &stalker;
			helped						= &comrade;
			distance					= way;
			helper_turn					= turn;
		}
	}
	static u32 PROBE_told = 0; if (PROBE_down && (Device.dwTimeGlobal > PROBE_told + 3000)) { PROBE_told = Device.dwTimeGlobal; Msg("PROBE_HELP asked : %d lie, no need %d, near the enemy %d, of %d fighters far %d, not ready %d, plan %d, found %d", PROBE_down, PROBE_no_need, PROBE_near_enemy, fighters.size(), PROBE_far, PROBE_not_ready, m_plan, !!helper); } // PROBE
	if (!helper)
		return;

	float const							open_part = helper->open_part(helped->Position());
	// the wounded man may cover him himself
	bool const							covered = helped->fights_on() || std::any_of(fighters.begin(),fighters.end(),[&](const CMemberOrder *order) {
		return							((&order->object() != helper) && !order->detour() && can_cover(order->object()));
	});
	static const float					max_open_part = .5f;	// of the way, he runs through it while the others fire
	bool const							sensible = fis_zero(open_part) || (covered && ((open_part <= max_open_part) || enemy_held_down() || !sees(*m_enemy,*helper)));
	if (!sensible) { static u32 PROBE_t = 0; if (Device.dwTimeGlobal > PROBE_t + 3000) { PROBE_t = Device.dwTimeGlobal; Msg("PROBE_HELP not sensible : open %.2f, covered %d, held down %d, seen %d", open_part, covered, enemy_held_down(), sees(*m_enemy,*helper)); } } // PROBE
	if (!sensible && (quality() >= s_order_quality))
		return;

	m_help_time							= Device.dwTimeGlobal;
	bool const							partner = helper_turn == 2;
	bool const							goes = ::Random.randF() < (partner ? s_partner_help_factor : 1.f)*preference(fighters).m_help;
	Msg("PROBE_HELP %s (%s, rank %d) %s to %s%s, %.1f m, enemy %.1f m from him, open %.2f of the way, covered %d (fights on %d) held down %d, quality %.2f plan %d",*helper->cName(),*helper->CharacterInfo().Community().id(),helper->Rank(),goes ? "goes" : "does not go",partner ? "his partner " : "",*helped->cName(),distance,helped->Position().distance_to(position),open_part,covered,helped->fights_on(),enemy_held_down(),quality(),m_plan); // PROBE
	if (!goes)
		return;

	m_helper_mask						= object().member().mask(helper);
	m_helped_mask						= object().member().mask(helped);
	m_drag_cover						= helper->find_drag_cover(*helped);
	m_run_mask							&= ~m_helper_mask;
	for (squad_mask_type &detour_mask : m_detour_masks)
		detour_mask						&= ~m_helper_mask;
}

// he breaks it off under fire, when the enemy comes or he fights no more. The next one goes after a pause
void CAgentPlanManager::update_helper	()
{
	const CAI_Stalker					&stalker = *helper();
	bool const							useless = !helped()->needs_help();
	bool const							gone = !object().member().registered_in_combat(&stalker) || stalker.wounded() || stalker.retreating() || stalker.GetScriptControl();
	bool const							hit = stalker.memory().hit().last_hit_time() > m_help_time;
	bool const							enemy_near = helped()->Position().distance_to(enemy_position()) < s_min_wounded_distance;
	bool const							late = Device.dwTimeGlobal > m_help_time + (m_drag_cover ? s_max_drag_time : s_max_help_time);
	// the one who drags does not sit down under fire, only a hit makes him let go
	bool const							suppressed = !m_drag_cover && stalker.suppressed();
	if (!useless && !gone && !hit && !suppressed && !enemy_near && !late)
		return;

	Msg("PROBE_HELP %s breaks off after %.1f s, %.1f m from %s : not needed %d gone %d hit %d suppressed %d enemy near %d late %d",*stalker.cName(),float(Device.dwTimeGlobal - m_help_time)/1000.f,stalker.Position().distance_to(helped()->Position()),*helped()->cName(),useless,gone,hit,stalker.suppressed(),enemy_near,late); // PROBE
	on_help_completed					();
}

// the brave ones press the one who has done it, the others have enough to do with themselves
void CAgentPlanManager::on_member_killed	(const CAI_Stalker *member, const CEntityAlive *enemy)
{
	squad_mask_type						mask = 0;
	for (const CAI_Stalker *partner : partners(member))
		if (!partner->hardly_stands() && !partner->outmatched() && !partner->frightened() && (::Random.randF() >= partner->rank_fright())) {
			mask						|= object().member().mask(partner);
			Msg("PROBE_PAIR %d rank %d avenges his partner %d, the enemy %d is %.1f m off",partner->ID(),partner->Rank(),member->ID(),enemy->ID(),partner->Position().distance_to(enemy->Position())); // PROBE
		}
	if (!mask)
		return;

	m_avenger_mask						= mask;
	m_avenged_id						= enemy->ID();
	m_avenge_time						= Device.dwTimeGlobal;
}

bool CAgentPlanManager::avenges			(const CAI_Stalker *stalker, const CEntityAlive *enemy) const
{
	return								(m_avenger_mask && enemy && (enemy->ID() == m_avenged_id) && (Device.dwTimeGlobal < m_avenge_time + s_avenge_time) && (m_avenger_mask & object().member().mask(stalker)));
}

CAI_Stalker *CAgentPlanManager::helper	() const
{
	return								(m_helper_mask && m_helped_mask ? &(*object().member().member(m_helper_mask))->object() : 0);
}

CAI_Stalker *CAgentPlanManager::helped	() const
{
	return								(m_helper_mask && m_helped_mask ? &(*object().member().member(m_helped_mask))->object() : 0);
}

void CAgentPlanManager::on_help_completed	()
{
	m_helper_mask						= 0;
	m_helped_mask						= 0;
	m_drag_cover						= 0;
}

// now he gets him up
void CAgentPlanManager::on_drag_completed	()
{
	m_drag_cover						= 0;
	m_help_time							= Device.dwTimeGlobal;
}

// below zero is the left side of the enemy for the one who looks at him from where the squad was
float CAgentPlanManager::detour_angle	(const Fvector &position) const
{
	float								yaw, pitch, start_yaw, start_pitch;
	Fvector().sub						(position,enemy_position()).getHP(yaw,pitch);
	m_direction.getHP					(start_yaw,start_pitch);
	return								(angle_difference_signed(yaw,start_yaw));
}

Fvector CAgentPlanManager::side_direction	(u32 side) const
{
	float								yaw, pitch;
	m_direction.getHP					(yaw,pitch);
	return								(Fvector().setHP(yaw + (side ? s_detour_angle : -s_detour_angle),0.f));
}

// they have lost the enemy, rest or have done with him : the more experienced one looks where they go, the others to the sides and behind
CAgentPlanManager::ESector CAgentPlanManager::sector	(const CAI_Stalker *stalker) const
{
	xr_vector<CAI_Stalker*> const		partners = this->partners(stalker);
	if (partners.empty() || (m_enemy && (m_plan != ePlanRest) && !enemy_lost()))
		return							(eSectorAll);

	if (std::none_of(partners.begin(),partners.end(),[&](const CAI_Stalker *partner) { return partner->Position().distance_to(stalker->Position()) < s_sector_distance; }))
		return							(eSectorAll);

	bool const							first = std::none_of(partners.begin(),partners.end(),[&](const CAI_Stalker *partner) {
		return							(partner->Rank() == stalker->Rank() ? partner->ID() < stalker->ID() : partner->Rank() > stalker->Rank());
	});
	return								(first ? eSectorAhead : eSectorBack);
}

// they do not go round a corner one by one, the one who is there first waits till the other has come
bool CAgentPlanManager::waits_for_partner	(const CAI_Stalker *stalker) const
{
	xr_vector<CAI_Stalker*> const		partners = this->partners(stalker);
	return								(std::any_of(partners.begin(),partners.end(),[&](const CAI_Stalker *partner) {
		return							(object().member().member(partner).detour() && !partner->movement().path_completed() && (partner->Position().distance_to(stalker->Position()) > s_max_partner_distance));
	}));
}

float CAgentPlanManager::partner_value	(const Fvector &position, const Fvector &partner_position) const
{
	float const							distance = position.distance_to(partner_position);
	return								(s_near_partner_value*_max(s_min_partner_distance - distance,0.f) + s_far_partner_value*_max(distance - s_max_partner_distance,0.f));
}

bool CAgentPlanManager::goes_round		(const CAI_Stalker *stalker) const
{
	return								(!!((m_detour_masks[0] | m_detour_masks[1]) & object().member().mask(stalker)));
}

bool CAgentPlanManager::can_detour		(const CAI_Stalker *stalker) const
{
	if (stalker->waits_for_enemy() || stalker->limps() || stalker->outmatched() || waits_for_sign())
		return							(false);

	switch (m_plan) {
		case ePlanNone :
			return						(object().member().can_detour());
		case ePlanPincer : {
			if (!goes_round(stalker))
				return					(false);

			// he runs while the fire of the others holds the enemy down, novices forget about it
			return						(
				(quality() < s_order_quality) ||
				(object().member().combat_members().size() < 2) ||
				enemy_held_down() ||
				(Device.dwTimeGlobal >= m_start_time + s_cover_time)
			);
		}
		case ePlanSearch :
		case ePlanRaid :
			return						(goes_round(stalker) || !keeps_back(*stalker));
		case ePlanAttack :
			return						(enemy_lost());
		default :
			return						(false);
	}
}

// the one who goes round the enemy while the others draw his eyes with their fire. In a raid everybody does it, and nobody fires before the time
bool CAgentPlanManager::can_steal_up	(const CAI_Stalker *stalker) const
{
	return								((m_plan == ePlanRaid) || (((m_plan == ePlanPincer) || (m_plan == ePlanAttack)) && goes_round(stalker)));
}

Fvector CAgentPlanManager::detour_direction	(const CAI_Stalker *stalker) const
{
	squad_mask_type const				mask = object().member().mask(stalker);
	for (u32 side = 0; side < 2; ++side)
		if (m_detour_masks[side] & mask)
			return						(side_direction(side));

	// everybody by himself comes from behind
	const CEntityAlive					*enemy = stalker->memory().enemy().selected();
	return								(Fvector(enemy->Direction()).invert());
}

bool CAgentPlanManager::in_place		(const CAI_Stalker *stalker) const
{
	const CStalkerMovementManager		&movement = stalker->movement();
	return								(movement.path_completed() && (movement.target_movement_type() == eMovementTypeStand));
}

// novices do not wait for the others
bool CAgentPlanManager::can_attack		() const
{
	return								(((m_plan != ePlanPincer) && (m_plan != ePlanSearch) && (m_plan != ePlanRaid) && !waits_for_sign() && !waits_for_grenade()) || (quality() < s_order_quality));
}

bool CAgentPlanManager::can_advance		() const
{
	return								((m_plan != ePlanRaid) && (m_plan != ePlanFallBack) && (m_plan != ePlanBreakAway) && (m_plan != ePlanRest));
}

bool CAgentPlanManager::need_covering_fire	() const
{
	// nobody goes yet
	if (waits_for_sign())
		return							(false);

	switch (m_plan) {
		case ePlanPincer :
		case ePlanStrike :
			return						(true);
		case ePlanAttack :
			return						(!enemy_lost() || object().member().cover_detouring());
		// they come unseen, nobody fires before the time
		case ePlanRaid :
			return						(false);
		// one of them runs, heals himself or gets a wounded man up, or the machine gun is silent
		default : {
			for (const CMemberOrder *order : object().member().combat_members())
				if (((can_run(&order->object()) || goes_first(order->object())) && runs(*order)) || order->object().heals() || order->object().launches_rocket() || order->object().attacks_close() || (suppresses(&order->object()) && weapon_state(order->object(),CWeapon::eReload)))
					return				(true);
			return						(helper() || object().member().cover_detouring());
		}
	}
}

// the actor does not say what he feels : he is held down when they fire and nobody sees him
bool CAgentPlanManager::enemy_held_down	() const
{
	if (m_enemy && m_enemy->stunned())
		return							(true);

	if (const CAI_Stalker *stalker = smart_cast<const CAI_Stalker*>(m_enemy))
		return							(stalker->suppressed());

	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								(
		m_enemy &&
		std::any_of(members.begin(),members.end(),[](const CMemberOrder *order) { return fires(order->object()); }) &&
		std::none_of(members.begin(),members.end(),[this](const CMemberOrder *order) { return order->object().memory().visual().visible_now(m_enemy); })
	);
}

bool CAgentPlanManager::suppresses		(const CAI_Stalker *stalker) const
{
	return								((m_plan != ePlanNone) && (m_plan != ePlanRaid) && (stalker->machine_gunner() || avenges(stalker,stalker->memory().enemy().selected())));
}

// until the attack begins, if he has not been noticed. Novices fire as soon as they see somebody
bool CAgentPlanManager::holds_fire		(const CAI_Stalker *stalker) const
{
	return								(!can_attack() && goes_round(stalker) && object().member().member(stalker).detour() && !stalker->under_fire() && !stalker->enemies_see_me());
}

bool CAgentPlanManager::can_run			(const CAI_Stalker *stalker) const
{
	return								(!!(m_run_mask & object().member().mask(stalker)));
}

bool CAgentPlanManager::withdraws		(const CAI_Stalker *stalker) const
{
	return								(((m_plan == ePlanFallBack) || (m_plan == ePlanBreakAway)) && can_run(stalker));
}

bool CAgentPlanManager::covered			(const CAI_Stalker *stalker) const
{
	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								(can_run(stalker) && std::any_of(members.begin(),members.end(),[this](const CMemberOrder *order) {
		return							(!can_run(&order->object()) && can_cover(order->object()));
	}));
}

bool CAgentPlanManager::covers			(const CAI_Stalker *stalker) const
{
	// in a raid nobody fires before the time
	xr_vector<CAI_Stalker*> const		partners = this->partners(stalker);
	if ((m_plan != ePlanRaid) && !needs_cover(*stalker) && !stalker->hardly_stands() && std::any_of(partners.begin(),partners.end(),[this](const CAI_Stalker *partner) { return needs_cover(*partner); }))
		return							(true);

	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								(!can_run(stalker) && !stalker->hardly_stands() && std::any_of(members.begin(),members.end(),[this](const CMemberOrder *order) {
		return							(withdraws(&order->object()) && runs(*order));
	}));
}

// a cover serves the one who runs when he passes with it the last of the others, but not all of them by far
float CAgentPlanManager::weight			(const CCoverPoint *cover, const CAI_Stalker *stalker) const
{
	// never in the first line, somebody is between him and the enemy
	if (m_enemy && keeps_back(*stalker)) {
		Fvector const					position = enemy_position();
		float const						distance = cover->position().distance_to(position);
		const MEMBER_STORAGE			&members = object().member().combat_members();
		bool const						first = std::none_of(members.begin(),members.end(),[&](const CMemberOrder *order) {
			return						((&order->object() != stalker) && (order->object().Position().distance_to(position) < distance));
		});
		return							(first && (members.size() > 1) ? s_unsuitable_weight : 1.f);
	}

	if (!m_run_mask || !can_run(stalker))
		return							(1.f);

	const MEMBER_STORAGE				&members = object().member().combat_members();
	auto								stays = [&](const CMemberOrder *order) {
		return							((&order->object() != stalker) && !order->detour() && !can_run(&order->object()) && (helper() != &order->object()));
	};
	// he passes his partner, wherever the other pairs are
	squad_mask_type						partners = 0;
	for (const CAI_Stalker *partner : this->partners(stalker))
		if (stays(&object().member().member(partner)))
			partners					|= object().member().mask(partner);

	Fvector const						position = enemy_position();
	float								nearest = flt_max, farthest = 0.f;
	for (const CMemberOrder *order : members) {
		if (!stays(order) || (partners && !(partners & object().member().mask(&order->object()))))
			continue;

		float const						distance = order->object().Position().distance_to(position);
		nearest							= _min(nearest,distance);
		farthest						= _max(farthest,distance);
	}

	// there is nobody behind whom he could stop, or he is no help to them : he goes on from where he is
	if (withdraws(stalker) && ((nearest > farthest) || stalker->hardly_stands()))
		nearest = farthest				= stalker->Position().distance_to(position);

	float const							distance = cover->position().distance_to(position);
	bool const							suitable = withdraws(stalker) ?
		(distance >= nearest + s_min_go_distance) && (distance <= farthest + s_max_go_distance) :
		(distance <= farthest - s_min_run_distance) && (distance >= nearest - s_max_run_distance);
	return								(suitable ? 1.f : s_unsuitable_weight);
}

// while they fire from their covers the last of them looks after the sides and the back, novices forget about it
bool CAgentPlanManager::watches_back	(const CAI_Stalker *stalker) const
{
	if (sector(stalker) == eSectorBack)
		return							(true);

	const MEMBER_STORAGE				&members = object().member().combat_members();
	if (((m_plan != ePlanPress) && (m_plan != ePlanFallBack)) || (members.size() < 3) || (quality() < s_order_quality) || need_covering_fire())
		return							(false);

	Fvector const						position = enemy_position();
	float const							distance_sqr = stalker->Position().distance_to_sqr(position);
	return								(std::none_of(members.begin(),members.end(),[&](const CMemberOrder *order) {
		return							(order->object().Position().distance_to_sqr(position) > distance_sqr);
	}));
}

bool CAgentPlanManager::needs_smoke		(const CMemberOrder &order) const
{
	const CAI_Stalker					&stalker = order.object();
	// those who rest are far away
	if (!stalker.g_Alive() || stalker.wounded() || (m_plan == ePlanRest))
		return							(false);

	if (stalker.stunned() || stalker.retreating() || (helper() == &stalker))
		return							(true);

	bool const							just_started = Device.dwTimeGlobal < m_start_time + s_smoke_start_time;
	switch (m_plan) {
		case ePlanPincer :
			return						(goes_round(&stalker) && (!order.detour() || !in_place(&stalker)));
		// they storm
		case ePlanAttack :
			return						(just_started && !order.detour());
		// he has to come near, or he runs before the eyes of the enemy
		case ePlanPress :
			return						(can_run(&stalker) && runs(order) && (goes_first(stalker) || sees(*m_enemy,stalker)));
		// they leave by turns
		case ePlanBreakAway :
		case ePlanFallBack :
			return						(just_started || (can_run(&stalker) && runs(order)));
		default :
			return						(false);
	}
}

bool CAgentPlanManager::can_use_thing		() const
{
	return								(!m_thing_time || (Device.dwTimeGlobal > m_thing_time + s_thing_time));
}

bool CAgentPlanManager::find_smoke_target	(Fvector &position) const
{
	if (!m_enemy || enemy_lost() || (m_smoke_time && (Device.dwTimeGlobal < m_smoke_time + s_smoke_time)))
		return							(false);

	Fvector const						enemy_position = this->enemy_position();
	for (const CMemberOrder *order : object().member().combat_members()) {
		const CAI_Stalker				&stalker = order->object();
		if (!needs_smoke(*order))
			continue;

		Fvector							direction = Fvector().sub(stalker.Position(),enemy_position);
		float const						distance = direction.magnitude();
		if (distance < s_min_smoke_way)
			continue;

		// for the one who goes round it is before the half of his way
		direction.normalize				();
		if (goes_round(&stalker))
			direction.add				(detour_direction(&stalker)).normalize_safe();

		position.mad					(enemy_position,direction,goes_first(stalker) && stalker.shotgunner() ? s_close_smoke_distance : _min(distance*s_smoke_way_factor,s_max_smoke_distance));
		u32 const						level_vertex_id = ai().level_graph().vertex_id(position);
		if (!ai().level_graph().valid_vertex_id(level_vertex_id))
			continue;

		position.y						= ai().level_graph().vertex_position(level_vertex_id).y;
		return							(true);
	}
	return								(false);
}

// those who go back wait until the grenade has left the hand, or until it is clear that nobody throws it
bool CAgentPlanManager::waits_for_smoke	(const MEMBER_STORAGE &fighters) const
{
	if (m_smoke_time >= m_start_time)
		return							(
			(Device.dwTimeGlobal < m_smoke_time + s_smoke_throw_time) &&
			std::none_of(fighters.begin(),fighters.end(),[this](const CMemberOrder *order) { return order->object().last_throw_time() >= m_smoke_time; })
		);

	Fvector								position;
	return								(
		(Device.dwTimeGlobal < m_start_time + s_smoke_wait_time) &&
		std::any_of(fighters.begin(),fighters.end(),[](const CMemberOrder *order) { return !!order->object().smoke_grenade(); }) &&
		find_smoke_target(position)
	);
}

bool CAgentPlanManager::waits_for_grenade	() const
{
	if (((m_plan != ePlanAttack) && (m_plan != ePlanStrike)) || (Device.dwTimeGlobal >= m_start_time + s_max_launch_time))
		return							(false);

	u32 const							last_throw_time = object().member().last_throw_time();
	if ((last_throw_time >= m_start_time) && (Device.dwTimeGlobal < last_throw_time + s_burst_time))
		return							(true);

	bool const							just_started = Device.dwTimeGlobal < m_start_time + s_launch_start_time;
	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								(std::any_of(members.begin(),members.end(),[just_started](const CMemberOrder *order) {
		return							(order->object().prepares_launch() || (just_started && order->object().ready_to_launch()));
	}));
}

// they come unseen to a raid, a burst would give them away
bool CAgentPlanManager::can_launch_grenade	() const
{
	switch (m_plan) {
		case ePlanRaid :
			return						(false);
		case ePlanAttack :
		case ePlanStrike :
			return						(waits_for_grenade());
		default :
			return						(true);
	}
}

// two of them do not reload or heal themselves at once, novices do. In a pair he asks only his partner : one of the two is always ready to fire
bool CAgentPlanManager::can_reload		(const CAI_Stalker *stalker) const
{
	if (m_plan == ePlanNone)
		return							(true);

	xr_vector<CAI_Stalker*> const		partners = this->partners(stalker);
	if (!partners.empty())
		return							(std::none_of(partners.begin(),partners.end(),[this](const CAI_Stalker *partner) { return needs_cover(*partner); }));

	if (quality() < s_order_quality)
		return							(true);

	const MEMBER_STORAGE				&members = object().member().combat_members();
	return								(std::none_of(members.begin(),members.end(),[&](const CMemberOrder *order) {
		return							((&order->object() != stalker) && (weapon_state(order->object(),CWeapon::eReload) || order->object().heals()));
	}));
}
