////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_stealth.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stealing up to an enemy for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "ai_stalker.h"
#include "ai_stalker_space.h"
#include "../../memory_manager.h"
#include "../../enemy_manager.h"
#include "../../stalker_movement_manager.h"
#include "../../stalker_decision_space.h"

using namespace StalkerSpace;

// Of a man who can not do it at all and of the best one. rank_cover() is the way from the first to the second : a novice has passed a third of it, a master all of it
static const SStealthStyle				s_worst_style = { 1.f, 1.f };
static const SStealthStyle				s_best_style = { .25f, .55f };

// from the enemy, on the way from one to the other he goes slower and slower
static const float						s_far_distance = 15.f;
static const float						s_near_distance = 4.f;

SStealthStyle CAI_Stalker::stealth_style			() const
{
	auto								value = [this](float worst, float best) { return worst + (best - worst)*rank_cover(); };
	SStealthStyle						result;
	result.m_step_volume				= value(s_worst_style.m_step_volume,s_best_style.m_step_volume);
	result.m_speed						= value(s_worst_style.m_speed,s_best_style.m_speed);
	return								(result);
}

bool CAI_Stalker::steals_up							() const
{
	if ((movement().target_movement_type() == eMovementTypeRun) || enemies_see_me())
		return							(false);

	switch (combat_action_id()) {
		case StalkerDecisionSpace::eWorldOperatorSuddenAttack :
		case StalkerDecisionSpace::eWorldOperatorDetourEnemy :
			return						(true);
		// a sniper, or the one who hides from a strong enemy, creeps to his place
		case StalkerDecisionSpace::eWorldOperatorTakeCover :
			return						((movement().target_body_state() == eBodyStateCrouch) && (sniper() || avoids_enemy()));
		default :
			return						(false);
	}
}

bool CAI_Stalker::keeps_weapon						() const
{
	const CEntityAlive					*enemy = memory().enemy().selected();
	return								(enemy && steals_up() && (Position().distance_to_sqr(enemy->Position()) < _sqr(s_far_distance)));
}

float CAI_Stalker::stealth_speed					() const
{
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !steals_up())
		return							(1.f);

	float const							nearness = clampr((s_far_distance - Position().distance_to(enemy->Position()))/(s_far_distance - s_near_distance),0.f,1.f);
	return								(1.f + (stealth_style().m_speed - 1.f)*nearness);
}

float CAI_Stalker::step_volume						() const
{
	return								(steals_up() ? stealth_style().m_step_volume : 1.f);
}
