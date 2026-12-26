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
#include "../../visual_memory_manager.h"
#include "../../stalker_movement_manager.h"
#include "../../stalker_decision_space.h"
#include "../../actor.h"
#include "../../../xrEngine/CameraBase.h"

using namespace StalkerSpace;

// Of a man who can not do it at all and of the best one. rank_cover() is the way from the first to the second : a novice has passed a third of it, a master all of it
static const SStealthStyle				s_worst_style = { 1.f, 1.f, 0.f, -800.f, 0.f, 0.f, -.4f, 0.f };
static const SStealthStyle				s_best_style = { .25f, .55f, PI_DIV_3, 2000.f, 8000.f, 8.f, 1.f, 4000.f };

// from the enemy, on the way from one to the other he goes slower and slower
static const float						s_far_distance = 15.f;
static const float						s_near_distance = 4.f;
static const float						s_drop_back_distance = 10.f;	// nearer it is too late to go back

SStealthStyle CAI_Stalker::stealth_style			() const
{
	auto								value = [this](float worst, float best) { return worst + (best - worst)*rank_cover(); };
	SStealthStyle						result;
	result.m_step_volume				= value(s_worst_style.m_step_volume,s_best_style.m_step_volume);
	result.m_speed						= value(s_worst_style.m_speed,s_best_style.m_speed);
	result.m_watch_angle				= value(s_worst_style.m_watch_angle,s_best_style.m_watch_angle);
	result.m_freeze_time				= value(s_worst_style.m_freeze_time,s_best_style.m_freeze_time);
	result.m_patience					= value(s_worst_style.m_patience,s_best_style.m_patience);
	result.m_light_value				= value(s_worst_style.m_light_value,s_best_style.m_light_value);
	result.m_drop_back					= value(s_worst_style.m_drop_back,s_best_style.m_drop_back);
	result.m_hide_time					= value(s_worst_style.m_hide_time,s_best_style.m_hide_time);
	return								(result);
}

bool CAI_Stalker::steals_up							() const
{
	if (movement().target_movement_type() == eMovementTypeRun)
		return							(false);

	switch (combat_action_id()) {
		case StalkerDecisionSpace::eWorldOperatorSuddenAttack :
		case StalkerDecisionSpace::eWorldOperatorDetourEnemy :
			return						(!enemies_see_me());
		// a sniper, or the one who hides from a strong enemy, creeps to his place
		case StalkerDecisionSpace::eWorldOperatorTakeCover :
			return						((movement().target_body_state() == eBodyStateCrouch) && (sniper() || avoids_enemy()) && !enemies_see_me());
		default :
			return						(false);
	}
}

bool CAI_Stalker::keeps_weapon						() const
{
	const CEntityAlive					*enemy = memory().enemy().selected();
	return								(enemy && steals_up() && (Position().distance_to_sqr(enemy->Position()) < _sqr(s_far_distance)));
}

// the head of a man or of a beast, the camera of the player. He does not feel what he does not see
bool CAI_Stalker::watched_by						(const CEntityAlive &enemy) const
{
	if (!memory().visual().visible_now(&enemy))
		return							(false);

	Fvector								look;
	if (const CActor *actor = smart_cast<const CActor*>(&enemy))
		look							= const_cast<CActor*>(actor)->cam_Active()->Direction();
	else if (const CCustomMonster *monster = smart_cast<const CCustomMonster*>(&enemy))
		look							= monster->eye_matrix.k;
	else
		return							(false);

	return								(look.dotproduct(Fvector().sub(Position(),enemy.Position()).normalize_safe()) > _cos(stealth_style().m_watch_angle));
}

// it is chance, ask once when he is noticed
bool CAI_Stalker::should_drop_back					(const CEntityAlive &enemy) const
{
	return								((Position().distance_to(enemy.Position()) >= s_drop_back_distance) && !under_fire() && !limps() && (::Random.randF() < stealth_style().m_drop_back));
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
