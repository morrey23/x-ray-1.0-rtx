////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_danger_planner.cpp
//	Created 	: 11.02.2005
//  Modified 	: 11.02.2005
//	Author		: Dmitriy Iassenev
//	Description : Stalker danger planner
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_danger_planner.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/stalker/ai_stalker_space.h"
#include "sound_player.h"
#include "script_game_object.h"
#include "stalker_decision_space.h"
#include "stalker_danger_property_evaluators.h"
#include "stalker_property_evaluators.h"
#include "stalker_combat_actions.h"
#include "memory_manager.h"
#include "danger_manager.h" 
#include "enemy_manager.h"
#include "cover_evaluators.h"
#include "cover_manager.h"
#include "cover_point.h"
#include "stalker_movement_restriction.h"
#include "agent_member_manager.h"
#include "stalker_base_action.h"
#include "stalker_danger_unknown_planner.h"
#include "stalker_danger_in_direction_planner.h"
#include "stalker_danger_grenade_planner.h"
#include "stalker_danger_by_sound_planner.h"

using namespace StalkerSpace;
using namespace StalkerDecisionSpace;

CStalkerDangerPlanner::CStalkerDangerPlanner	(CAI_Stalker *object, LPCSTR action_name) :
	inherited									(object,action_name)
{
}

void CStalkerDangerPlanner::setup				(CAI_Stalker *object, CPropertyStorage *storage)
{
	inherited::setup		(object,storage);

	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToKneel, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToCower, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToGrope, false);

	clear					();
	add_evaluators			();
	add_actions				();
}

void CStalkerDangerPlanner::finalize			()
{
	inherited::finalize		();

	if (!object().g_Alive())
		return;

	if (object().memory().enemy().selected())
		object().memory().danger().time_line	(Device.dwTimeGlobal);

//	object().sound().remove_active_sounds		(u32(-1));
}

void CStalkerDangerPlanner::update			()
{
	object().react_on_grenades		();
	inherited::update				();
	object().react_on_member_death	();
}

void CStalkerDangerPlanner::initialize		()
{
	inherited::initialize						();
	object().sound().remove_active_sounds		(u32(eStalkerSoundMaskNoHumming));
	object().agent_manager().member().member(m_object).cover(0);
}

void CStalkerDangerPlanner::add_evaluators		()
{
	add_evaluator			(eWorldPropertyDanger				,xr_new<CStalkerPropertyEvaluatorDangers>			(m_object,"danger"));
	add_evaluator			(eWorldPropertyDangerUnknown		,xr_new<CStalkerPropertyEvaluatorDangerUnknown>		(m_object,"danger unknown"));
	add_evaluator			(eWorldPropertyDangerInDirection	,xr_new<CStalkerPropertyEvaluatorDangerInDirection>	(m_object,"danger in direction"));
	add_evaluator			(eWorldPropertyDangerGrenade		,xr_new<CStalkerPropertyEvaluatorDangerWithGrenade>	(m_object,"danger with grenade"));
	add_evaluator			(eWorldPropertyDangerBySound		,xr_new<CStalkerPropertyEvaluatorDangerBySound>		(m_object,"danger by sound"));
	add_evaluator			(eWorldPropertyCriticallyWounded	,xr_new<CStalkerPropertyEvaluatorCriticallyWounded>	(m_object,"critically wounded"));
	add_evaluator			(eWorldPropertyShouldKneel			,xr_new<CStalkerPropertyEvaluatorShouldKneel>		(m_object,"should kneel"));
	add_evaluator			(eWorldPropertyShouldCower			,xr_new<CStalkerPropertyEvaluatorShouldCower>		(m_object,"should cower"));
	add_evaluator			(eWorldPropertyShouldGrope			,xr_new<CStalkerPropertyEvaluatorShouldGrope>		(m_object,"should grope"));
}

void CStalkerDangerPlanner::add_actions			()
{
	CActionPlannerActionScript<CAI_Stalker>		*action;

	action					= xr_new<CStalkerDangerUnknownPlanner>	(m_object,"danger unknown planner");
	add_condition			(action,eWorldPropertyDangerUnknown,true);
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_effect				(action,eWorldPropertyDanger,		false);
	add_operator			(eWorldOperatorDangerUnknownPlanner,		action);

	action					= xr_new<CStalkerDangerInDirectionPlanner>(m_object,"danger in direction planner");
	add_condition			(action,eWorldPropertyDangerInDirection,true);
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_effect				(action,eWorldPropertyDanger,		false);
	add_operator			(eWorldOperatorDangerInDirectionPlanner,	action);

	action					= xr_new<CStalkerDangerGrenadePlanner>(m_object,"danger grenade planner");
	add_condition			(action,eWorldPropertyDangerGrenade,true);
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_effect				(action,eWorldPropertyDanger,		false);
	add_operator			(eWorldOperatorDangerGrenadePlanner,		action);

	action					= xr_new<CStalkerDangerBySoundPlanner>(m_object,"danger by sound planner");
	add_condition			(action,eWorldPropertyDangerBySound,true);
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_effect				(action,eWorldPropertyDanger,		false);
	add_operator			(eWorldOperatorDangerBySoundPlanner,		action);

	CStalkerActionBase		*combat_action;

	combat_action			= xr_new<CStalkerActionCriticalHit>	(m_object,"critical hit");
	add_condition			(combat_action,eWorldPropertyCriticallyWounded,true);
	add_condition			(combat_action,eWorldPropertyShouldKneel,	false);
	add_condition			(combat_action,eWorldPropertyShouldCower,	false);
	add_condition			(combat_action,eWorldPropertyShouldGrope,	false);
	add_effect				(combat_action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorCriticallyWounded,			combat_action);

	combat_action			= xr_new<CStalkerCombatActionStunned>	(m_object,"stunned");
	add_condition			(combat_action,eWorldPropertyShouldKneel,	true);
	add_effect				(combat_action,eWorldPropertyShouldKneel,	false);
	add_effect				(combat_action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorStunned,						combat_action);

	combat_action			= xr_new<CStalkerCombatActionFrightened>	(m_object,"frightened");
	add_condition			(combat_action,eWorldPropertyShouldKneel,	false);
	add_condition			(combat_action,eWorldPropertyShouldCower,	true);
	add_effect				(combat_action,eWorldPropertyShouldCower,	false);
	add_effect				(combat_action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorFrightened,					combat_action);

	combat_action			= xr_new<CStalkerCombatActionBlinded>	(m_object,"blinded");
	add_condition			(combat_action,eWorldPropertyShouldKneel,	false);
	add_condition			(combat_action,eWorldPropertyShouldCower,	false);
	add_condition			(combat_action,eWorldPropertyShouldGrope,	true);
	add_effect				(combat_action,eWorldPropertyShouldGrope,	false);
	add_effect				(combat_action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorBlinded,						combat_action);
}
