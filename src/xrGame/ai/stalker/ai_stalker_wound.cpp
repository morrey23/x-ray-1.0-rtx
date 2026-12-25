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
		static LPCSTR const PROBE_names[] = { "none", "light", "heavy", "down" }; Msg("PROBE_WOUNDED %s: %s -> %s, health %.2f, bleeding %.2f, leg %d", *cName(), PROBE_names[m_wound_stage], PROBE_names[stage], GetfHealth(), conditions().BleedingSpeed(), leg_wounded()); // PROBE
		m_wound_stage		= stage;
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

// in a fight, a script leads its people as it likes
bool CAI_Stalker::limps() const
{
	if (((wound_stage() != eWoundStageLight) && (wound_stage() != eWoundStageHeavy)) || wounded() || !brain().initialized())
		return				(false);

	u32 const				action_id = brain().current_action_id();
	return					((action_id == StalkerDecisionSpace::eWorldOperatorCombatPlanner) || (action_id == StalkerDecisionSpace::eWorldOperatorDangerPlanner));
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
