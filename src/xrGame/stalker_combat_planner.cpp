////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_planner.cpp
//	Created 	: 25.03.2004
//  Modified 	: 27.09.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker combat planner
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_combat_planner.h"
#include "stalker_combat_actions.h"
#include "stalker_thing_actions.h"
#include "stalker_danger_property_evaluators.h"
#include "stalker_decision_space.h"
#include "stalker_property_evaluators.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/stalker/ai_stalker_impl.h" 
#include "script_game_object.h"
#include "cover_evaluators.h"
#include "cover_manager.h"
#include "cover_point.h"
#include "stalker_movement_restriction.h"
#include "memory_manager.h"
#include "visual_memory_manager.h"
#include "enemy_manager.h"
#include "danger_manager.h"
#include "sound_player.h"
#include "missile.h"
#include "explosive.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "agent_plan_manager.h"
#include "member_order.h"
#include "ai/stalker/ai_stalker_space.h"
#include "stalker_planner.h"
#include "stalker_kill_wounded_planner.h"
#include "stalker_search_planner.h"
#include "stalker_movement_manager.h"
#include "stalker_animation_manager.h"

using namespace StalkerSpace;
using namespace StalkerDecisionSpace;

CStalkerCombatPlanner::CStalkerCombatPlanner	(CAI_Stalker *object, LPCSTR action_name) :
	inherited									(object,action_name)
{
}

CStalkerCombatPlanner::~CStalkerCombatPlanner	()
{
	CAI_Stalker::on_best_cover_changed_delegate	temp;
	temp.bind									(this,&CStalkerCombatPlanner::on_best_cover_changed);
	object().unsubscribe_on_best_cover_changed	(temp);
}

void CStalkerCombatPlanner::on_best_cover_changed(const CCoverPoint *new_cover, const CCoverPoint *old_cover)
{
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyInCover,			false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyLookedOut,		false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyPositionHolded,	false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyEnemyDetoured,	false);
}

void CStalkerCombatPlanner::setup				(CAI_Stalker *object, CPropertyStorage *storage)
{
	inherited::setup			(object,storage);

	CScriptActionPlanner::m_storage.set_property(eWorldPropertyInCover,				false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyLookedOut,			false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyPositionHolded,		false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyEnemyDetoured,		false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyUseSuddenness,		true);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyUseCrouchToLookOut,	true);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyKilledWounded,		false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToThrowGrenade, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToJumpOver, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToAttackMelee, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToAttackClose, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToKickThing, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToClimb, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToLaunchGrenade, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToKneel, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToCower, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToGrope, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToHeal, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToLieDown, false);

	this->object().brain().CStalkerPlanner::m_storage.set_property(eWorldPropertyCriticallyWounded,	false);
	
	clear					();
	add_evaluators			();
	add_actions				();

	CAI_Stalker::on_best_cover_changed_delegate		temp;
	temp.bind										(this,&CStalkerCombatPlanner::on_best_cover_changed);
	this->object().subscribe_on_best_cover_changed	(temp);
}

void CStalkerCombatPlanner::execute				()
{
	inherited::execute		();
}

void CStalkerCombatPlanner::update				()
{
	object().react_on_grenades		();
	object().update_discovery		();
	object().update_stance			();
	object().update_ambush			();
	if (object().makes_use_of_smoke())
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyPositionHolded,	true);
	// nobody steals up to one who is too strong for him
	if (object().outmatched())
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyUseSuddenness,	false);

	if (!CStalkerCombatActionGlobalAnimation::update_started(*this))
		inherited::update			();
	if ((Device.dwTimeGlobal/1000 + object().ID())%3 == 0) { // PROBE
		static xr_map<u16,u32> last; u32 &t = last[object().ID()]; if (t != Device.dwTimeGlobal/3000) { t = Device.dwTimeGlobal/3000; // PROBE
			CPropertyStorage &s = CScriptActionPlanner::m_storage; const CEntityAlive *e = object().memory().enemy().selected(); // PROBE
			Msg("PROBE_ACT %d act %d in_cover %d looked %d held %d detoured %d sudden %d sees %d enemy %d seen %d ms ago, move %d body %d done %d speed %.1f cover %d smart %d",object().ID(),initialized() ? current_action_id() : -1,s.property(eWorldPropertyInCover),s.property(eWorldPropertyLookedOut),s.property(eWorldPropertyPositionHolded),s.property(eWorldPropertyEnemyDetoured),s.property(eWorldPropertyUseSuddenness),e && object().memory().visual().visible_now(e),e ? e->ID() : -1,e ? Device.dwTimeGlobal - object().memory().visual().visible_object_time_last_seen(e) : 0,int(object().movement().movement_type()),int(object().movement().body_state()),object().movement().path_completed(),object().movement().speed(),object().current_best_cover() != 0,object().current_best_cover() && e && object().best_loophole(*object().current_best_cover(),e->Position()) != 0); } } // PROBE

	object().react_on_member_death	();

//	const CEntityAlive				*enemy = object().memory().enemy().selected();
//	VERIFY							(enemy);
//	const CAI_Stalker				*stalker = smart_cast<const CAI_Stalker*>(enemy);
//	m_last_wounded					= stalker && stalker->wounded();
}

void CStalkerCombatPlanner::initialize			()
{
	inherited::initialize	();

	if (!m_loaded) {
		
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyInCover,			false);
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyLookedOut,		false);
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyPositionHolded,	false);
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyEnemyDetoured,	false);
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyUseSuddenness,	true);
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyKilledWounded,	false);

		object().brain().CStalkerPlanner::m_storage.set_property(eWorldPropertyCriticallyWounded,	false);
	}
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToThrowGrenade, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToJumpOver, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToAttackMelee, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToAttackClose, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToKickThing, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToClimb, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToLaunchGrenade, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToKneel, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToCower, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToGrope, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToHeal, false);
	CScriptActionPlanner::m_storage.set_property(eWorldPropertyStartedToLieDown, false);

	object().agent_manager().member().member(m_object).cover(0);
	// this is fake, should be revisited
	// we must clear path, since it can be built using eMentalStateFree velocities
	// and our new path may not be ready
	object().movement().clear_path();

	object().m_clutched_hammer_enabled	= true;

	m_last_enemy_id			= u16(-1);
	m_last_level_time		= 0;
	m_last_wounded			= false;

	if (!m_loaded && object().memory().enemy().selected()) {
		CVisualMemoryManager*visual_memory_manager = object().memory().enemy().selected()->visual_memory();
		VERIFY				(visual_memory_manager);
		// nobody steals up to a beast, and a sniper to nobody
		CScriptActionPlanner::m_storage.set_property(eWorldPropertyUseSuddenness,	object().memory().enemy().selected()->human_being() && !object().sniper() && !visual_memory_manager->visible_now(&object()));
	}

	m_loaded				= false;

	if (!object().agent_manager().member().combat_members().empty() && !object().agent_manager().plan().can_steal_up(&object()))
		CScriptActionPlanner::m_storage.set_property		(eWorldPropertyUseSuddenness,	false);

//  this is possible when i enter combat when it is wait after combat stage
//	VERIFY					(object().memory().enemy().selected());

	// it tells whether he cries out
	object().update_stance			();
	if (m_object->memory().visual().visible_now(m_object->memory().enemy().selected())) {
		if (m_object->memory().enemy().selected()->human_being())
			if (object().agent_manager().member().members().size() > 1)
				if (!CScriptActionPlanner::m_storage.property(eWorldPropertyUseSuddenness))
					object().agent_manager().member().cry_noninfo_phrase	(&object(),eStalkerSoundAlarm);
	}

	object().agent_manager().member().register_in_combat	(m_object);
}

void CStalkerCombatPlanner::finalize			()
{
	inherited::finalize		();

	if (!object().g_Alive())
		return;

	object().memory().danger().time_line					(Device.dwTimeGlobal + 3000);
	if (object().agent_manager().member().registered_in_combat(m_object))
		object().agent_manager().member().unregister_in_combat	(m_object);

	object().m_clutched_hammer_enabled						= false;

//	object().sound().remove_active_sounds					(eStalkerSoundMaskNoDanger);
}

void CStalkerCombatPlanner::add_evaluators		()
{
	add_evaluator			(eWorldPropertyPureEnemy		,xr_new<CStalkerPropertyEvaluatorEnemies>			(m_object,"is_there_enemies",0));
	add_evaluator			(eWorldPropertyEnemy			,xr_new<CStalkerPropertyEvaluatorEnemies>			(m_object,"is_there_enemies_delayed",POST_COMBAT_WAIT_INTERVAL,&m_last_wounded));
	add_evaluator			(eWorldPropertySeeEnemy			,xr_new<CStalkerPropertyEvaluatorSeeEnemy>			(m_object,"see enemy"));
	add_evaluator			(eWorldPropertyEnemySeeMe		,xr_new<CStalkerPropertyEvaluatorEnemySeeMe>		(m_object,"enemy see me"));
	add_evaluator			(eWorldPropertyItemToKill		,xr_new<CStalkerPropertyEvaluatorItemToKill>		(m_object,"item to kill"));
	add_evaluator			(eWorldPropertyItemCanKill		,xr_new<CStalkerPropertyEvaluatorItemCanKill>		(m_object,"item can kill"));
	add_evaluator			(eWorldPropertyFoundItemToKill	,xr_new<CStalkerPropertyEvaluatorFoundItemToKill>	(m_object,"found item to kill"));
	add_evaluator			(eWorldPropertyFoundAmmo		,xr_new<CStalkerPropertyEvaluatorFoundAmmo>			(m_object,"found ammo"));
	add_evaluator			(eWorldPropertyReadyToKill		,xr_new<CStalkerPropertyEvaluatorReadyToKill>		(m_object,"ready to kill"));
	add_evaluator			(eWorldPropertyReadyToDetour	,xr_new<CStalkerPropertyEvaluatorReadyToDetour>		(m_object,"ready to detour"));
	add_evaluator			(eWorldPropertyPanic			,xr_new<CStalkerPropertyEvaluatorPanic>				(m_object,"panic"));
	add_evaluator			(eWorldPropertyDangerGrenade	,xr_new<CStalkerPropertyEvaluatorGrenadeToExplode>	(m_object,"is there grenade to explode"));
	add_evaluator			(eWorldPropertyEnemyWounded		,xr_new<CStalkerPropertyEvaluatorEnemyWounded>		(m_object,"is enemy wounded"));
	add_evaluator			(eWorldPropertyPlayerOnThePath	,xr_new<CStalkerPropertyEvaluatorPlayerOnThePath>	(m_object,"player on the path"));
	add_evaluator			(eWorldPropertyEnemyCriticallyWounded	,xr_new<CStalkerPropertyEvaluatorEnemyCriticallyWounded>	(m_object,"enemy_critically_wounded"));
	
	add_evaluator			(eWorldPropertyInCover			,xr_new<CStalkerPropertyEvaluatorMember>			((CPropertyStorage*)0,eWorldPropertyInCover,true,true,"in cover"));
	add_evaluator			(eWorldPropertyLookedOut		,xr_new<CStalkerPropertyEvaluatorMember>			((CPropertyStorage*)0,eWorldPropertyLookedOut,true,true,"looked out"));
	add_evaluator			(eWorldPropertyPositionHolded	,xr_new<CStalkerPropertyEvaluatorMember>			((CPropertyStorage*)0,eWorldPropertyPositionHolded,true,true,"position holded"));
	add_evaluator			(eWorldPropertyEnemyDetoured	,xr_new<CStalkerPropertyEvaluatorMember>			((CPropertyStorage*)0,eWorldPropertyEnemyDetoured,true,true,"enemy detoured"));
	add_evaluator			(eWorldPropertyUseSuddenness	,xr_new<CStalkerPropertyEvaluatorMember>			((CPropertyStorage*)0,eWorldPropertyUseSuddenness,true,true,"use suddenness"));
	add_evaluator			(eWorldPropertyCriticallyWounded,xr_new<CStalkerPropertyEvaluatorCriticallyWounded>	(m_object,"critically wounded"));
	add_evaluator			(eWorldPropertyKilledWounded	,xr_new<CStalkerPropertyEvaluatorMember>			(&object().brain().CStalkerPlanner::m_storage,eWorldPropertyKilledWounded,true,true,"killed critically wounded"));

	add_evaluator           (eWorldPropertyShouldThrowGrenade, new CStalkerPropertyEvaluatorShouldThrowGrenade  (m_object, "should throw grenade"));
	add_evaluator			(eWorldPropertyShouldJumpOver	,xr_new<CStalkerPropertyEvaluatorShouldJumpOver>	(m_object,"should jump over"));
	add_evaluator			(eWorldPropertyShouldAttackMelee,xr_new<CStalkerPropertyEvaluatorShouldAttackMelee>	(m_object,"should attack melee"));
	add_evaluator			(eWorldPropertyShouldAttackClose,xr_new<CStalkerPropertyEvaluatorShouldAttackClose>	(m_object,"should attack close"));
	add_evaluator			(eWorldPropertyShouldKickThing	,xr_new<CStalkerPropertyEvaluatorShouldKickThing>	(m_object,"should kick thing"));
	add_evaluator			(eWorldPropertyShouldClimb		,xr_new<CStalkerPropertyEvaluatorShouldClimb>		(m_object,"should climb"));
	add_evaluator			(eWorldPropertyShouldKneel		,xr_new<CStalkerPropertyEvaluatorShouldKneel>		(m_object,"should kneel"));
	add_evaluator			(eWorldPropertyShouldCower		,xr_new<CStalkerPropertyEvaluatorShouldCower>		(m_object,"should cower"));
	add_evaluator			(eWorldPropertyShouldGrope		,xr_new<CStalkerPropertyEvaluatorShouldGrope>		(m_object,"should grope"));
	add_evaluator			(eWorldPropertyShouldLaunchGrenade,xr_new<CStalkerPropertyEvaluatorShouldLaunchGrenade>	(m_object,"should launch grenade"));
	add_evaluator			(eWorldPropertyShouldHelpWounded,xr_new<CStalkerPropertyEvaluatorShouldHelpWounded>	(m_object,"should help wounded"));
	add_evaluator			(eWorldPropertyShouldDragWounded,xr_new<CStalkerPropertyEvaluatorShouldDragWounded>	(m_object,"should drag wounded"));
	add_evaluator			(eWorldPropertyShouldHeal		,xr_new<CStalkerPropertyEvaluatorShouldHeal>		(m_object,"should heal"));
	add_evaluator			(eWorldPropertyShouldSearchBody	,xr_new<CStalkerPropertyEvaluatorShouldSearchBody>	(m_object,"should search body"));
	add_evaluator			(eWorldPropertyInSmartCover		,xr_new<CStalkerPropertyEvaluatorInSmartCover>		(m_object,"in smart cover"));

}

void CStalkerCombatPlanner::add_actions			()
{
	CStalkerActionBase		*action;

	action					= xr_new<CStalkerActionGetItemToKill>	(m_object,"get_item_to_kill");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyFoundItemToKill,	true);
	add_condition			(action,eWorldPropertyItemToKill,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_effect				(action,eWorldPropertyItemToKill,		true);
	add_effect				(action,eWorldPropertyItemCanKill,		true);
	add_operator			(eWorldOperatorGetItemToKill,			action);

	action					= xr_new<CStalkerActionMakeItemKilling>	(m_object,"make_item_killing");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyFoundAmmo,		true);
	add_condition			(action,eWorldPropertyItemCanKill,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_effect				(action,eWorldPropertyItemCanKill,		true);
	add_operator			(eWorldOperatorMakeItemKilling,			action);

	action					= xr_new<CStalkerActionRetreatFromEnemy>(m_object,"retreat_from_enemy");
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_effect				(action,eWorldPropertyPureEnemy,		false);
	add_operator			(eWorldOperatorRetreatFromEnemy,		action);
	
	action					= xr_new<CStalkerActionGetReadyToKill>	(true,m_object,"get_ready_to_kill");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyItemToKill,		true);
	add_condition			(action,eWorldPropertyItemCanKill,		true);
	add_condition			(action,eWorldPropertyReadyToKill,		false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	false);
	add_condition           (action, eWorldPropertyShouldThrowGrenade, false);

	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyReadyToKill,		true);

	add_effect				(action,eWorldPropertyInCover,			false);
	add_effect				(action,eWorldPropertyLookedOut,		false);
	add_effect				(action,eWorldPropertyPositionHolded,	false);
	add_effect				(action,eWorldPropertyEnemyDetoured,	false);

	add_operator			(eWorldOperatorGetReadyToKill,			action);

	action					= xr_new<CStalkerActionGetReadyToKill>	(false,m_object,"get_ready_to_detour");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyItemToKill,		true);
	add_condition			(action,eWorldPropertyItemCanKill,		true);
	add_condition			(action,eWorldPropertyReadyToDetour,	false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyReadyToDetour,	true);
	add_operator			(eWorldOperatorGetReadyToDetour,		action);

	action					= xr_new<CStalkerActionKillEnemy>		(m_object,"kill_enemy");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
	add_condition			(action,eWorldPropertySeeEnemy,			true);
	add_condition			(action,eWorldPropertyInCover,			true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyPureEnemy,		false);

	add_effect				(action,eWorldPropertyLookedOut,		false);
	add_effect				(action,eWorldPropertyPositionHolded,	false);
	add_effect				(action,eWorldPropertyEnemyDetoured,	false);

	add_operator			(eWorldOperatorKillEnemy,				action);

	action					= xr_new<CStalkerActionTakeCover>		(m_object,"take_cover");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyItemToKill,		true);
	add_condition			(action,eWorldPropertyItemCanKill,		true);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
	add_condition			(action,eWorldPropertyInCover,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyInCover,			true);
	
	add_effect				(action,eWorldPropertyLookedOut,		false);
	add_effect				(action,eWorldPropertyPositionHolded,	false);
	add_effect				(action,eWorldPropertyEnemyDetoured,	false);

	add_operator			(eWorldOperatorTakeCover,				action);

	action					= xr_new<CStalkerActionLookOut>			(m_object,"look_out");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
	add_condition			(action,eWorldPropertyInCover,			true);
	add_condition			(action,eWorldPropertyLookedOut,		false);
	add_condition			(action,eWorldPropertySeeEnemy,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	false);
	add_condition           (action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyLookedOut,		true);
	add_operator			(eWorldOperatorLookOut,					action);

	action					= xr_new<CStalkerActionHoldPosition>	(m_object,"hold_position");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
	add_condition			(action,eWorldPropertyInCover,			true);
	add_condition			(action,eWorldPropertyLookedOut,		true);
	add_condition			(action,eWorldPropertySeeEnemy,			false);
	add_condition			(action,eWorldPropertyPositionHolded,	false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	false);
	add_condition           (action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyInCover,			false);
	add_effect				(action,eWorldPropertyPositionHolded,	true);
	add_operator			(eWorldOperatorHoldPosition,			action);

	action					= xr_new<CStalkerActionDetourEnemy>		(m_object,"detour_enemy");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
	add_condition			(action,eWorldPropertyReadyToDetour,	true);
	add_condition			(action,eWorldPropertyInCover,			false);
	add_condition			(action,eWorldPropertyEnemyDetoured,	false);
	add_condition			(action,eWorldPropertySeeEnemy,			false);
	add_condition			(action,eWorldPropertyLookedOut,		true);
	add_condition			(action,eWorldPropertyPositionHolded,	true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	false);
	add_condition           (action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyEnemyDetoured,	true);
	add_operator			(eWorldOperatorDetourEnemy,				action);

	CStalkerSearchPlanner	*search_planner = xr_new<CStalkerSearchPlanner>	(m_object,"search_enemy");
	add_condition			(search_planner,eWorldPropertyCriticallyWounded,false);
	add_condition			(search_planner,eWorldPropertyDangerGrenade,	false);
	add_condition			(search_planner,eWorldPropertyUseSuddenness,	false);
	add_condition			(search_planner,eWorldPropertyReadyToKill,		true);
	add_condition			(search_planner,eWorldPropertySeeEnemy,			false);
	add_condition			(search_planner,eWorldPropertyInCover,			false);
	add_condition			(search_planner,eWorldPropertyLookedOut,		true);
	add_condition			(search_planner,eWorldPropertyPositionHolded,	true);
	add_condition			(search_planner,eWorldPropertyEnemyDetoured,	true);
	add_condition			(search_planner,eWorldPropertyPanic,			false);
	add_condition			(search_planner,eWorldPropertyEnemyWounded,		false);
	add_condition			(search_planner,eWorldPropertyPlayerOnThePath,	false);
	add_condition           (search_planner,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(search_planner,eWorldPropertyInSmartCover,	false);
	add_condition			(search_planner,eWorldPropertyShouldJumpOver,	false);
	add_condition			(search_planner,eWorldPropertyShouldAttackMelee,false);
	add_condition			(search_planner,eWorldPropertyShouldHeal,		false);
	add_condition			(search_planner,eWorldPropertyShouldHelpWounded,false);
	add_condition			(search_planner,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(search_planner,eWorldPropertyShouldAttackClose,false);
	add_effect				(search_planner,eWorldPropertyPureEnemy,		false);
	add_operator			(eWorldOperatorSearchEnemy,				search_planner);

	action					= xr_new<CStalkerActionKillEnemy>(m_object,"kill_if_not_visible");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
//	add_condition			(action,eWorldPropertyReadyToDetour,	true);
//	add_condition			(action,eWorldPropertyInCover,			false);
//	add_condition			(action,eWorldPropertyEnemyDetoured,	false);
	add_condition			(action,eWorldPropertySeeEnemy,			true);
	add_condition			(action,eWorldPropertyEnemySeeMe,		false);
//	add_condition			(action,eWorldPropertyLookedOut,		true);
//	add_condition			(action,eWorldPropertyPositionHolded,	true);
//	add_effect				(action,eWorldPropertyEnemyDetoured,	true);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyPureEnemy,		false);
	add_operator			(eWorldOperatorKillEnemyIfNotVisible,	action);

	action					= xr_new<CStalkerActionKillEnemy>(m_object,"kill_if_critically_wounded");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyReadyToKill,		true);
//	add_condition			(action,eWorldPropertyReadyToDetour,	true);
//	add_condition			(action,eWorldPropertyInCover,			false);
//	add_condition			(action,eWorldPropertyEnemyDetoured,	false);
	add_condition			(action,eWorldPropertySeeEnemy,			true);
	add_condition			(action,eWorldPropertyEnemyCriticallyWounded,true);
//	add_condition			(action,eWorldPropertyLookedOut,		true);
//	add_condition			(action,eWorldPropertyPositionHolded,	true);
//	add_effect				(action,eWorldPropertyEnemyDetoured,	true);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyPureEnemy,		false);
	add_operator			(eWorldOperatorKillEnemyIfCriticallyWounded,action);

	action					= xr_new<CStalkerActionPostCombatWait>	(m_object,"post_combat_wait");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		false);
	add_condition			(action,eWorldPropertyEnemy,			true);
	add_condition			(action,eWorldPropertyShouldSearchBody,	false);
	add_effect				(action,eWorldPropertyEnemy,			false);
	add_operator			(eWorldOperatorPostCombatWait,			action);

	action					= xr_new<CStalkerActionHideFromGrenade>	(m_object,"hide from grenade");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	true);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_effect				(action,eWorldPropertyEnemy,			false);
	
	add_effect				(action,eWorldPropertyInCover,			false);
	add_effect				(action,eWorldPropertyLookedOut,		false);
	add_effect				(action,eWorldPropertyPositionHolded,	false);
	add_effect				(action,eWorldPropertyEnemyDetoured,	false);

	add_operator			(eWorldOperatorHideFromGrenade,			action);

	action					= xr_new<CStalkerActionSuddenAttack>	(m_object,"sudden attack");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	true);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_condition			(action,eWorldPropertyShouldSearchBody,	false);
	add_effect				(action,eWorldPropertyEnemy,			false);
	add_operator			(eWorldOperatorSuddenAttack,			action);

	action					= xr_new<CStalkerActionKillEnemyIfPlayerOnThePath>	(m_object,"kill enemy, if player is on my path");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertySeeEnemy,			true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyPlayerOnThePath,	true);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyInSmartCover,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_effect				(action,eWorldPropertyEnemy,			false);

	add_effect				(action,eWorldPropertyInCover,			false);
	add_effect				(action,eWorldPropertyLookedOut,		false);
	add_effect				(action,eWorldPropertyPositionHolded,	false);
	add_effect				(action,eWorldPropertyEnemyDetoured,	false);

	add_operator			(eWorldOperatorKillEnemyIfPlayerOnThePath,	action);

	CStalkerKillWoundedPlanner	*planner = xr_new<CStalkerKillWoundedPlanner>	(m_object,"kill wounded enemy");
	add_condition			(planner,eWorldPropertyCriticallyWounded,false);
	add_condition			(planner,eWorldPropertyDangerGrenade,	false);
	add_condition			(planner,eWorldPropertyEnemyWounded,	true);
	add_condition			(planner,eWorldPropertyEnemy,			true);
	add_effect				(planner,eWorldPropertyEnemy,			false);
	add_operator			(eWorldOperatorKillWoundedEnemy,		planner);

	action					= xr_new<CStalkerActionCriticalHit>	(m_object,"critical hit");
	add_condition			(action,eWorldPropertyCriticallyWounded,true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyShouldKneel,		false);
	add_condition			(action,eWorldPropertyShouldCower,		false);
	add_condition			(action,eWorldPropertyShouldGrope,		false);
	add_effect				(action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorCriticallyWounded,		action);

	action					= xr_new<CStalkerCombatActionStunned>	(m_object,"stunned");
	add_condition			(action,eWorldPropertyShouldKneel,		true);
	add_effect				(action,eWorldPropertyShouldKneel,		false);
	add_effect				(action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorStunned,					action);

	action					= xr_new<CStalkerCombatActionFrightened>	(m_object,"frightened");
	add_condition			(action,eWorldPropertyShouldKneel,		false);
	add_condition			(action,eWorldPropertyShouldCower,		true);
	add_effect				(action,eWorldPropertyShouldCower,		false);
	add_effect				(action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorFrightened,				action);

	action					= xr_new<CStalkerCombatActionBlinded>	(m_object,"blinded");
	add_condition			(action,eWorldPropertyShouldKneel,		false);
	add_condition			(action,eWorldPropertyShouldCower,		false);
	add_condition			(action,eWorldPropertyShouldGrope,		true);
	add_effect				(action,eWorldPropertyShouldGrope,		false);
	add_effect				(action,eWorldPropertyCriticallyWounded,false);
	add_operator			(eWorldOperatorBlinded,					action);

	action = new CStalkerCombatActionThrowGrenade(m_object, "throw_grenade");
	//	add_condition			(action,eWorldPropertyInCover,				true);
	//	add_condition			(action,eWorldPropertySeeEnemy,				false);
	add_condition(action, eWorldPropertyCriticallyWounded, false);
	add_condition(action, eWorldPropertyPanic, false);
	add_condition(action, eWorldPropertyEnemyWounded, false);
	add_condition(action, eWorldPropertyUseSuddenness, false);
	add_condition(action, eWorldPropertyDangerGrenade, false);
	add_condition(action, eWorldPropertyPureEnemy, true);
	add_condition(action, eWorldPropertyShouldThrowGrenade, true);
	add_effect(action, eWorldPropertyShouldThrowGrenade, false);
	add_operator(eWorldOperatorThrowGrenade, action);

	// it has no other conditions : without it nothing can be done when he should jump
	action					= xr_new<CStalkerCombatActionJumpOver>	(m_object,"jump_over");
	add_condition			(action,eWorldPropertyShouldJumpOver,	true);
	add_effect				(action,eWorldPropertyShouldJumpOver,	false);
	add_operator			(eWorldOperatorJumpOver,				action);

	action					= xr_new<CStalkerCombatActionAttackMelee>	(m_object,"attack_melee");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		true);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,true);
	add_effect				(action,eWorldPropertyShouldAttackMelee,false);
	add_operator			(eWorldOperatorAttackMelee,				action);

	action					= xr_new<CStalkerCombatActionAttackClose>	(m_object,"attack_close");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldAttackClose,true);
	add_effect				(action,eWorldPropertyShouldAttackClose,false);
	add_operator			(eWorldOperatorAttackClose,				action);

	action					= xr_new<CStalkerCombatActionLaunchGrenade>	(m_object,"launch_grenade");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,true);
	add_effect				(action,eWorldPropertyShouldLaunchGrenade,false);
	add_operator			(eWorldOperatorLaunchGrenade,			action);

	// the one who throws or launches a grenade, or jumps, ends it first
	action					= xr_new<CStalkerCombatActionHelpWounded>	(m_object,"help_wounded");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldDragWounded,false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,true);
	add_effect				(action,eWorldPropertyShouldHelpWounded,false);
	add_operator			(eWorldOperatorHelpWounded,				action);

	// out of the fire first
	action					= xr_new<CStalkerCombatActionDragWounded>	(m_object,"drag_wounded");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldDragWounded,true);
	add_effect				(action,eWorldPropertyShouldDragWounded,false);
	add_operator			(eWorldOperatorDragWounded,				action);

	// it has no other conditions, the evaluator has all of them
	action					= xr_new<CStalkerCombatActionHeal>	(m_object,"heal");
	add_condition			(action,eWorldPropertyShouldHeal,		true);
	add_effect				(action,eWorldPropertyShouldHeal,		false);
	add_operator			(eWorldOperatorHeal,					action);

	// the fight is over, the wait after it goes on when he has done it
	action					= xr_new<CStalkerCombatActionSearchBody>	(m_object,"search_body");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		false);
	add_condition			(action,eWorldPropertyShouldSearchBody,	true);
	add_effect				(action,eWorldPropertyShouldSearchBody,	false);
	add_operator			(eWorldOperatorSearchBody,				action);

	action					= xr_new<CStalkerCombatActionSmartCover>	(m_object,"in_smart_cover");
	add_condition			(action,eWorldPropertyCriticallyWounded,false);
	add_condition			(action,eWorldPropertyDangerGrenade,	false);
	add_condition			(action,eWorldPropertyUseSuddenness,	false);
	add_condition			(action,eWorldPropertyPureEnemy,		true);
	add_condition			(action,eWorldPropertyItemToKill,		true);
	add_condition			(action,eWorldPropertyItemCanKill,		true);
	add_condition			(action,eWorldPropertyPanic,			false);
	add_condition			(action,eWorldPropertyEnemyWounded,		false);
	add_condition			(action,eWorldPropertyShouldThrowGrenade, false);
	add_condition			(action,eWorldPropertyInSmartCover,		true);
	add_condition			(action,eWorldPropertyShouldJumpOver,	false);
	add_condition			(action,eWorldPropertyShouldAttackMelee,false);
	add_condition			(action,eWorldPropertyShouldHeal,		false);
	add_condition			(action,eWorldPropertyShouldHelpWounded,false);
	add_condition			(action,eWorldPropertyShouldLaunchGrenade,false);
	add_condition			(action,eWorldPropertyShouldAttackClose,false);
	add_effect				(action,eWorldPropertyInSmartCover,		false);
	add_operator			(eWorldOperatorInSmartCover,			action);

	add_thing_actions		();
}

// they have no other conditions, the evaluators have all of them, and whatever he was doing waits
void CStalkerCombatPlanner::add_thing_actions	()
{
	CStalkerActionBase		*action = xr_new<CStalkerCombatActionClimb>		(m_object,"climb");
	add_condition			(action,eWorldPropertyShouldClimb,		true);
	add_effect				(action,eWorldPropertyShouldClimb,		false);
	add_operator			(eWorldOperatorClimb,					action);

	action					= xr_new<CStalkerCombatActionKickThing>	(m_object,"kick_thing");
	add_condition			(action,eWorldPropertyShouldClimb,		false);
	add_condition			(action,eWorldPropertyShouldKickThing,	true);
	add_effect				(action,eWorldPropertyShouldKickThing,	false);
	add_operator			(eWorldOperatorKickThing,				action);

	static const EWorldOperators	operators[] = {
		eWorldOperatorGetItemToKill,
		eWorldOperatorMakeItemKilling,
		eWorldOperatorRetreatFromEnemy,
		eWorldOperatorGetReadyToKill,
		eWorldOperatorGetReadyToDetour,
		eWorldOperatorKillEnemy,
		eWorldOperatorTakeCover,
		eWorldOperatorLookOut,
		eWorldOperatorHoldPosition,
		eWorldOperatorDetourEnemy,
		eWorldOperatorSearchEnemy,
		eWorldOperatorKillEnemyIfNotVisible,
		eWorldOperatorKillEnemyIfCriticallyWounded,
		eWorldOperatorKillEnemyIfPlayerOnThePath,
		eWorldOperatorAttackClose,
		eWorldOperatorHelpWounded,
		eWorldOperatorDragWounded,
	};
	for (EWorldOperators id : operators) {
		add_condition		(&this->action(id),eWorldPropertyShouldKickThing,false);
		add_condition		(&this->action(id),eWorldPropertyShouldClimb,false);
	}
}

void CStalkerCombatPlanner::save(NET_Packet &packet)
{
	inherited::save			(packet);
}

void CStalkerCombatPlanner::load(IReader &packet)
{
	inherited::load			(packet);
}
