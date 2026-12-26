////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_member_manager.cpp
//	Created 	: 24.05.2004
//  Modified 	: 14.01.2005
//	Author		: Dmitriy Iassenev
//	Description : Agent member manager
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "agent_member_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "object_broker.h"
#include "agent_manager.h"
#include "agent_memory_manager.h"
#include "agent_plan_manager.h"
#include "explosive.h"
#include "sound_player.h"
#include "cover_point.h" 
#include "grenade.h"
#include "memory_manager.h"
#include "enemy_manager.h"
#include "visual_memory_manager.h"
#include "ai/stalker/ai_stalker_space.h"
#include "level.h"
#include "seniority_hierarchy_holder.h"
#include "team_hierarchy_holder.h"
#include "squad_hierarchy_holder.h"
#include "group_hierarchy_holder.h"

// half of a squad fires at one enemy from the covers, but not less and not more than that
const u32 MIN_LOOKED_OUT_COUNT				= 2;
const u32 MAX_LOOKED_OUT_COUNT				= 3;

// of a squad of the middle rank, novices shout more often and masters seldom
const float CRY_INTERVAL					= 6000.f;	// before a phrase that only makes a noise
const float SAME_CRY_INTERVAL				= 10000.f;	// before another man says the same
const u32 ANSWER_TIME						= 5000;		// later it is no answer any more
const float CALM_DISTANCE					= 15.f;		// so far the voice of an experienced man helps the frightened

class CMemberPredicate2 {
protected:
	ALife::_OBJECT_ID	m_object_id;

public:
	IC				CMemberPredicate2	(const ALife::_OBJECT_ID &object_id)
	{
		m_object_id		= object_id;
	}

	IC		bool	operator()			(const CMemberOrder *order) const
	{
		return			(order->object().ID() == m_object_id);
	}
};

CAgentMemberManager::~CAgentMemberManager		()
{
	delete_data					(m_members);
}

void CAgentMemberManager::add					(CEntity *member)
{
	CAI_Stalker					*stalker = smart_cast<CAI_Stalker*>(member);
	if (!stalker || !stalker->g_Alive())
		return;

	VERIFY2						(
		sizeof(squad_mask_type)*8 > members().size(),
		make_string(
			"too many stalkers in group ([team:%d][squad:%d][group:%d]!",
			m_members.front()->object().g_Team(),
			m_members.front()->object().g_Squad(),
			m_members.front()->object().g_Group()
		)
	);

	iterator					I = std::find_if(m_members.begin(),m_members.end(), CMemberPredicate(stalker));
	VERIFY						(I == m_members.end());
	m_members.push_back			(xr_new<CMemberOrder>(stalker));
}

void CAgentMemberManager::remove				(CEntity *member)
{
	CAI_Stalker					*stalker = smart_cast<CAI_Stalker*>(member);
	if (!stalker)
		return;

	if (registered_in_combat(stalker))
		unregister_in_combat	(stalker);

	squad_mask_type							m = mask(stalker);
	object().memory().update_memory_masks	(m);
	object().memory().update_memory_mask	(m,m_combat_mask);
	object().plan().update_masks			(m);

	iterator					I = std::find_if(m_members.begin(),m_members.end(), CMemberPredicate(stalker));
	VERIFY						(I != m_members.end());
	xr_delete					(*I);
	m_members.erase				(I);
}

void CAgentMemberManager::update				()
{
}

void CAgentMemberManager::remove_links			(CObject *object)
{
	MEMBER_STORAGE::iterator	I = m_members.begin();
	MEMBER_STORAGE::iterator	E = m_members.end();
	for ( ; I != E; ++I) {
		if ((*I)->grenade_reaction().m_grenade) {
			const CGameObject	*explosive  =smart_cast<const CGameObject*>((*I)->grenade_reaction().m_grenade);
			VERIFY				(explosive);
			if (explosive->ID() == object->ID())
				(*I)->grenade_reaction().clear();
			else {
				CGrenade const*	grenade = smart_cast<CGrenade const*>(explosive);
				if (grenade && grenade->CurrentParentID() == object->ID())
					(*I)->grenade_reaction().clear();
			}
		}

		if ((*I)->grenade_reaction().m_game_object && ((*I)->grenade_reaction().m_game_object->ID() == object->ID()))
			(*I)->grenade_reaction().clear();

		if ((*I)->member_death_reaction().m_member && ((*I)->member_death_reaction().m_member->ID() == object->ID()))
			(*I)->member_death_reaction().clear();
	}
}

void CAgentMemberManager::register_in_combat	(const CAI_Stalker *object)
{
//	if (!object->group_behaviour())
//		return;


	squad_mask_type				m = mask(object);
	m_actuality					= m_actuality && ((m_combat_mask | m) == m_combat_mask);
	m_combat_mask				|= m;
}

void CAgentMemberManager::unregister_in_combat	(const CAI_Stalker *object)
{
//	if (!object->group_behaviour()) {
//		VERIFY					(!registered_in_combat(object));
//		return;
//	}


	squad_mask_type				m = mask(object);
	m_actuality					= m_actuality && ((m_combat_mask & (squad_mask_type(-1) ^ m)) == m_combat_mask);
	m_combat_mask				&= squad_mask_type(-1) ^ m;
}

bool CAgentMemberManager::registered_in_combat	(const CAI_Stalker *object) const
{
	return						(!!(m_combat_mask & mask(object)));
}

CAgentMemberManager::MEMBER_STORAGE &CAgentMemberManager::combat_members	()
{
	if (m_actuality)
		return							(m_combat_members);

	m_actuality							= true;

	m_combat_members.clear				();
	MEMBER_STORAGE::iterator			I = members().begin();
	MEMBER_STORAGE::iterator			E = members().end();
	for ( ; I != E; ++I) {
		if (registered_in_combat(&(*I)->object()))
			m_combat_members.push_back	(*I);
	}

	return								(m_combat_members);
}

CAgentMemberManager::squad_mask_type CAgentMemberManager::non_combat_members_mask	() const
{
	squad_mask_type						result = 0;

	MEMBER_STORAGE::const_iterator		I = members().begin();
	MEMBER_STORAGE::const_iterator		E = members().end();
	for ( ; I != E; ++I) {
		if (!registered_in_combat(&(*I)->object()))
			result						|= mask(&(*I)->object());
	}

	return								(result);
}

u32 CAgentMemberManager::in_detour		() const
{
	u32									in_detour = 0;
	MEMBER_STORAGE::const_iterator		I = members().begin();
	MEMBER_STORAGE::const_iterator		E = members().end();
	for ( ; I != E; ++I)
		if ((*I)->detour())
			++in_detour;

	return								(in_detour);
}

bool CAgentMemberManager::can_detour	() const
{
	u32									in_detour_count = in_detour();
	return								(!in_detour_count || (in_detour_count < (members().size()/2)));
}

bool CAgentMemberManager::cover_detouring		() const
{
	MEMBER_STORAGE::const_iterator		I = members().begin();
	MEMBER_STORAGE::const_iterator		E = members().end();
	for ( ; I != E; ++I)
		if ((*I)->detour())
			return						(true);
	return								(false);
}

u32 CAgentMemberManager::looked_out		(const CEntityAlive *enemy) const
{
	u32									looked_out = 0;
	MEMBER_STORAGE::const_iterator		I = members().begin();
	MEMBER_STORAGE::const_iterator		E = members().end();
	for ( ; I != E; ++I)
		if ((*I)->object().looked_out() && ((*I)->object().memory().enemy().selected() == enemy))
			++looked_out;

	return								(looked_out);
}

bool CAgentMemberManager::can_look_out	(const CEntityAlive *enemy) const
{
	// everybody covers those who go round the enemy
	if (object().plan().need_covering_fire())
		return							(true);

	return								(looked_out(enemy) < clampr(u32(members().size()/2),MIN_LOOKED_OUT_COUNT,MAX_LOOKED_OUT_COUNT));
}

u32 CAgentMemberManager::active_sound_count	(bool only_playing) const
{
	u32									active_sound_count = 0;
	MEMBER_STORAGE::const_iterator		I = members().begin();
	MEMBER_STORAGE::const_iterator		E = members().end();
	for ( ; I != E; ++I) {
		if (!registered_in_combat(&(*I)->object()))
			continue;

		// everyone who runs breathes heavily, this is not a phrase
		const CSoundPlayer				&sound = (*I)->object().sound();
		if (!sound.active_sound_type((u32)StalkerSpace::eStalkerSoundMaskMovingInDanger))
			active_sound_count			+= sound.active_sound_count(only_playing);
	}

	return								(active_sound_count);
}

void CAgentMemberManager::for_each_team_member	(int team_id, const std::function<void(const CMemberOrder&)> &action)
{
	for (const CSquadHierarchyHolder *squad : Level().seniority_holder().team(team_id).squads()) {
		if (!squad)
			continue;

		for (const CGroupHierarchyHolder *group : squad->groups()) {
			if (!group || !group->get_agent_manager())
				continue;

			for (const CMemberOrder *order : group->agent_manager().member().members())
				action					(*order);
		}
	}
}

// a detour, a reload, a death : they do not wait for the pause after a phrase of another man
bool CAgentMemberManager::can_cry_info_phrase	() const
{
	return								(!active_sound_count(true));
}

bool CAgentMemberManager::can_cry_noninfo_phrase() const
{
	return								(!active_sound_count(false));
}

// the one who hides does not tell where he is : a sniper whom nobody has discovered, the one who steals up or lets a strong enemy pass, all of them in a raid
bool CAgentMemberManager::keeps_silent	(const CAI_Stalker *object) const
{
	const CAgentPlanManager				&plan = this->object().plan();
	return								(object->undiscovered() || object->avoids_enemy() || object->steals_up() || (plan.current_plan() == CAgentPlanManager::ePlanRaid) || plan.holds_fire(object));
}

bool CAgentMemberManager::cry			(const CAI_Stalker *object, u32 internal_type)
{
	bool const							repeated = (internal_type == m_last_cry_type) && (Device.dwTimeGlobal < m_last_cry_time + iFloor(SAME_CRY_INTERVAL/object->rank_delay()));
	if (repeated || keeps_silent(object) || !object->sound().play(internal_type))
		return							(false);

	static LPCSTR const names[] = {"die","anomaly","hit","humming","alarm","attack","attack one","attack many","cover me","detour","search","distant threat","lost","lost","friendly fire","panic","panic beast","tolls","comrade wounded","grenade","friendly grenade","i cover you","breath","kill wounded","help wounded","thanks","enemy hit","enemy down","throw grenade","fight is over"}; const CEntityAlive *enemy = object->memory().enemy().selected(); // PROBE
	Msg("PROBE_CRY %d (%s) rank %d : %s, plan %d, %d men, enemy %d stunned %d, sees him %d, under fire %d, goes round %d, silent for %.1f s",object->ID(),*object->CharacterInfo().Community().id(),object->Rank(),names[internal_type],int(this->object().plan().current_plan()),combat_members().size(),enemy ? enemy->ID() : -1,enemy && enemy->stunned(),enemy && object->memory().visual().visible_now(enemy),object->under_fire(),member(object).detour(),float(Device.dwTimeGlobal - m_last_cry_time)/1000.f); // PROBE
	m_last_cry_type						= internal_type;
	m_last_cry_time						= Device.dwTimeGlobal;
	m_last_cry_object_id				= object->ID();

	if (fis_zero(object->rank_fright()) && !object->retreating())
		for (const CMemberOrder *order : members())
			if (order->object().Position().distance_to_sqr(object->Position()) < _sqr(CALM_DISTANCE))
				order->object().calm_down	();
	return								(true);
}

// true if he has said it
bool CAgentMemberManager::cry_info_phrase	(const CAI_Stalker *object, u32 internal_type)
{
	return								(can_cry_info_phrase() && !object->lies_in_wait() && cry(object,internal_type));
}

bool CAgentMemberManager::cry_noninfo_phrase	(const CAI_Stalker *object, u32 internal_type)
{
	return								((Device.dwTimeGlobal >= m_last_cry_time + iFloor(CRY_INTERVAL/object->rank_delay())) && can_cry_noninfo_phrase() && !object->lies_in_wait() && cry(object,internal_type));
}

bool CAgentMemberManager::waits_for_answer	(const CAI_Stalker *object, u32 internal_type) const
{
	return								((m_last_cry_object_id == object->ID()) && (m_last_cry_type == internal_type) && (Device.dwTimeGlobal < m_last_cry_time + ANSWER_TIME));
}

MemorySpace::squad_mask_type CAgentMemberManager::mask	(const ALife::_OBJECT_ID &object_id) const
{
	const_iterator		I = std::find_if(members().begin(),members().end(), CMemberPredicate2(object_id));
	VERIFY				(I != members().end());
	return				(MemorySpace::squad_mask_type(1) << (I - members().begin()));
}

CMemberOrder *CAgentMemberManager::get_member	(const ALife::_OBJECT_ID &object_id)
{
	iterator			I = std::find_if(members().begin(),members().end(), CMemberPredicate2(object_id));
	if (I == members().end())
		return			(0);

	return				(&**I);
}

// it is only the pause between them, whom it may hurt see CAI_Stalker::can_kill_member_by_grenade
bool CAgentMemberManager::can_throw_grenade		() const
{
	return							(Device.dwTimeGlobal > m_last_throw_time + m_throw_time_interval);
}

void CAgentMemberManager::on_throw_completed	()
{
	m_last_throw_time				= Device.dwTimeGlobal;
}
