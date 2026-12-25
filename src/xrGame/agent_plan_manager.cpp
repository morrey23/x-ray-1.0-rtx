////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_plan_manager.cpp
//	Created 	: 25.12.2026
//  Modified 	: 25.12.2026
//	Description : Agent plan manager, what a squad does with its enemy
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "agent_plan_manager.h"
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
#include "sound_player.h"
#include "inventory.h"
#include "weapon.h"

using namespace StalkerSpace;

// of a squad of the quality 1, the worse the squad, the later it thinks of something
static const float	s_think_time			= 3000.f;		// before it has any plan
static const float	s_press_time			= 10000.f;		// before it tries to go round the enemy

static const u32	s_cover_time			= 4000;			// he waits for the fire of the others not longer than that
static const u32	s_start_time			= 10000;		// nobody has gone in so long, there will be nothing of it
static const u32	s_wait_time				= 30000;		// the others wait for those who go round
static const u32	s_attack_time			= 10000;
static const u32	s_lost_time				= 12000;		// nobody has seen or heard the enemy
static const u32	s_unnoticed_time		= 8000;			// the enemy has not seen a man, he does not know any more where he is
static const u32	s_hit_time				= 5000;			// a man who has been hit does not leave his cover

static const float	s_order_quality			= .5f;			// worse squads do not wait for each other
static const float	s_detour_angle			= 5.f*PI/9.f;	// a bit behind the enemy
static const float	s_min_detour_distance	= 10.f;
static const float	s_max_detour_distance	= 70.f;
static const u32	s_max_way_count			= 4;			// the search costs rays

static Fvector center					(const CAgentPlanManager::MEMBER_STORAGE &fighters)
{
	Fvector								result = Fvector().set(0.f,0.f,0.f);
	for (const CMemberOrder *order : fighters)
		result.add						(order->object().Position());
	return								(result.div(float(fighters.size())));
}

static bool fires						(const CAI_Stalker &stalker)
{
	const CWeapon						*weapon = smart_cast<const CWeapon*>(stalker.inventory().ActiveItem());
	return								(weapon && (weapon->GetState() == CWeapon::eFire));
}

// the one who sees the enemy fires at him, a sniper and a man who has just been hit stay where they are
static bool ready_to_go_round			(CAI_Stalker &stalker)
{
	const CEntityAlive					*enemy = stalker.memory().enemy().selected();
	if (!enemy || stalker.memory().visual().visible_now(enemy) || !stalker.ready_to_detour() || stalker.critically_wounded())
		return							(false);

	u32 const							weapon_type = stalker.best_weapon()->object().ef_weapon_type();
	if ((weapon_type == 11) || (weapon_type == 12))
		return							(false);

	u32 const							last_hit_time = stalker.memory().hit().last_hit_time();
	return								(!last_hit_time || (Device.dwTimeGlobal > last_hit_time + s_hit_time));
}

static bool sees						(const CEntityAlive &enemy, const CAI_Stalker &stalker)
{
	return								(enemy.g_Alive() && enemy.visual_memory() && enemy.visual_memory()->visible_now(&stalker));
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
	m_start_time						= Device.dwTimeGlobal;
	m_enemy								= 0;
	m_direction.set						(0.f,0.f,0.f);
	m_detour_masks[0]					= 0;
	m_detour_masks[1]					= 0;
}

// a member has gone, the masks of the others move. Without the one who was going round there is no plan any more
void CAgentPlanManager::update_masks	(const squad_mask_type &mask)
{
	if ((m_detour_masks[0] | m_detour_masks[1]) & mask)
		clear							();

	for (squad_mask_type &detour_mask : m_detour_masks)
		object().memory().update_memory_mask	(mask,detour_mask);
}

void CAgentPlanManager::remove_links	(CObject *object)
{
	if (m_enemy && (m_enemy->ID() == object->ID()))
		clear							();
}

// those who hold their ground
CAgentPlanManager::MEMBER_STORAGE CAgentPlanManager::fighters	() const
{
	MEMBER_STORAGE						result;
	for (CMemberOrder *order : object().member().combat_members())
		if (order->object().g_Alive() && !order->object().wounded() && !order->object().retreating())
			result.push_back			(order);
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

	Fvector const						position = center(fighters);
	const CMemberEnemy					*result = 0;
	for (const CMemberEnemy &enemy : object().enemy().enemies()) {
		const CAI_Stalker				*stalker = smart_cast<const CAI_Stalker*>(enemy.m_object);
		if (!enemy.m_object->human_being() || (stalker && stalker->wounded()))
			continue;

		if ((enemy.m_object == m_enemy) && (m_plan != ePlanNone) && (m_plan != ePlanPress))
			return						(&enemy);

		if (!result || (position.distance_to_sqr(enemy.m_enemy_position) < position.distance_to_sqr(result->m_enemy_position)))
			result						= &enemy;
	}
	return								(result);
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

void CAgentPlanManager::set_plan		(EPlan plan)
{
	m_plan								= plan;
	m_start_time						= Device.dwTimeGlobal;

	// it is the end of what those who go round have begun
	if (plan == ePlanAttack)
		return;

	m_detour_masks[0]					= 0;
	m_detour_masks[1]					= 0;
	m_direction.sub						(center(fighters()),enemy_position());
	m_direction.y						= 0.f;
	m_direction.normalize_safe			();
}

void CAgentPlanManager::choose_plan		()
{
	MEMBER_STORAGE const				fighters = this->fighters();
	const CMemberEnemy					*enemy = find_enemy(fighters);
	if (!enemy) {
		clear							();
		return;
	}

	EPlan const							previous = m_plan; // PROBE
	bool const							enemy_changed = (m_enemy != enemy->m_object);
	m_enemy								= enemy->m_object;
	if (enemy_changed && (m_plan != ePlanNone) && (m_plan != ePlanPress))
		set_plan						(ePlanPress);

	u32 const							time = Device.dwTimeGlobal - m_start_time;
	switch (m_plan) {
		case ePlanNone : {
			if (float(time) < s_think_time/quality())
				break;

			if (fighters.size() > 1) {
				set_plan				(ePlanPress);
				break;
			}

			// he is alone and has a chance to come from behind
			if (unnoticed(*m_enemy,fighters.front()->object())) {
				set_plan				(ePlanPincer);
				if (!choose_detour(fighters))
					set_plan			(ePlanNone);
			}
			break;
		}
		case ePlanPress : {
			if (fighters.size() < 2) {
				set_plan				(ePlanNone);
				break;
			}

			if (enemy_lost()) {
				set_plan				(ePlanSearch);
				choose_sides			(fighters);
				break;
			}

			if (float(time) < s_press_time/quality())
				break;

			set_plan					(ePlanPincer);
			if (!choose_detour(fighters))
				set_plan				(ePlanPress);
			break;
		}
		case ePlanPincer :
		case ePlanSearch : {
			update_detour				(fighters);
			break;
		}
		case ePlanAttack : {
			// they look for the one whom they have not found there, everybody by himself
			if ((time >= s_attack_time) && !enemy_lost())
				set_plan				(fighters.size() > 1 ? ePlanPress : ePlanNone);
			break;
		}
	}

	if (m_plan != previous) { // PROBE
		static LPCSTR const names[] = {"none","press","pincer","search","attack"}; const CAI_Stalker &first = fighters.front()->object(); // PROBE
		Msg("PROBE_PLAN squad %d.%d.%d %s -> %s : %d men of the quality %.2f against %d, enemy %d %.1f m off, lost %d",first.g_Team(),first.g_Squad(),first.g_Group(),names[previous],names[m_plan],fighters.size(),quality(),object().enemy().enemies().size(),m_enemy->ID(),center(fighters).distance_to(enemy_position()),enemy_lost()); // PROBE
		for (const CMemberOrder *order : fighters) if (m_plan != ePlanAttack) for (u32 side = 0; side < 2; ++side) if (m_detour_masks[side] & object().member().mask(&order->object())) Msg("PROBE_PLAN squad %d.%d.%d %d goes round by the %s",first.g_Team(),first.g_Squad(),first.g_Group(),order->object().ID(),side ? "right" : "left"); } // PROBE
}

// who has the shortest hidden way round, the two do not take the same side
bool CAgentPlanManager::choose_detour	(const MEMBER_STORAGE &fighters)
{
	struct way {
		float							m_angle;		// that is left to go
		u32								m_side;
		CMemberOrder					*m_order;
	};

	Fvector const						position = enemy_position();
	float const							distance = center(fighters).distance_to(position);
	if ((distance < s_min_detour_distance) || (distance > s_max_detour_distance))
		return							(false);

	xr_vector<way>						ways;
	for (CMemberOrder *order : fighters)
		if (ready_to_go_round(order->object()))
			for (u32 side = 0; side < 2; ++side)
				ways.push_back			({angle_difference(detour_angle(order->object().Position()),side ? s_detour_angle : -s_detour_angle),side,order});
	std::sort							(ways.begin(),ways.end(),[](const way &way0, const way &way1) { return way0.m_angle < way1.m_angle; });

	// the others fire, novices are glad when one of them goes
	u32 const							max_count = quality() < s_order_quality ? 1 : clampr(u32(fighters.size()/2),u32(1),u32(2));
	u32									count = 0, way_count = 0;
	for (const way &way : ways) {
		if ((count == max_count) || (way_count == s_max_way_count))
			break;

		squad_mask_type const			mask = object().member().mask(&way.m_order->object());
		if (m_detour_masks[way.m_side] || ((m_detour_masks[0] | m_detour_masks[1]) & mask))
			continue;

		++way_count;
		if (!way.m_order->object().find_detour_cover(position,side_direction(way.m_side)))
			continue;

		m_detour_masks[way.m_side]		= mask;
		++count;
	}
	return								(count > 0);
}

// everybody goes, those who are on the left by the left side
void CAgentPlanManager::choose_sides	(const MEMBER_STORAGE &fighters)
{
	typedef std::pair<float,const CAI_Stalker*>	MEMBER;
	xr_vector<MEMBER>					members;
	for (const CMemberOrder *order : fighters)
		members.push_back				(MEMBER(detour_angle(order->object().Position()),&order->object()));
	std::sort							(members.begin(),members.end());

	for (u32 i = 0, n = members.size(); i < n; ++i)
		m_detour_masks[2*i < n ? 0 : 1]	|= object().member().mask(members[i].second);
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
		if (!goes_round(&stalker))
			continue;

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

	if (hit || ((m_plan == ePlanSearch) && !enemy_lost()) || (!detour_count && !seen && (!not_started_count || !can_start))) {
		set_plan						(ePlanPress);
		return;
	}

	bool const							ready = detour_count && (in_place_count == detour_count) && (!not_started_count || !can_start);
	if (!ready && !seen && (time < s_wait_time))
		return;

	set_plan							(ePlanAttack);
	if ((fighters.size() < 2) || !object().member().can_cry_info_phrase())
		return;

	// the one who has stolen up keeps silent
	for (const CMemberOrder *order : fighters)
		if (!order->detour()) {
			order->object().sound().play	(eStalkerSoundAttackAlliesSingleEnemy);
			return;
		}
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

bool CAgentPlanManager::goes_round		(const CAI_Stalker *stalker) const
{
	return								(!!((m_detour_masks[0] | m_detour_masks[1]) & object().member().mask(stalker)));
}

bool CAgentPlanManager::can_detour		(const CAI_Stalker *stalker) const
{
	switch (m_plan) {
		case ePlanNone :
			return						(object().member().can_detour());
		case ePlanPincer : {
			if (!goes_round(stalker))
				return					(false);

			// he runs while the others fire, novices forget about it
			if ((quality() < s_order_quality) || (Device.dwTimeGlobal >= m_start_time + s_cover_time))
				return					(true);

			for (const CMemberOrder *order : object().member().combat_members())
				if (!goes_round(&order->object()) && fires(order->object()))
					return				(true);
			return						(object().member().combat_members().size() < 2);
		}
		case ePlanSearch :
			return						(true);
		case ePlanAttack :
			return						(enemy_lost());
		default :
			return						(false);
	}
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
	return								(((m_plan != ePlanPincer) && (m_plan != ePlanSearch)) || (quality() < s_order_quality));
}

bool CAgentPlanManager::need_covering_fire	() const
{
	return								((m_plan == ePlanPincer) || ((m_plan == ePlanAttack) && !enemy_lost()) || object().member().cover_detouring());
}
