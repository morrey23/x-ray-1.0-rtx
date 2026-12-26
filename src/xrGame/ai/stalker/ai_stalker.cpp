////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker.cpp
//	Created 	: 25.02.2003
//  Modified 	: 25.02.2003
//	Author		: Dmitriy Iassenev
//	Description : AI Behaviour for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "ai_stalker.h"
#include "../ai_monsters_misc.h"
#include "../../weapon.h"
#include "../../hit.h"
#include "../../phdestroyable.h"
#include "../../CharacterPhysicsSupport.h"
#include "../../script_entity_action.h"
#include "../../game_level_cross_table.h"
#include "../../game_graph.h"
#include "../../inventory.h"
#include "../../artifact.h"
#include "../../phmovementcontrol.h"
#include "../../xrserver_objects_alife_monsters.h"
#include "../../cover_evaluators.h"
#include "../../xrserver.h"
#include "../../xr_level_controller.h"
#include "../../hudmanager.h"
#include "../../clsid_game.h"
#include "../../../Include/xrRender/Kinematics.h"
#include "../../character_info.h"
#include "../../actor.h"
#include "../../relation_registry.h"
#include "../../stalker_animation_manager.h"
#include "../../stalker_planner.h"
#include "../../script_game_object.h"
#include "../../detail_path_manager.h"
#include "../../agent_manager.h"
#include "../../probe_cost.h" // PROBE
#include "../../agent_corpse_manager.h"
#include "../../agent_plan_manager.h"
#include "../../object_handler_planner.h"
#include "../../object_handler_space.h"
#include "../../memory_manager.h"
#include "../../sight_manager.h"
#include "../../ai_object_location.h"
#include "../../stalker_movement_manager_obstacles.h"
#include "../../entitycondition.h"
#include "../../script_engine.h"
#include "ai_stalker_impl.h"
#include "../../sound_player.h"
#include "../../stalker_sound_data.h"
#include "../../stalker_sound_data_visitor.h"
#include "ai_stalker_space.h"
#include "../../mt_config.h"
#include "../../effectorshot.h"
#include "../../visual_memory_manager.h"
#include "../../enemy_manager.h"
#include "../../alife_human_brain.h"
#include "../../profiler.h"
#include "../../BoneProtections.h"
#include "../../dragged_body.h"
#include "../../stalker_animation_names.h"
#include "../../stalker_decision_space.h"
#include "../../stalker_thing_actions.h"
#include "../../agent_member_manager.h"
#include "../../danger_manager.h"
#include "../../danger_object.h"
#include "../../seniority_hierarchy_holder.h"
#include "../../team_hierarchy_holder.h"
#include "../../squad_hierarchy_holder.h"
#include "../../group_hierarchy_holder.h"
#include "../../location_manager.h"

#ifdef DEBUG
#	include "../../alife_simulator.h"
#	include "../../alife_object_registry.h"
#	include "../../level.h"
#	include "../../map_location.h"
#	include "../../map_manager.h"
#endif // DEBUG

using namespace StalkerSpace;

extern int g_AI_inactive_time;

CAI_Stalker::CAI_Stalker() :
m_sniper_update_rate(false),
m_sniper_fire_mode(false),
m_take_items_enabled(true),
m_death_sound_enabled(true)
{
	m_sound_user_data_visitor = 0;
	m_movement_manager = 0;
	m_group_behaviour = true;
	m_boneHitProtection = NULL;
	m_power_fx_factor = flt_max;
	m_wounded = false;
	m_crawl_motion = eCrawlMotionNone;
	m_dragged_body = 0;
#ifdef DEBUG
	m_debug_planner = 0;
	m_dbg_hud_draw = false;
#endif // DEBUG
	m_registered_in_combat_on_migration = false;
}

CAI_Stalker::~CAI_Stalker()
{
	xr_delete(m_pPhysics_support);
	xr_delete(m_animation_manager);
	xr_delete(m_brain);
	xr_delete(m_sight_manager);
	xr_delete(m_weapon_shot_effector);
	xr_delete(m_sound_user_data_visitor);
}

void CAI_Stalker::reinit()
{
	CObjectHandler::reinit(this);
	sight().reinit();
	CCustomMonster::reinit();
	animation().reinit();
	//	movement().reinit				();

	//загрузка спецевической звуковой схемы для сталкера согласно m_SpecificCharacter
	sound().sound_prefix(SpecificCharacter().sound_voice_prefix());

#ifdef DEBUG_MEMORY_MANAGER
	u32								start = 0;
	if (g_bMEMO)
		start = Memory.mem_usage();
#endif // DEBUG_MEMORY_MANAGER

	LoadSounds(*cNameSect());

#ifdef DEBUG_MEMORY_MANAGER
	if (g_bMEMO)
		Msg("CAI_Stalker::LoadSounds() : %d", Memory.mem_usage() - start);
#endif // DEBUG_MEMORY_MANAGER

	m_pPhysics_support->in_Init();

	m_best_item_to_kill = 0;
	m_best_item_value = 0.f;
	m_best_ammo = 0;
	m_best_found_item_to_kill = 0;
	m_best_found_ammo = 0;
	m_item_actuality = false;
	m_sell_info_actuality = false;

	m_ce_close = xr_new<CCoverEvaluatorCloseToEnemy>(&movement().restrictions());
	m_ce_far = xr_new<CCoverEvaluatorFarFromEnemy>(&movement().restrictions());
	m_ce_best = xr_new<CCoverEvaluatorBest>(&movement().restrictions());
	m_ce_angle = xr_new<CCoverEvaluatorAngle>(&movement().restrictions());
	m_ce_safe = xr_new<CCoverEvaluatorSafe>(&movement().restrictions());
	m_ce_ambush = xr_new<CCoverEvaluatorAmbush>(&movement().restrictions());
	m_ce_best_by_time = xr_new<CCoverEvaluatorBestByTime>(&movement().restrictions());

	m_ce_close->set_inertia(3000);
	m_ce_far->set_inertia(3000);
	m_ce_best->set_inertia(1000);
	m_ce_angle->set_inertia(5000);
	m_ce_safe->set_inertia(1000);
	m_ce_ambush->set_inertia(3000);
	m_ce_best_by_time->set_inertia(1000);

	m_can_kill_enemy = false;
	m_can_kill_member = false;
	m_can_kill_member_time = 0;
	m_shot_count = 0;
	m_discovery = 0.f;
	m_discovery_time = 0;
	m_torch_light_time = 0;
	m_ambush_time = m_ambush_end_time = m_spring_end_time = 0;
	m_ambush_distance = 0.f;
	m_pick_distance = 0.f;
	m_pick_frame_id = 0;

	m_weapon_shot_random_seed = s32(Level().timeServer_Async());

	m_best_cover = 0;
	m_best_cover_actual = false;
	m_left_cover_position.set(0.f, 0.f, 0.f);
	m_left_cover_time = 0;
	m_best_cover_value = flt_max;
	m_best_loophole_cover = 0;
	m_last_jump_time = 0;
	m_last_roll_time = 0;
	m_suppression = 0.f;
	m_suppression_time = 0;
	m_fright = eFrightDeath;
	m_fright_end_time = 0;
	m_enemy_danger = 0.f;
	m_stance = eStanceHold;
	m_recoil = 0.f;
	m_recoil_time = 0;
	m_wound_stage = StalkerSpace::eWoundStageNone;
	m_wound_stage_time = 0;
	m_wound_stagger_time = 0;
	m_fights_on = false;
	m_feigns = false;
	m_ground_normal.set(0.f, 1.f, 0.f);
	m_ground_height = 0.f;
	m_hip_fire_time = 0;
	m_wound_recovery_enabled = false;
	m_medkit_time = 0;
	m_healing = eHealingNone;
	m_healing_stage = StalkerSpace::eWoundStageNone;
	set_crawl_motion(eCrawlMotionNone);
	m_crawl_distance = 0.f;
	m_crawl_time = 0;
	m_seize_end_time = 0;

	m_throw_actual = false;
	m_computed_object_position = Fvector().set(flt_max, flt_max, flt_max);
	m_computed_object_direction = Fvector().set(flt_max, flt_max, flt_max);

	m_throw_target_position = Fvector().set(flt_max, flt_max, flt_max);
	m_throw_ignore_object = 0;

	m_throw_position = Fvector().set(flt_max, flt_max, flt_max);
	m_throw_velocity = Fvector().set(flt_max, flt_max, flt_max);

	m_throw_collide_position = Fvector().set(flt_max, flt_max, flt_max);
	m_throw_enabled = false;

	m_last_throw_time = 0;
	m_last_melee_time = 0;
	m_launch.m_weapon = 0;
	m_launch.m_fires = false;
	m_launch.m_failed_time = 0;
	m_next_launch_time = 0;
	m_last_advance_time = 0;
	m_next_close_attack_time = 0;
	m_thing_end_time = 0;
	m_next_thing_time = 0;
	m_kick.m_thing_id = u16(-1);
	m_next_kick_time = 0;
	m_body_id = u16(-1);
	m_next_search_time = 0;
	m_searched = false;
	m_ledge_found = false;
	m_next_ledge_time = 0;
	m_next_push_time = 0;

	m_can_throw_grenades = true;
	m_throw_time_interval = 12000;
	m_throw_search_time = 0;
	m_own_squad = -1;
	m_own_group = -1;

	brain().CStalkerPlanner::m_storage.set_property(StalkerDecisionSpace::eWorldPropertyCriticallyWounded, false);

	{
		m_critical_wound_weights.clear();
		//		LPCSTR							weights = pSettings->r_string(cNameSect(),"critical_wound_weights");
		LPCSTR							weights = SpecificCharacter().critical_wound_weights();
		string16						temp;
		for (int i = 0, n = _GetItemCount(weights); i<n; ++i)
			m_critical_wound_weights.push_back((float)atof(_GetItem(weights, i, temp)));
	}

	m_update_rotation_on_frame = false;
}

void CAI_Stalker::LoadSounds(LPCSTR section)
{
	LPCSTR							head_bone_name = pSettings->r_string(section, "bone_head");
	sound().add(pSettings->r_string(section, "sound_death"), 100, SOUND_TYPE_MONSTER_DYING, 0, u32(eStalkerSoundMaskDie), eStalkerSoundDie, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_anomaly_death"), 100, SOUND_TYPE_MONSTER_DYING, 0, u32(eStalkerSoundMaskDieInAnomaly), eStalkerSoundDieInAnomaly, head_bone_name, 0);
	sound().add(pSettings->r_string(section, "sound_hit"), 100, SOUND_TYPE_MONSTER_INJURING, 1, u32(eStalkerSoundMaskInjuring), eStalkerSoundInjuring, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_friendly_fire"), 100, SOUND_TYPE_MONSTER_INJURING, 1, u32(eStalkerSoundMaskInjuringByFriend), eStalkerSoundInjuringByFriend, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_panic_human"), 100, SOUND_TYPE_MONSTER_TALKING, 2, u32(eStalkerSoundMaskPanicHuman), eStalkerSoundPanicHuman, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_panic_monster"), 100, SOUND_TYPE_MONSTER_TALKING, 2, u32(eStalkerSoundMaskPanicMonster), eStalkerSoundPanicMonster, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_grenade_alarm"), 100, SOUND_TYPE_MONSTER_TALKING, 3, u32(eStalkerSoundMaskGrenadeAlarm), eStalkerSoundGrenadeAlarm, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_friendly_grenade_alarm"), 100, SOUND_TYPE_MONSTER_TALKING, 3, u32(eStalkerSoundMaskFriendlyGrenadeAlarm), eStalkerSoundFriendlyGrenadeAlarm, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_tolls"), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskTolls), eStalkerSoundTolls, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_wounded"), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskWounded), eStalkerSoundWounded, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_alarm"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskAlarm), eStalkerSoundAlarm, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_attack_no_allies"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskAttackNoAllies), eStalkerSoundAttackNoAllies, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_attack_allies_single_enemy"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskAttackAlliesSingleEnemy), eStalkerSoundAttackAlliesSingleEnemy, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_attack_allies_several_enemies"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskAttackAlliesSeveralEnemies), eStalkerSoundAttackAlliesSeveralEnemies, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_backup"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskBackup), eStalkerSoundBackup, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_detour"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskDetour), eStalkerSoundDetour, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_search1_no_allies"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskSearch1NoAllies), eStalkerSoundSearch1NoAllies, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_search1_with_allies"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskSearch1WithAllies), eStalkerSoundSearch1WithAllies, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_enemy_lost_no_allies"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskEnemyLostNoAllies), eStalkerSoundEnemyLostNoAllies, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_enemy_lost_with_allies"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskEnemyLostWithAllies), eStalkerSoundEnemyLostWithAllies, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_humming"), 100, SOUND_TYPE_MONSTER_TALKING, 6, u32(eStalkerSoundMaskHumming), eStalkerSoundHumming, head_bone_name, 0);
	sound().add(pSettings->r_string(section, "sound_need_backup"), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskNeedBackup), eStalkerSoundNeedBackup, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_running_in_danger"), 100, SOUND_TYPE_MONSTER_TALKING, 6, u32(eStalkerSoundMaskMovingInDanger), eStalkerSoundRunningInDanger, head_bone_name, xr_new<CStalkerSoundData>(this));
	//	sound().add						(pSettings->r_string(section,"sound_walking_in_danger"),			100, SOUND_TYPE_MONSTER_TALKING,	6, u32(eStalkerSoundMaskMovingInDanger),			eStalkerSoundWalkingInDanger,			head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_kill_wounded"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskKillWounded), eStalkerSoundKillWounded, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(READ_IF_EXISTS(pSettings, r_string, section, "sound_help_wounded", ""), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskWounded), eStalkerSoundHelpWounded, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(READ_IF_EXISTS(pSettings, r_string, section, "sound_thanks", ""), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskWounded), eStalkerSoundThanks, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_enemy_critically_wounded"), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskEnemyCriticallyWounded), eStalkerSoundEnemyCriticallyWounded, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_enemy_killed_or_wounded"), 100, SOUND_TYPE_MONSTER_TALKING, 4, u32(eStalkerSoundMaskEnemyKilledOrWounded), eStalkerSoundEnemyKilledOrWounded, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(pSettings->r_string(section, "sound_throw_grenade"), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskThrowGrenade), eStalkerSoundThrowGrenade, head_bone_name, xr_new<CStalkerSoundData>(this));
	sound().add(READ_IF_EXISTS(pSettings, r_string, section, "sound_post_combat", ""), 100, SOUND_TYPE_MONSTER_TALKING, 5, u32(eStalkerSoundMaskPostCombat), eStalkerSoundPostCombat, head_bone_name, xr_new<CStalkerSoundData>(this));
}

void CAI_Stalker::reload(LPCSTR section)
{
#ifdef DEBUG_MEMORY_MANAGER
	u32									start = 0;
	if (g_bMEMO)
		start = Memory.mem_usage();
#endif // DEBUG_MEMORY_MANAGER

	brain().setup(this);

#ifdef DEBUG_MEMORY_MANAGER
	if (g_bMEMO)
		Msg("brain().setup() : %d", Memory.mem_usage() - start);
#endif // DEBUG_MEMORY_MANAGER

	CCustomMonster::reload(section);
	if (!already_dead())
		CStepManager::reload(section);

	//	if (!already_dead())
	CObjectHandler::reload(section);

	if (!already_dead())
		sight().reload(section);

	if (!already_dead())
		movement().reload(section);

	m_disp_walk_stand = pSettings->r_float(section, "disp_walk_stand");
	m_disp_walk_crouch = pSettings->r_float(section, "disp_walk_crouch");
	m_disp_run_stand = pSettings->r_float(section, "disp_run_stand");
	m_disp_run_crouch = pSettings->r_float(section, "disp_run_crouch");
	m_disp_stand_stand = pSettings->r_float(section, "disp_stand_stand");
	m_disp_stand_crouch = pSettings->r_float(section, "disp_stand_crouch");
	m_disp_stand_stand_zoom = pSettings->r_float(section, "disp_stand_stand_zoom");
	m_disp_stand_crouch_zoom = pSettings->r_float(section, "disp_stand_crouch_zoom");

	m_can_select_weapon = true;

	LPCSTR queue_sect = pSettings->r_string(*cNameSect(), "fire_queue_section");
	if (xr_strcmp(queue_sect, "") && pSettings->section_exist(queue_sect))
	{
		m_pstl_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_min_queue_size_far", 1);
		m_pstl_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_max_queue_size_far", 1);
		m_pstl_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_min_queue_interval_far", 1000);
		m_pstl_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_max_queue_interval_far", 1250);

		m_pstl_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_min_queue_size_medium", 2);
		m_pstl_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_max_queue_size_medium", 4);
		m_pstl_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_min_queue_interval_medium", 750);
		m_pstl_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_max_queue_interval_medium", 1000);

		m_pstl_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_min_queue_size_close", 3);
		m_pstl_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_max_queue_size_close", 5);
		m_pstl_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_min_queue_interval_close", 500);
		m_pstl_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "pstl_max_queue_interval_close", 750);


		m_shtg_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_min_queue_size_far", 1);
		m_shtg_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_max_queue_size_far", 1);
		m_shtg_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_min_queue_interval_far", 1250);
		m_shtg_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_max_queue_interval_far", 1500);

		m_shtg_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_min_queue_size_medium", 1);
		m_shtg_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_max_queue_size_medium", 1);
		m_shtg_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_min_queue_interval_medium", 750);
		m_shtg_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_max_queue_interval_medium", 1250);

		m_shtg_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_min_queue_size_close", 1);
		m_shtg_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_max_queue_size_close", 1);
		m_shtg_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_min_queue_interval_close", 500);
		m_shtg_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "shtg_max_queue_interval_close", 1000);


		m_snp_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_min_queue_size_far", 1);
		m_snp_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_max_queue_size_far", 1);
		m_snp_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_min_queue_interval_far", 3000);
		m_snp_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_max_queue_interval_far", 4000);

		m_snp_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_min_queue_size_medium", 1);
		m_snp_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_max_queue_size_medium", 1);
		m_snp_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_min_queue_interval_medium", 3000);
		m_snp_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_max_queue_interval_medium", 4000);

		m_snp_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_min_queue_size_close", 1);
		m_snp_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_max_queue_size_close", 1);
		m_snp_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_min_queue_interval_close", 3000);
		m_snp_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "snp_max_queue_interval_close", 4000);


		m_mchg_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_min_queue_size_far", 1);
		m_mchg_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_max_queue_size_far", 6);
		m_mchg_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_min_queue_interval_far", 500);
		m_mchg_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_max_queue_interval_far", 1000);

		m_mchg_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_min_queue_size_medium", 4);
		m_mchg_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_max_queue_size_medium", 6);
		m_mchg_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_min_queue_interval_medium", 500);
		m_mchg_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_max_queue_interval_medium", 750);

		m_mchg_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_min_queue_size_close", 4);
		m_mchg_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_max_queue_size_close", 10);
		m_mchg_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_min_queue_interval_close", 300);
		m_mchg_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "mchg_max_queue_interval_close", 500);


		m_auto_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_min_queue_size_far", 1);
		m_auto_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_max_queue_size_far", 6);
		m_auto_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_min_queue_interval_far", 500);
		m_auto_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_max_queue_interval_far", 1000);

		m_auto_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_min_queue_size_medium", 4);
		m_auto_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_max_queue_size_medium", 6);
		m_auto_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_min_queue_interval_medium", 500);
		m_auto_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_max_queue_interval_medium", 750);

		m_auto_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_min_queue_size_close", 4);
		m_auto_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_max_queue_size_close", 10);
		m_auto_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_min_queue_interval_close", 300);
		m_auto_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, queue_sect, "auto_max_queue_interval_close", 500);


		//		m_pstl_queue_fire_dist_close		= READ_IF_EXISTS(pSettings,r_float,queue_sect,"pstl_queue_fire_dist_close", 15.0f);
		m_pstl_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, queue_sect, "pstl_queue_fire_dist_med", 15.0f);
		m_pstl_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, queue_sect, "pstl_queue_fire_dist_far", 30.0f);
		//		m_shtg_queue_fire_dist_close		= READ_IF_EXISTS(pSettings,r_float,queue_sect,"shtg_queue_fire_dist_close", 15.0f);
		m_shtg_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, queue_sect, "shtg_queue_fire_dist_med", 15.0f);
		m_shtg_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, queue_sect, "shtg_queue_fire_dist_far", 30.0f);
		//		m_snp_queue_fire_dist_close			= READ_IF_EXISTS(pSettings,r_float,queue_sect,"snp_queue_fire_dist_close", 15.0f);
		m_snp_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, queue_sect, "snp_queue_fire_dist_med", 15.0f);
		m_snp_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, queue_sect, "snp_queue_fire_dist_far", 30.0f);
		//		m_mchg_queue_fire_dist_close			= READ_IF_EXISTS(pSettings,r_float,queue_sect,"mchg_queue_fire_dist_close", 15.0f);
		m_mchg_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, queue_sect, "mchg_queue_fire_dist_med", 15.0f);
		m_mchg_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, queue_sect, "mchg_queue_fire_dist_far", 30.0f);
		//		m_auto_queue_fire_dist_close		= READ_IF_EXISTS(pSettings,r_float,queue_sect,"auto_queue_fire_dist_close", 15.0f);
		m_auto_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, queue_sect, "auto_queue_fire_dist_med", 15.0f);
		m_auto_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, queue_sect, "auto_queue_fire_dist_far", 30.0f);
	}
	else
	{
		m_pstl_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_min_queue_size_far", 1);
		m_pstl_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_max_queue_size_far", 1);
		m_pstl_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_min_queue_interval_far", 1000);
		m_pstl_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_max_queue_interval_far", 1250);

		m_pstl_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_min_queue_size_medium", 2);
		m_pstl_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_max_queue_size_medium", 4);
		m_pstl_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_min_queue_interval_medium", 750);
		m_pstl_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_max_queue_interval_medium", 1000);

		m_pstl_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_min_queue_size_close", 3);
		m_pstl_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_max_queue_size_close", 5);
		m_pstl_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_min_queue_interval_close", 500);
		m_pstl_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "pstl_max_queue_interval_close", 750);


		m_shtg_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_min_queue_size_far", 1);
		m_shtg_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_max_queue_size_far", 1);
		m_shtg_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_min_queue_interval_far", 1250);
		m_shtg_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_max_queue_interval_far", 1500);

		m_shtg_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_min_queue_size_medium", 1);
		m_shtg_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_max_queue_size_medium", 1);
		m_shtg_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_min_queue_interval_medium", 750);
		m_shtg_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_max_queue_interval_medium", 1250);

		m_shtg_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_min_queue_size_close", 1);
		m_shtg_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_max_queue_size_close", 1);
		m_shtg_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_min_queue_interval_close", 500);
		m_shtg_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "shtg_max_queue_interval_close", 1000);


		m_snp_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_min_queue_size_far", 1);
		m_snp_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_max_queue_size_far", 1);
		m_snp_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_min_queue_interval_far", 3000);
		m_snp_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_max_queue_interval_far", 4000);

		m_snp_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_min_queue_size_medium", 1);
		m_snp_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_max_queue_size_medium", 1);
		m_snp_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_min_queue_interval_medium", 3000);
		m_snp_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_max_queue_interval_medium", 4000);

		m_snp_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_min_queue_size_close", 1);
		m_snp_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_max_queue_size_close", 1);
		m_snp_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_min_queue_interval_close", 3000);
		m_snp_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "snp_max_queue_interval_close", 4000);

		m_mchg_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_min_queue_size_far", 1);
		m_mchg_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_max_queue_size_far", 6);
		m_mchg_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_min_queue_interval_far", 500);
		m_mchg_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_max_queue_interval_far", 1000);

		m_mchg_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_min_queue_size_medium", 4);
		m_mchg_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_max_queue_size_medium", 6);
		m_mchg_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_min_queue_interval_medium", 500);
		m_mchg_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_max_queue_interval_medium", 750);

		m_mchg_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_min_queue_size_close", 4);
		m_mchg_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_max_queue_size_close", 10);
		m_mchg_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_min_queue_interval_close", 300);
		m_mchg_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "mchg_max_queue_interval_close", 500);

		m_auto_min_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_min_queue_size_far", 1);
		m_auto_max_queue_size_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_max_queue_size_far", 6);
		m_auto_min_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_min_queue_interval_far", 500);
		m_auto_max_queue_interval_far = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_max_queue_interval_far", 1000);

		m_auto_min_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_min_queue_size_medium", 4);
		m_auto_max_queue_size_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_max_queue_size_medium", 6);
		m_auto_min_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_min_queue_interval_medium", 500);
		m_auto_max_queue_interval_medium = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_max_queue_interval_medium", 750);

		m_auto_min_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_min_queue_size_close", 4);
		m_auto_max_queue_size_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_max_queue_size_close", 10);
		m_auto_min_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_min_queue_interval_close", 300);
		m_auto_max_queue_interval_close = READ_IF_EXISTS(pSettings, r_u32, *cNameSect(), "auto_max_queue_interval_close", 500);

		//		m_pstl_queue_fire_dist_close		= READ_IF_EXISTS(pSettings,r_float,*cNameSect(),"pstl_queue_fire_dist_close", 15.0f);
		m_pstl_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "pstl_queue_fire_dist_med", 15.0f);
		m_pstl_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "pstl_queue_fire_dist_far", 30.0f);
		//		m_shtg_queue_fire_dist_close		= READ_IF_EXISTS(pSettings,r_float,*cNameSect(),"shtg_queue_fire_dist_close", 15.0f);
		m_shtg_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "shtg_queue_fire_dist_med", 15.0f);
		m_shtg_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "shtg_queue_fire_dist_far", 30.0f);
		//		m_snp_queue_fire_dist_close			= READ_IF_EXISTS(pSettings,r_float,*cNameSect(),"snp_queue_fire_dist_close", 15.0f);
		m_snp_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "snp_queue_fire_dist_med", 15.0f);
		m_snp_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "snp_queue_fire_dist_far", 30.0f);
		//		m_mchg_queue_fire_dist_close			= READ_IF_EXISTS(pSettings,r_float,*cNameSect(),"mchg_queue_fire_dist_close", 15.0f);
		m_mchg_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "mchg_queue_fire_dist_med", 15.0f);
		m_mchg_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "mchg_queue_fire_dist_far", 30.0f);
		//		m_auto_queue_fire_dist_close		= READ_IF_EXISTS(pSettings,r_float,**cNameSect(),"auto_queue_fire_dist_close", 15.0f);
		m_auto_queue_fire_dist_med = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "auto_queue_fire_dist_med", 15.0f);
		m_auto_queue_fire_dist_far = READ_IF_EXISTS(pSettings, r_float, *cNameSect(), "auto_queue_fire_dist_far", 30.0f);
	}
	m_power_fx_factor = pSettings->r_float(section, "power_fx_factor");
}

void CAI_Stalker::Die(CObject* who)
{
	if (fights_on()) PROBE_last_stand(*this, "is killed"); // PROBE
//	movement().on_death();

	notify_on_wounded_or_killed(who);

	SelectAnimation(XFORM().k, movement().detail().direction(), movement().speed());

	if (m_death_sound_enabled)
	{
		sound().set_sound_mask((u32)eStalkerSoundMaskDie);
		if (is_special_killer(who))
			sound().play(eStalkerSoundDieInAnomaly);
		else
			sound().play(eStalkerSoundDie);
	}

	m_hammer_is_clutched = m_clutched_hammer_enabled && !CObjectHandler::planner().m_storage.property(ObjectHandlerSpace::eWorldPropertyStrapped) && !::Random.randI(0, 2);

	inherited::Die(who);

	//запретить использование слотов в инвенторе
	inventory().SetSlotsUseful(false);

	if (inventory().GetActiveSlot() == NO_ACTIVE_SLOT)
		return;

	CInventoryItem					*active_item = inventory().ActiveItem();
	if (!active_item)
		return;

	CWeapon							*weapon = smart_cast<CWeapon*>(active_item);
	if (!weapon)
		return;

	{
		TIItemContainer::iterator	I = inventory().m_all.begin();
		TIItemContainer::iterator	E = inventory().m_all.end();
		for (; I != E; ++I) {
			if (std::find(weapon->m_ammoTypes.begin(), weapon->m_ammoTypes.end(), (*I)->object().cNameSect()) == weapon->m_ammoTypes.end())
				continue;

			NET_Packet				packet;
			u_EventGen(packet, GE_DESTROY, (*I)->object().ID());
			u_EventSend(packet);
		}
	}
}

void CAI_Stalker::Load(LPCSTR section)
{
	CCustomMonster::Load(section);
	CObjectHandler::Load(section);
	// the poses are read here and not in the middle of the first fight
	smart_cover::storage::instance();

	sight().Load(section);

	// skeleton physics
	m_pPhysics_support->in_Load(section);

	m_can_select_items = !!pSettings->r_bool(section, "can_select_items");

	m_melee_distance = READ_IF_EXISTS(pSettings, r_float, section, "melee_distance", 1.8f);
	m_melee_pressed_distance = READ_IF_EXISTS(pSettings, r_float, section, "melee_pressed_distance", 1.2f);
	m_melee_interval = READ_IF_EXISTS(pSettings, r_u32, section, "melee_interval", 2000);
	m_melee_hit_power = READ_IF_EXISTS(pSettings, r_float, section, "melee_hit_power", .2f);
	m_melee_shove_impulse = READ_IF_EXISTS(pSettings, r_float, section, "melee_shove_impulse", 250.f);
	m_melee_stun_power = READ_IF_EXISTS(pSettings, r_float, section, "melee_stun_power", .25f);

	m_grenade_min_delay = READ_IF_EXISTS(pSettings, r_float, section, "grenade_min_delay", 200.f);
	m_grenade_max_delay = READ_IF_EXISTS(pSettings, r_float, section, "grenade_max_delay", 700.f);
	m_grenade_alarm_distance = READ_IF_EXISTS(pSettings, r_float, section, "grenade_alarm_distance", 15.f);

	m_stun_kneel_time = READ_IF_EXISTS(pSettings, r_u32, section, "stun_kneel_time", 2000);
	m_stun_armor_factor = READ_IF_EXISTS(pSettings, r_float, section, "stun_armor_factor", .6f);

	load_wound_stages(section);
}

BOOL CAI_Stalker::net_Spawn(CSE_Abstract* DC)
{
#ifdef DEBUG_MEMORY_MANAGER
	u32								start = 0;
	if (g_bMEMO)
		start = Memory.mem_usage();
#endif // DEBUG_MEMORY_MANAGER

	CSE_Abstract					*e = (CSE_Abstract*)(DC);
	CSE_ALifeHumanStalker			*tpHuman = smart_cast<CSE_ALifeHumanStalker*>(e);
	R_ASSERT(tpHuman);


	//static bool first_time			= true;
	//if ( first_time ) {
	//	tpHuman->o_Position.z		-= 3.f;
	//	first_time					= false;
	//}

	m_group_behaviour = !!tpHuman->m_flags.test(CSE_ALifeObject::flGroupBehaviour);

	if (!CObjectHandler::net_Spawn(DC) || !inherited::net_Spawn(DC))
		return						(FALSE);

	set_money(tpHuman->m_dwMoney, false);

#ifdef DEBUG_MEMORY_MANAGER
	u32									_start = 0;
	if (g_bMEMO)
		_start = Memory.mem_usage();
#endif // DEBUG_MEMORY_MANAGER

	animation().reload(/*this*/);

#ifdef DEBUG_MEMORY_MANAGER
	if (g_bMEMO)
		Msg("CStalkerAnimationManager::reload() : %d", Memory.mem_usage() - _start);
#endif // DEBUG_MEMORY_MANAGER

	movement().m_head.current.yaw = movement().m_head.target.yaw = movement().m_body.current.yaw = movement().m_body.target.yaw = angle_normalize_signed(-tpHuman->o_torso.yaw);
	movement().m_body.current.pitch = movement().m_body.target.pitch = 0;

	if (ai().game_graph().valid_vertex_id(tpHuman->m_tGraphID))
		ai_location().game_vertex(tpHuman->m_tGraphID);

	if (ai().game_graph().valid_vertex_id(tpHuman->m_tNextGraphID) && movement().restrictions().accessible(ai().game_graph().vertex(tpHuman->m_tNextGraphID)->level_point()))
		movement().set_game_dest_vertex(tpHuman->m_tNextGraphID);

	R_ASSERT2(
		ai().get_game_graph() &&
		ai().get_level_graph() &&
		ai().get_cross_table() &&
		(ai().level_graph().level_id() != u32(-1)),
		"There is no AI-Map, level graph, cross table, or graph is not compiled into the game graph!"
		);

	setEnabled(TRUE);


	if (!Level().CurrentViewEntity())
		Level().SetEntity(this);

	if (!g_Alive())
		sound().set_sound_mask(u32(eStalkerSoundMaskDie));

	//загрузить иммунитеты из модельки сталкера
	IKinematics* pKinematics = smart_cast<IKinematics*>(Visual()); VERIFY(pKinematics);
	CInifile* ini = pKinematics->LL_UserData();
	if (ini)
	{
		if (ini->section_exist("immunities"))
		{
			LPCSTR imm_sect = ini->r_string("immunities", "immunities_sect");
			conditions().LoadImmunities(imm_sect, pSettings);
		}

		if (ini->line_exist("bone_protection", "bones_protection_sect")){
			m_boneHitProtection = xr_new<SBoneProtections>();
			m_boneHitProtection->reload(ini->r_string("bone_protection", "bones_protection_sect"), pKinematics);
		}
	}

	//вычислить иммунета в зависимости от ранга
	static float novice_rank_immunity = pSettings->r_float("ranks_properties", "immunities_novice_k");
	static float expirienced_rank_immunity = pSettings->r_float("ranks_properties", "immunities_experienced_k");

	static float novice_rank_visibility = pSettings->r_float("ranks_properties", "visibility_novice_k");
	static float expirienced_rank_visibility = pSettings->r_float("ranks_properties", "visibility_experienced_k");

	static float novice_rank_hearing = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "hearing_novice_k", 1.f);
	static float expirienced_rank_hearing = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "hearing_experienced_k", 1.f);

	static float novice_rank_dispersion = pSettings->r_float("ranks_properties", "dispersion_novice_k");
	static float expirienced_rank_dispersion = pSettings->r_float("ranks_properties", "dispersion_experienced_k");

	static float novice_rank_speed = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "speed_novice_k", 1.f);
	static float expirienced_rank_speed = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "speed_experienced_k", 1.f);

	static float novice_rank_delay = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "delay_novice_k", 1.f);
	static float expirienced_rank_delay = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "delay_experienced_k", 1.f);

	static float novice_rank_cover = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "cover_novice_k", 1.f);
	static float expirienced_rank_cover = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "cover_experienced_k", 1.f);

	static float novice_rank_panic = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "panic_novice_k", 0.f);
	static float expirienced_rank_panic = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "panic_experienced_k", 0.f);
	static float novice_rank_fright = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "fright_novice_k", 0.f);
	static float expirienced_rank_fright = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "fright_experienced_k", 0.f);
	static LPCSTR fearless_communities = READ_IF_EXISTS(pSettings, r_string, "ranks_properties", "fearless_communities", "");

	static float novice_rank_recovery = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "recovery_novice_k", 0.f);
	static float expirienced_rank_recovery = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "recovery_experienced_k", 0.f);

	static float novice_rank_last_stand = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "last_stand_novice_k", 0.f);
	static float expirienced_rank_last_stand = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "last_stand_experienced_k", 0.f);

	static float novice_rank_suppression = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "suppression_novice_k", 1.f);
	static float expirienced_rank_suppression = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "suppression_experienced_k", 1.f);

	static float novice_rank_movement = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "movement_novice_k", 1.f);
	static float expirienced_rank_movement = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "movement_experienced_k", 1.f);

	static float novice_rank_clumsiness = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "clumsiness_novice_k", 1.f);
	static float expirienced_rank_clumsiness = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "clumsiness_experienced_k", 1.f);

	static float novice_rank_burst = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "burst_novice_k", 1.f);
	static float expirienced_rank_burst = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "burst_experienced_k", 1.f);

	static float novice_rank_confusion = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "confusion_novice_k", 0.f);
	static float expirienced_rank_confusion = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "confusion_experienced_k", 0.f);

	static float novice_rank_grenade = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "grenade_novice_k", 1.f);
	static float expirienced_rank_grenade = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "grenade_experienced_k", 1.f);

	static float novice_rank_roll = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "roll_novice_k", 0.f);
	static float expirienced_rank_roll = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "roll_experienced_k", 0.f);

	static float novice_rank_healing = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "healing_novice_k", 0.f);
	static float expirienced_rank_healing = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "healing_experienced_k", 0.f);
	static float min_rank_healing = .03f;		// nobody is hopeless

	static float novice_rank_greed = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "greed_novice_k", 0.f);
	static float expirienced_rank_greed = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "greed_experienced_k", 0.f);

	// a master begins at 900, see the rating in game_relations.ltx; the original game took everybody over 100 for the best
	float rank_k = float(Rank()) / 900.f;
	clamp(rank_k, 0.f, 1.f);
	m_fRankImmunity = rank_value(novice_rank_immunity, expirienced_rank_immunity, rank_k);
	// every step of the rank makes it narrower by the same part, a master is several times better than a novice
	float const widest = rank_value(novice_rank_dispersion, expirienced_rank_dispersion, 0.f);
	float const narrowest = rank_value(novice_rank_dispersion, expirienced_rank_dispersion, 1.f);
	m_fRankDisperison = widest * powf(narrowest / widest, rank_k);

	// two men of the same rank are not the same : one is quick and careless, another is slow and careful, and they stay so
	static float rank_spread = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "spread", 0.f);
	CRandom character(s32(u32(ID())*73856093));
	auto personal_k = [&]() { return clampr(rank_k + character.randFs(rank_spread), 0.f, 1.f); };
	auto personal = [&](float novice, float expirienced) { return rank_value(novice, expirienced, personal_k()); };
	m_fRankVisibility = personal(novice_rank_visibility, expirienced_rank_visibility);
	m_fRankHearing = personal(novice_rank_hearing, expirienced_rank_hearing);
	m_fRankSpeed = personal(novice_rank_speed, expirienced_rank_speed);
	m_fRankDelay = personal(novice_rank_delay, expirienced_rank_delay);
	m_fRankCover = _min(personal(novice_rank_cover, expirienced_rank_cover), 1.f);
	m_fRankPanic = personal(novice_rank_panic, expirienced_rank_panic);
	m_fRankSuppression = personal(novice_rank_suppression, expirienced_rank_suppression);
	m_fRankMovement = _max(personal(novice_rank_movement, expirienced_rank_movement), 0.f);
	m_fRankRecovery = _max(personal(novice_rank_recovery, expirienced_rank_recovery), 0.f);
	m_fRankLastStand = personal(novice_rank_last_stand, expirienced_rank_last_stand);
	static float const last_chance = READ_IF_EXISTS(pSettings, r_float, "ranks_properties", "last_chance", 0.f);
	m_last_chance = ::Random.randF() < last_chance;
	m_fRankClumsiness = personal(novice_rank_clumsiness, expirienced_rank_clumsiness);
	m_fRankBurst = personal(novice_rank_burst, expirienced_rank_burst);
	m_fRankConfusion = _max(personal(novice_rank_confusion, expirienced_rank_confusion), 0.f);
	m_fRankGrenade = clampr(personal(novice_rank_grenade, expirienced_rank_grenade), 0.f, 1.f);
	m_fRankRoll = clampr(personal(novice_rank_roll, expirienced_rank_roll), 0.f, 1.f);
	m_fRankHealing = _max(personal(novice_rank_healing, expirienced_rank_healing), min_rank_healing);
	m_fRankFright = _max(personal(novice_rank_fright, expirienced_rank_fright), 0.f);
	m_fRankStrength = rank_strength(iFloor(900.f*personal_k()));

	static LPCSTR const mistakes[] = { "miss", "freeze", "duck", "stray", "return" };	// of EGrenadeMistake
	for (u32 i = 0; i < eGrenadeMistakeNone; ++i) {
		string64 novice, expirienced;
		sprintf_s(novice, "grenade_%s_novice_k", mistakes[i]);
		sprintf_s(expirienced, "grenade_%s_experienced_k", mistakes[i]);
		m_fRankGrenadeMistakes[i] = _max(personal(READ_IF_EXISTS(pSettings, r_float, "ranks_properties", novice, 0.f), READ_IF_EXISTS(pSettings, r_float, "ranks_properties", expirienced, 0.f)), 0.f);
	}

	m_fRankGreed = _max(personal(novice_rank_greed, expirienced_rank_greed), 0.f);

	// the rank does not matter when the profile has a threshold, and the story needs its people where they are
	if (SpecificCharacter().panic_threshold() >= 0.f) {
		m_panic_threshold = SpecificCharacter().panic_threshold();
		m_fRankPanic = 0.f;
	}
	if ((story_id() != INVALID_STORY_ID) || strstr(fearless_communities, *CharacterInfo().Community().id()))
		m_fRankPanic = m_fRankFright = m_fRankGrenadeMistakes[eGrenadeMistakeDuck] = 0.f;
	if (pSettings->section_exist("communities_suppression"))
		m_fRankSuppression *= READ_IF_EXISTS(pSettings, r_float, "communities_suppression", *CharacterInfo().Community().id(), 1.f);
	m_finishing = pSettings->section_exist("communities_finishing") ? READ_IF_EXISTS(pSettings, r_float, "communities_finishing", *CharacterInfo().Community().id(), .5f) : 1.f;
	m_healing_readiness = pSettings->section_exist("communities_healing") ? READ_IF_EXISTS(pSettings, r_float, "communities_healing", *CharacterInfo().Community().id(), 1.f) : 1.f;
	if (pSettings->section_exist("communities_last_stand"))
		m_fRankLastStand *= READ_IF_EXISTS(pSettings, r_float, "communities_last_stand", *CharacterInfo().Community().id(), 1.f);
	if (pSettings->section_exist("communities_greed"))
		m_fRankGreed *= READ_IF_EXISTS(pSettings, r_float, "communities_greed", *CharacterInfo().Community().id(), 1.f);
	if (story_id() != INVALID_STORY_ID)
		m_fRankGreed = 0.f;

	sight().setup(CSightAction(SightManager::eSightTypeCurrentDirection));

#ifdef _DEBUG
	if (ai().get_alife() && !Level().MapManager().HasMapLocation("debug_stalker", ID())) {
		CMapLocation				*map_location =
			Level().MapManager().AddMapLocation(
			"debug_stalker",
			ID()
			);

		map_location->SetHint(cName());
	}
#endif // _DEBUG

#ifdef DEBUG_MEMORY_MANAGER
	if (g_bMEMO) {
		Msg("CAI_Stalker::net_Spawn() : %d", Memory.mem_usage() - start);
	}
#endif // DEBUG_MEMORY_MANAGER

	if (SpecificCharacter().terrain_sect().size())
	{
		movement().locations().Load(*SpecificCharacter().terrain_sect());
	}

	sight().update();
	Exec_Look(.001f);

	m_pPhysics_support->in_NetSpawn(e);

	return							(TRUE);
}

void CAI_Stalker::net_Destroy()
{
	xr_delete(m_dragged_body);
	inherited::net_Destroy();
	CInventoryOwner::net_Destroy();
	m_pPhysics_support->in_NetDestroy();

	Device.remove_from_seq_parallel(
		fastdelegate::FastDelegate0<>(
		this,
		&CAI_Stalker::update_object_handler
		)
		);

#ifdef DEBUG
	fastdelegate::FastDelegate0<>	f = fastdelegate::FastDelegate0<>(this, &CAI_Stalker::update_object_handler);
	xr_vector<fastdelegate::FastDelegate0<> >::const_iterator	I;
	I = std::find(Device.seqParallel.begin(), Device.seqParallel.end(), f);
	VERIFY(I == Device.seqParallel.end());
#endif // DEBUG

	xr_delete(m_ce_close);
	xr_delete(m_ce_far);
	xr_delete(m_ce_best);
	xr_delete(m_ce_angle);
	xr_delete(m_ce_safe);
	xr_delete(m_ce_ambush);
	xr_delete(m_ce_best_by_time);
	xr_delete(m_boneHitProtection);
}

void CAI_Stalker::net_Save(NET_Packet& P)
{
	inherited::net_Save(P);
	m_pPhysics_support->in_NetSave(P);
}

BOOL CAI_Stalker::net_SaveRelevant()
{
	return (inherited::net_SaveRelevant() || BOOL(PPhysicsShell() != NULL));
}

void CAI_Stalker::net_Export(NET_Packet& P)
{
	R_ASSERT(Local());

	// export last known packet
	R_ASSERT(!NET.empty());
	net_update& N = NET.back();
	//	P.w_float						(inventory().TotalWeight());
	//	P.w_u32							(m_dwMoney);

	P.w_float(GetfHealth());

	P.w_u32(N.dwTimeStamp);
	P.w_u8(0);
	// there is no AI map under the one who has climbed on something, after a load he stands on the floor before it
	const CStalkerCombatActionClimb	*climb = smart_cast<const CStalkerCombatActionClimb*>(combat_action(StalkerDecisionSpace::eWorldOperatorClimb));
	P.w_vec3(climb && climb->up() ? m_ledge.m_start : N.p_pos);
	P.w_float /*w_angle8*/(N.o_model);
	P.w_float /*w_angle8*/(N.o_torso.yaw);
	P.w_float /*w_angle8*/(N.o_torso.pitch);
	P.w_float /*w_angle8*/(N.o_torso.roll);
	P.w_u8(u8(g_Team()));
	P.w_u8(u8(m_own_squad == -1 ? g_Squad() : m_own_squad));
	P.w_u8(u8(m_own_group == -1 ? g_Group() : m_own_group));


	float					f1 = 0;
	GameGraph::_GRAPH_ID		l_game_vertex_id = ai_location().game_vertex_id();
	P.w(&l_game_vertex_id, sizeof(l_game_vertex_id));
	P.w(&l_game_vertex_id, sizeof(l_game_vertex_id));
	//	P.w						(&f1,						sizeof(f1));
	//	P.w						(&f1,						sizeof(f1));
	if (ai().game_graph().valid_vertex_id(l_game_vertex_id)) {
		f1 = Position().distance_to(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.w(&f1, sizeof(f1));
		f1 = Position().distance_to(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.w(&f1, sizeof(f1));
	}
	else {
		P.w(&f1, sizeof(f1));
		P.w(&f1, sizeof(f1));
	}

	P.w_stringZ(m_sStartDialog);
}

void CAI_Stalker::net_Import(NET_Packet& P)
{
	R_ASSERT(Remote());
	net_update						N;

	u8 flags;

	P.r_float();
	set_money(P.r_u32(), false);

	float health;
	P.r_float(health);
	SetfHealth(health);
	//	fEntityHealth = health;

	P.r_u32(N.dwTimeStamp);
	P.r_u8(flags);
	P.r_vec3(N.p_pos);
	P.r_float /*r_angle8*/(N.o_model);
	P.r_float /*r_angle8*/(N.o_torso.yaw);
	P.r_float /*r_angle8*/(N.o_torso.pitch);
	P.r_float /*r_angle8*/(N.o_torso.roll);
	id_Team = P.r_u8();
	id_Squad = P.r_u8();
	id_Group = P.r_u8();


	GameGraph::_GRAPH_ID				graph_vertex_id = movement().game_dest_vertex_id();
	P.r(&graph_vertex_id, sizeof(GameGraph::_GRAPH_ID));
	graph_vertex_id = ai_location().game_vertex_id();
	P.r(&graph_vertex_id, sizeof(GameGraph::_GRAPH_ID));

	if (NET.empty() || (NET.back().dwTimeStamp<N.dwTimeStamp))	{
		NET.push_back(N);
		NET_WasInterpolating = TRUE;
	}

	P.r_float();
	P.r_float();

	P.r_stringZ(m_sStartDialog);

	setVisible(TRUE);
	setEnabled(TRUE);
}

void CAI_Stalker::update_object_handler()
{
	if (!g_Alive())
		return;

	try {
		try {
			CObjectHandler::update();
		}
#ifdef DEBUG
		catch (luabind::cast_failed &message) {
			Msg("! Expression \"%s\" from luabind::object to %s", message.what(), message.info()->name());
			throw;
		}
#endif
		catch (std::exception &message) {
			Msg("! Expression \"%s\"", message.what());
			throw;
		}
		catch (...) {
			throw;
		}
	}
	catch (...) {
		CObjectHandler::set_goal(eObjectActionIdle);
		CObjectHandler::update();
	}
}

void CAI_Stalker::create_anim_mov_ctrl(CBlend *b, Fmatrix *start_pose, bool local_animation)
{
	inherited::create_anim_mov_ctrl(b, start_pose, local_animation);
}

void CAI_Stalker::destroy_anim_mov_ctrl()
{
	inherited::destroy_anim_mov_ctrl();

	if (!g_Alive())
		return;

	if (getDestroy())
		return;

	movement().m_head.current.yaw = movement().m_body.current.yaw;
	movement().m_head.current.pitch = movement().m_body.current.pitch;
	movement().m_head.target.yaw = movement().m_body.current.yaw;
	movement().m_head.target.pitch = movement().m_body.current.pitch;

//	movement().cleanup_after_animation_selector();
	movement().update(0);
}

void CAI_Stalker::UpdateCL()
{
	PROBE_cost::tell(); PROBE_COST("frame"); // PROBE
	START_PROFILE("stalker")
		START_PROFILE("stalker/client_update")
		VERIFY2(PPhysicsShell() || getEnabled(), *cName());

	if (g_Alive()) {
		if (g_mt_config.test(mtObjectHandler) && CObjectHandler::planner().initialized()) {
			fastdelegate::FastDelegate0<>								f = fastdelegate::FastDelegate0<>(this, &CAI_Stalker::update_object_handler);
#ifdef DEBUG
			xr_vector<fastdelegate::FastDelegate0<> >::const_iterator	I;
			I = std::find(Device.seqParallel.begin(), Device.seqParallel.end(), f);
			VERIFY(I == Device.seqParallel.end());
#endif
			Device.seqParallel.push_back(fastdelegate::FastDelegate0<>(this, &CAI_Stalker::update_object_handler));
		}
		else {
			START_PROFILE("stalker/client_update/object_handler")
				update_object_handler();
			STOP_PROFILE
		}

		if (
			(movement().speed(character_physics_support()->movement()) > EPS_L)
			&&
			(eMovementTypeStand != movement().movement_type())
			&&
			(eMentalStateDanger == movement().mental_state())
			) {
			if (
				(eBodyStateStand == movement().body_state())
				&&
				(eMovementTypeRun == movement().movement_type())
				) {
				sound().play(eStalkerSoundRunningInDanger);
			}
			else {
				//				sound().play	(eStalkerSoundWalkingInDanger);
			}
		}
	}

	START_PROFILE("stalker/client_update/inherited")
		inherited::UpdateCL();
	STOP_PROFILE

	if (g_Alive()) {
		lie_along_ground();
		update_hip_fire_mode();
	}

	// he has just landed and goes on at once, not when his turn to think comes
	if (g_Alive() && !GetScriptControl() && (m_last_jump_time == Device.dwTimeGlobal) && animation().global_selector()) {
		validate_ai_locations();
		movement().set_build_path_at_once();
		Think();
	}

		START_PROFILE("stalker/client_update/physics")
		m_pPhysics_support->in_UpdateCL();
	STOP_PROFILE

		if (g_Alive()) {
			START_PROFILE("stalker/client_update/sight_manager")
				VERIFY(!m_pPhysicsShell);
			try {
				sight().update();
			}
			catch (...) {
				sight().setup(CSightAction(SightManager::eSightTypeCurrentDirection));
				sight().update();
			}

			// after the sight and before the body turns to where he looks : the one who lies does not turn after his eyes, he would be turned a little and back in every frame
			update_crawl();
			Exec_Look(client_update_fdelta());
			STOP_PROFILE

				START_PROFILE("stalker/client_update/step_manager")
				CStepManager::update();
			STOP_PROFILE 

				START_PROFILE("stalker/client_update/weapon_shot_effector")
				if (weapon_shot_effector().IsActive())
					weapon_shot_effector().Update();
			STOP_PROFILE

			if (const CStalkerCombatActionSmartCover *action = smart_cover_action())
				action->settle();
			update_seize();
			push_things();
			CTimer PROBE_timer; PROBE_timer.Start(); // PROBE
			animation().update_weapon_shift();
			{ static float PROBE_sum = 0.f, PROBE_max = 0.f; static u32 PROBE_count = 0, PROBE_time = Device.dwTimeGlobal; float const PROBE_one = 1000000.f*PROBE_timer.GetElapsed_sec(); PROBE_sum += PROBE_one; PROBE_max = _max(PROBE_max, PROBE_one); ++PROBE_count; if (Device.dwTimeGlobal > PROBE_time + 10000) { Msg("PROBE_HOLD the weapon and the clothes : %.1f us for a man, the longest %.0f us, %d times in 10 s", PROBE_sum/float(PROBE_count), PROBE_max, PROBE_count); PROBE_sum = PROBE_max = 0.f; PROBE_count = 0; PROBE_time = Device.dwTimeGlobal; } } // PROBE
		}
#ifdef DEBUG
	debug_text();
#endif
	STOP_PROFILE
		STOP_PROFILE
}

void CAI_Stalker::PHHit(SHit &H)
{
	if (m_bIsGhost) return;
	m_pPhysics_support->in_Hit(H, false);
}

CPHDestroyable*		CAI_Stalker::ph_destroyable()
{
	return smart_cast<CPHDestroyable*>(character_physics_support());
}

#include "../../enemy_manager.h"
#include "../../ai_object_location_impl.h"

// who goes with his back to an enemy within 50 metres that sees him, every time that is longer than half a second, and once a minute the sum // PROBE
static void PROBE_back(CAI_Stalker &man, float dt) { // PROBE
	struct record { u32 start; string512 text; }; static xr_map<u16,record> records; static float open_time = 0.f, fight_time = 0.f; static u32 sum_time = Device.dwTimeGlobal; // PROBE
	record &r = records[man.ID()]; const CEntityAlive *enemy = 0; bool const alive = !!man.g_Alive(); // PROBE
	for (u32 i = 0, n = Level().Objects.o_count(); (i < n) && !enemy && alive && (man.movement().speed() > .3f); ++i) { // PROBE
		CObject *object = Level().Objects.o_get_by_iterator(i); if (object->Position().distance_to_sqr(man.Position()) > _sqr(50.f)) continue; const CEntityAlive *other = smart_cast<const CEntityAlive*>(object); // PROBE
		if (!other || (other == &man) || !other->g_Alive() || !man.is_relation_enemy(other) || !other->visual_memory() || !other->visual_memory()->visible_now(&man)) continue; // PROBE
		float yaw, pitch; Fvector().sub(other->Position(),man.Position()).getHP(yaw,pitch); if (angle_difference(-yaw,man.movement().m_body.current.yaw) > 2.f*PI/3.f) enemy = other; } // PROBE
	if (alive && man.memory().enemy().selected()) fight_time += dt; if (enemy) open_time += dt; // PROBE
	if (Device.dwTimeGlobal > sum_time + 60000) { if (fight_time > 0.f) Msg("PROBE_BACK sum : %.1f s with an open back in %.0f s of all men in a fight, %.2f s a minute for a man",open_time,fight_time,60.f*open_time/fight_time); open_time = fight_time = 0.f; sum_time = Device.dwTimeGlobal; } // PROBE
	if (!enemy) { if (r.text[0]) Msg("%s for %.1f s alive %d",r.text,float(Device.dwTimeGlobal - r.start)/1000.f,alive); r.start = 0; r.text[0] = 0; return; } // PROBE
	if (!r.start) r.start = Device.dwTimeGlobal; if (r.text[0] || (Device.dwTimeGlobal < r.start + 500)) return; // PROBE
	LPCSTR action = "-"; if (man.brain().initialized()) { CScriptActionBase *current = &man.brain().current_action(); while (CScriptActionPlannerAction *planner = smart_cast<CScriptActionPlannerAction*>(current)) { if (!planner->initialized()) break; current = &planner->current_action(); } action = typeid(*current).name(); } // PROBE
	const CWeapon *weapon = smart_cast<const CWeapon*>(man.best_weapon()); const xr_vector<const CEntityAlive*> &known = man.memory().enemy().objects(); // PROBE
	sprintf_s(r.text,"PROBE_BACK %d rank %d %s enemy %d at %.1f m selected %d known %d seen %d ammo %d state %d mental %d run %d speed %.1f plan %d turn %d",man.ID(),man.Rank(),action,enemy->ID(),enemy->Position().distance_to(man.Position()),man.memory().enemy().selected() == enemy,std::find(known.begin(),known.end(),enemy) != known.end(),man.memory().visual().visible_now(enemy),weapon ? weapon->GetAmmoElapsed() : -1,weapon ? int(weapon->GetState()) : -1,int(man.movement().mental_state()),man.movement().movement_type() == eMovementTypeRun,man.movement().speed(),int(man.agent_manager().plan().current_plan()),man.agent_manager().plan().can_run(&man)); // PROBE
} // PROBE

void CAI_Stalker::shedule_Update(u32 DT)
{
	PROBE_COST("update"); // PROBE
	START_PROFILE("stalker")
		START_PROFILE("stalker/schedule_update")
		VERIFY2(getEnabled() || PPhysicsShell(), *cName());

	if (!CObjectHandler::planner().initialized()) {
		START_PROFILE("stalker/client_update/object_handler")
			update_object_handler();
		STOP_PROFILE
	}
	//	if (Position().distance_to(Level().CurrentEntity()->Position()) <= 50.f)
	//		Msg				("[%6d][SH][%s]",Device.dwTimeGlobal,*cName());
	// Queue shrink
	VERIFY(_valid(Position()));
	u32	dwTimeCL = Level().timeServer() - NET_Latency;
	VERIFY(!NET.empty());
	while ((NET.size()>2) && (NET[1].dwTimeStamp<dwTimeCL)) NET.pop_front();

	Fvector				vNewPosition = Position();
	VERIFY(_valid(Position()));
	// *** general stuff
	float dt = float(DT) / 1000.f;

	if (g_Alive()) {
		animation().play_delayed_callbacks();

#ifndef USE_SCHEDULER_IN_AGENT_MANAGER
		agent_manager().update();
#endif // USE_SCHEDULER_IN_AGENT_MANAGER

		//		bool			check = !!memory().enemy().selected();
		if (false && g_mt_config.test(mtAiVision))
			Device.seqParallel.push_back(fastdelegate::FastDelegate0<>(this, &CCustomMonster::Exec_Visibility));
		else {
			START_PROFILE("stalker/schedule_update/vision")
				Exec_Visibility();
			STOP_PROFILE
		} 

		START_PROFILE("stalker/schedule_update/memory")

			START_PROFILE("stalker/schedule_update/memory/process")
			process_enemies();
		STOP_PROFILE

			START_PROFILE("stalker/schedule_update/memory/update")
			memory().update(dt);
		STOP_PROFILE

		join_comrades();
		notice_torch();
		tell_comrades();
		update_wound_stage();
		update_healing();
		update_wound_recovery(dt);

			STOP_PROFILE
	}

	START_PROFILE("stalker/schedule_update/inherited")
		inherited::inherited::shedule_Update(DT);
	STOP_PROFILE

		if (Remote())		{
		}
		else {
			// here is monster AI call
			VERIFY(_valid(Position()));
			m_fTimeUpdateDelta = dt;
			Device.Statistic->AI_Think.Begin();
			if (GetScriptControl())
				ProcessScripts();
			else
#ifdef DEBUG
				if (Device.dwFrame > (spawn_time() + g_AI_inactive_time))
#endif
					Think();
			PROBE_back(*this,dt); // PROBE
			m_dwLastUpdateTime = Device.dwTimeGlobal;
			Device.Statistic->AI_Think.End();
			VERIFY(_valid(Position()));

			// Look and action streams
			float							temp = conditions().health();
			if (temp > 0) {
				START_PROFILE("stalker/schedule_update/feel_touch")
					Fvector C; float R;
				Center(C);
				R = Radius();
				feel_touch_update(C, R);
				STOP_PROFILE

					START_PROFILE("stalker/schedule_update/net_update")
					net_update				uNext;
				uNext.dwTimeStamp = Level().timeServer();
				uNext.o_model = movement().m_body.current.yaw;
				uNext.o_torso = movement().m_head.current;
				uNext.p_pos = vNewPosition;
				uNext.fHealth = GetfHealth();
				NET.push_back(uNext);
				STOP_PROFILE
			}
			else
			{
				START_PROFILE("stalker/schedule_update/net_update")
					net_update			uNext;
				uNext.dwTimeStamp = Level().timeServer();
				uNext.o_model = movement().m_body.current.yaw;
				uNext.o_torso = movement().m_head.current;
				uNext.p_pos = vNewPosition;
				uNext.fHealth = GetfHealth();
				NET.push_back(uNext);
				STOP_PROFILE
			}
		}
		VERIFY(_valid(Position()));

		START_PROFILE("stalker/schedule_update/inventory_owner")
			UpdateInventoryOwner(DT);
		STOP_PROFILE

			//#ifdef DEBUG
			//	if (psAI_Flags.test(aiALife)) {
			//		smart_cast<CSE_ALifeHumanStalker*>(ai().alife().objects().object(ID()))->check_inventory_consistency();
			//	}
			//#endif

			START_PROFILE("stalker/schedule_update/physics")
			VERIFY(_valid(Position()));
		m_pPhysics_support->in_shedule_Update(DT);
		VERIFY(_valid(Position()));
		STOP_PROFILE
			STOP_PROFILE
			STOP_PROFILE
}

float CAI_Stalker::Radius() const
{
	float R = inherited::Radius();
	CWeapon* W = smart_cast<CWeapon*>(inventory().ActiveItem());
	if (W) R += W->Radius();
	return R;
}

void CAI_Stalker::spawn_supplies()
{
	inherited::spawn_supplies();
	CObjectHandler::spawn_supplies();
}

void CAI_Stalker::Think()
{
	PROBE_COST("think"); // PROBE
	START_PROFILE("stalker/schedule_update/think")
		u32							update_delta = Device.dwTimeGlobal - m_dwLastUpdateTime;

	START_PROFILE("stalker/schedule_update/think/brain")
		//	try {
		//		try {
		brain().update(update_delta);
	//		}
#ifdef DEBUG
	//		catch (luabind::cast_failed &message) {
	//			Msg						("! Expression \"%s\" from luabind::object to %s",message.what(),message.info()->name());
	//throw;
	//		}
#endif
	//		catch (std::exception &message) {
	//			Msg						("! Expression \"%s\"",message.what());
	//			throw;
	//		}
	//		catch (...) {
	//			Msg						("! unknown exception occured");
	//			throw;
	//		}
	//	}
	//	catch(...) {
#ifdef DEBUG
	//		Msg						("! Last action being executed : %s",brain().current_action().m_action_name);
#endif
	//		brain().setup			(this);
	//		brain().update			(update_delta);
	//	}
	STOP_PROFILE

		START_PROFILE("stalker/schedule_update/think/movement")
		if (!g_Alive())
			return;

	//	try {
	movement().update(update_delta);
	//	}

	STOP_PROFILE
		STOP_PROFILE
}

void CAI_Stalker::SelectAnimation(const Fvector &view, const Fvector &move, float speed)
{
	if (Device.Paused())
		return;

	animation().update();
	if (g_Alive())
		animation().update_barrel_lift();
}

const SRotation CAI_Stalker::Orientation() const
{
	return		(movement().m_head.current);
}

const MonsterSpace::SBoneRotation &CAI_Stalker::head_orientation() const
{
	return		(movement().head_orientation());
}

void CAI_Stalker::net_Relcase(CObject*	 O)
{
	inherited::net_Relcase(O);

	sight().remove_links(O);
	movement().remove_links(O);
	m_pPhysics_support->in_NetRelcase(O);

	if (!g_Alive())
		return;

	agent_manager().remove_links(O);
}

CMovementManager *CAI_Stalker::create_movement_manager()
{
	return	(m_movement_manager = xr_new<stalker_movement_manager_obstacles>(this));
}

CSound_UserDataVisitor *CAI_Stalker::create_sound_visitor()
{
	return	(m_sound_user_data_visitor = xr_new<CStalkerSoundDataVisitor>(this));
}

CMemoryManager *CAI_Stalker::create_memory_manager()
{
	return	(xr_new<CMemoryManager>(this, create_sound_visitor()));
}

DLL_Pure *CAI_Stalker::_construct()
{
#ifdef DEBUG_MEMORY_MANAGER
	u32									start = 0;
	if (g_bMEMO)
		start = Memory.mem_usage();
#endif // DEBUG_MEMORY_MANAGER

	m_pPhysics_support = xr_new<CCharacterPhysicsSupport>(CCharacterPhysicsSupport::etStalker, this);
	CCustomMonster::_construct();
	CObjectHandler::_construct();
	CStepManager::_construct();


	m_actor_relation_flags.zero();
	m_animation_manager = xr_new<CStalkerAnimationManager>(this);
	m_brain = xr_new<CStalkerPlanner>();
	m_sight_manager = xr_new<CSightManager>(this);
	m_weapon_shot_effector = xr_new<CWeaponShotEffector>();

#ifdef DEBUG_MEMORY_MANAGER
	if (g_bMEMO)
		Msg("CAI_Stalker::_construct() : %d", Memory.mem_usage() - start);
#endif // DEBUG_MEMORY_MANAGER

	return								(this);
}

bool CAI_Stalker::use_center_to_aim() const
{
	return								(!wounded() && (movement().body_state() != eBodyStateCrouch));
}

void CAI_Stalker::UpdateCamera()
{
	float								new_range = eye_range, new_fov = eye_fov;
	Fvector								temp = eye_matrix.k;
	if (g_Alive()) {
		update_range_fov(new_range, new_fov, memory().visual().current_state().m_max_view_distance*eye_range, eye_fov);
		if (weapon_shot_effector().IsActive())
			temp = weapon_shot_effector_direction(temp);
	}

	g_pGameLevel->Cameras().Update(eye_matrix.c, temp, eye_matrix.j, new_fov, .75f, new_range, 0);
}

bool CAI_Stalker::can_attach(const CInventoryItem *inventory_item) const
{
	if (already_dead())
		return							(false);

	return								(CObjectHandler::can_attach(inventory_item));
}

void CAI_Stalker::save(NET_Packet &packet)
{
	inherited::save(packet);
	CInventoryOwner::save(packet);
	brain().save(packet);
}

void CAI_Stalker::load(IReader &packet)
{
	inherited::load(packet);
	CInventoryOwner::load(packet);
	brain().load(packet);
}

void CAI_Stalker::load_critical_wound_bones()
{
	fill_bones_body_parts("head", critical_wound_type_head);
	fill_bones_body_parts("torso", critical_wound_type_torso);
	fill_bones_body_parts("hand_left", critical_wound_type_hand_left);
	fill_bones_body_parts("hand_right", critical_wound_type_hand_right);
	fill_bones_body_parts("leg_left", critical_wound_type_leg_left);
	fill_bones_body_parts("leg_right", critical_wound_type_leg_right);
}

void CAI_Stalker::fill_bones_body_parts(LPCSTR bone_id, const ECriticalWoundType &wound_type)
{
	LPCSTR					body_parts_section_id = pSettings->r_string(cNameSect(), "body_parts_section_id");
	VERIFY(body_parts_section_id);

	LPCSTR					body_part_section_id = pSettings->r_string(body_parts_section_id, bone_id);
	VERIFY(body_part_section_id);

	IKinematics				*kinematics = smart_cast<IKinematics*>(Visual());
	VERIFY(kinematics);

	CInifile::Sect			&body_part_section = pSettings->r_section(body_part_section_id);
	CInifile::SectCIt		I = body_part_section.Data.begin();
	CInifile::SectCIt		E = body_part_section.Data.end();
	for (; I != E; ++I)
		m_bones_body_parts.insert(
		std::make_pair(
		kinematics->LL_BoneID((*I).first),
		u32(wound_type)
		)
		);
}

void CAI_Stalker::on_before_change_team()
{
	m_registered_in_combat_on_migration = agent_manager().member().registered_in_combat(this);
}

void CAI_Stalker::on_after_change_team()
{
	if (!m_registered_in_combat_on_migration)
		return;

	agent_manager().member().register_in_combat(this);
}

// only a squad has a plan : men of one faction who fight side by side in twos and threes become one squad, after the fight everybody goes back to his own
void CAI_Stalker::join_comrades()
{
	PROBE_COST("join"); // PROBE
	static const float		max_distance = 40.f;
	static const u32		max_count = 7;

	CAgentMemberManager		&member = agent_manager().member();
	if (!member.registered_in_combat(this)) {
		if (m_own_group != -1) {
			ChangeTeam		(g_Team(), m_own_squad, m_own_group);
			m_own_squad = -1;
			m_own_group = -1;
		}
		return;
	}

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being() || wounded())
		return;

	// the lesser goes to the greater, so all of them come to the same one
	int						squad = g_Squad(), group = g_Group();
	u32 const				own_count = member.combat_members().size();
	u32						count = own_count;
	for (const CSquadHierarchyHolder *squad_holder : Level().seniority_holder().team(g_Team()).squads()) {
		if (!squad_holder)
			continue;

		for (const CGroupHierarchyHolder *group_holder : squad_holder->groups()) {
			if (!group_holder || group_holder->members().empty())
				continue;

			u32				fighter_count = 0;
			const CAI_Stalker	*comrade = 0;
			for (const CEntity *entity : group_holder->members()) {
				const CAI_Stalker	*stalker = smart_cast<const CAI_Stalker*>(entity);
				if (!stalker || !stalker->g_Alive() || !group_holder->agent_manager().member().registered_in_combat(stalker))
					continue;

				++fighter_count;
				const CEntityAlive	*comrade_enemy = stalker->memory().enemy().selected();
				if (comrade_enemy && is_relation_enemy(comrade_enemy) && (stalker->Position().distance_to_sqr(Position()) < _sqr(max_distance)))
					comrade = stalker;
			}
			if (!comrade || (comrade->CharacterInfo().Community().index() != CharacterInfo().Community().index()) || (own_count + fighter_count > max_count))
				continue;

			bool const		lesser_number = (comrade->g_Squad() < squad) || ((comrade->g_Squad() == squad) && (comrade->g_Group() < group));
			if ((fighter_count > count) || ((fighter_count == count) && lesser_number)) {
				squad = comrade->g_Squad();
				group = comrade->g_Group();
				count = fighter_count;
			}
		}
	}
	if ((squad == g_Squad()) && (group == g_Group()))
		return;

	if (m_own_group == -1) {
		m_own_squad = g_Squad();
		m_own_group = g_Group();
	}
	Msg("PROBE_JOIN %d (%s) rank %d leaves %d.%d with %d men for %d.%d with %d", ID(), *CharacterInfo().Community().id(), Rank(), g_Squad(), g_Group(), own_count, squad, group, count); // PROBE
	ChangeTeam				(g_Team(), squad, group);
}

// a squad shares an enemy only among those of its men who fight already, and another squad beside it learns nothing : the one who sees him
// raises the alarm. Not at once, he has to begin to fight himself, whoever kills him before that is not betrayed
bool CAI_Stalker::has_radio() const
{
	static LPCSTR const		communities = READ_IF_EXISTS(pSettings, r_string, "ranks_properties", "radio_communities", "");
	return					(!!strstr(communities, *CharacterInfo().Community().id()));
}

bool CAI_Stalker::hears(const CAI_Stalker &comrade) const
{
	static const float		voice_distance = 30.f, radio_distance = 60.f;

	return					(Position().distance_to_sqr(comrade.Position()) < _sqr(has_radio() && comrade.has_radio() ? radio_distance : voice_distance));
}

// Those who hear him know where the enemy is, about : CMemoryManager::update_known_places. Farther off there is only noise and alarm, they get ready and look
// round and have to find him themselves
void CAI_Stalker::tell_comrades()
{
	PROBE_COST("tell"); // PROBE
	static const float		alarm_distance = 80.f;
	static const u32		tell_time = 1000;

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy || lies_in_wait() || !memory().visual().visible_now(enemy) || !agent_manager().member().registered_in_combat(this))
		return;

	const MemorySpace::CVisibleObject	*seen = memory().visual().visible_object(enemy);
	if (!seen)
		return;

	CAgentMemberManager::for_each_team_member(g_Team(), [&](const CMemberOrder &order) {
		CAI_Stalker			&comrade = order.object();
		if ((&comrade == this) || !comrade.g_Alive() || (comrade.CharacterInfo().Community().index() != CharacterInfo().Community().index()))
			return;

		if ((comrade.Position().distance_to_sqr(Position()) > _sqr(alarm_distance)) || !comrade.is_relation_enemy(enemy))
			return;

		if (!comrade.hears(*this)) {
			if (!comrade.memory().enemy().selected())
				comrade.memory().danger().add(CDangerObject(enemy, Position(), Device.dwTimeGlobal, CDangerObject::eDangerTypeAttackSound, CDangerObject::eDangerPerceiveTypeSound));
			return;
		}

		CVisualMemoryManager	&visual = comrade.memory().visual();
		MemorySpace::squad_mask_type const	mask = comrade.agent_manager().member().mask(&comrade);
		const MemorySpace::CVisibleObject	*known = visual.visible_object(enemy);
		bool const			knows = known && known->m_squad_mask.test(mask);
		if (knows && (known->m_level_time + tell_time > seen->m_level_time))
			return;

		// the squad has one memory for all
		if (known == seen) {
			comrade.memory().make_object_visible_somewhen(enemy);
			return;
		}

		if (!knows) Msg("PROBE_TELL %d (%s) tells %d of %d, %.1f m between them, had an enemy %d", ID(), *CharacterInfo().Community().id(), comrade.ID(), enemy->ID(), comrade.Position().distance_to(Position()), comrade.memory().enemy().selected() ? comrade.memory().enemy().selected()->ID() : -1); // PROBE
		MemorySpace::CVisibleObject	told = *seen;
		told.m_self_params.fill(&comrade);
		told.m_squad_mask.assign(mask | (known ? known->m_squad_mask.get() : 0));
		told.m_visible.assign(known ? known->m_visible.get() : 0);
		visual.add_visible_object(told);
	});
}

float CAI_Stalker::shedule_Scale()
{
	if (!sniper_update_rate())
		return				(inherited::shedule_Scale());

	return					(0.f);
}

void CAI_Stalker::aim_bone_id(shared_str const &bone_id)
{
	//	IKinematics				*kinematics = smart_cast<IKinematics*>(Visual());
	//	VERIFY2					(kinematics->LL_BoneID(bone_id) != BI_NONE, make_string("Cannot find bone %s",bone_id));
	m_aim_bone_id = bone_id;
}

shared_str const &CAI_Stalker::aim_bone_id() const
{
	return					(m_aim_bone_id);
}

void aim_target(shared_str const& aim_bone_id, Fvector &result, const CGameObject *object)
{
	IKinematics				*kinematics = smart_cast<IKinematics*>(object->Visual());
	VERIFY(kinematics);

	u16						bone_id = kinematics->LL_BoneID(aim_bone_id);
	VERIFY2(bone_id != BI_NONE, make_string("Cannot find bone %s", bone_id));

	Fmatrix const			&bone_matrix = kinematics->LL_GetTransform(bone_id);
	Fmatrix					final;
	final.mul_43(object->XFORM(), bone_matrix);
	result = final.c;
}

void CAI_Stalker::aim_target(Fvector &result, const CGameObject *object)
{
	VERIFY(m_aim_bone_id.size());

	::aim_target(m_aim_bone_id, result, object);
}

BOOL CAI_Stalker::AlwaysTheCrow()
{
	VERIFY(character_physics_support());
	return					(character_physics_support()->interactive_motion());
}

/*smart_cover::cover const* CAI_Stalker::get_current_smart_cover()
{
	if (movement().current_params().cover_id() != movement().target_params().cover_id())
		return				0;

	return					movement().current_params().cover();
}

smart_cover::loophole const* CAI_Stalker::get_current_loophole()
{
	if (movement().current_params().cover_id() != movement().target_params().cover_id())
		return				0;

	if (movement().current_params().cover_loophole_id() != movement().target_params().cover_loophole_id())
		return				0;

	return					movement().current_params().cover_loophole();
}*/

bool CAI_Stalker::can_fire_right_now()
{
	if (!ready_to_kill())
		return				(false);

	VERIFY(best_weapon());
	CWeapon&				best_weapon = smart_cast<CWeapon&>(*this->best_weapon());
	return					best_weapon.GetAmmoElapsed() > 0;
}

bool CAI_Stalker::unlimited_ammo()
{
	return infinite_ammo() && CObjectHandler::planner().object().g_Alive();
}
