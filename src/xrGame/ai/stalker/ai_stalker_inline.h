////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_inline.h
//	Created 	: 25.02.2003
//  Modified 	: 25.02.2003
//	Author		: Dmitriy Iassenev
//	Description : AI Behaviour for monster "Stalker" (inline functions)
////////////////////////////////////////////////////////////////////////////
 
#pragma once

IC	BOOL CAI_Stalker::UsedAI_Locations							()
{
	return					(TRUE);
} 

IC	CStalkerAnimationManager &CAI_Stalker::animation			() const
{
	VERIFY					(m_animation_manager);
	return					(*m_animation_manager); 
}

IC	CStalkerPlanner &CAI_Stalker::brain			() const
{
	VERIFY					(m_brain);
	return					(*m_brain);
} 

IC	CSightManager &CAI_Stalker::sight							() const
{
	VERIFY					(m_sight_manager);
	return					(*m_sight_manager);
}

IC	LPCSTR CAI_Stalker::Name									() const
{
	return					(CInventoryOwner::Name());
}

IC	CStalkerMovementManager	&CAI_Stalker::movement() const
{
	VERIFY					(m_movement_manager);
	return					(*m_movement_manager);
}

IC	bool CAI_Stalker::frame_check								(u32 &frame)
{
	if (Device.dwFrame == frame)
		return				(false);

	frame					= Device.dwFrame;
	return					(true);
}

IC	bool CAI_Stalker::group_behaviour							() const
{
	return					(m_group_behaviour);
}

IC	CWeaponShotEffector &CAI_Stalker::weapon_shot_effector		() const
{
	VERIFY					(m_weapon_shot_effector);
	return					(*m_weapon_shot_effector);
}

IC	bool CAI_Stalker::wounded									() const
{
	return					(m_wounded);
}

IC	bool CAI_Stalker::fights_on									() const
{
	return					(m_fights_on);
}

IC	bool CAI_Stalker::helpless									() const
{
	return					(m_wounded && (!m_fights_on || m_feigns));
}

IC	StalkerSpace::EWoundStage CAI_Stalker::wound_stage			() const
{
	return					(m_wound_stage);
}

IC	u32 CAI_Stalker::wound_stage_time							() const
{
	return					(m_wound_stage_time);
}

IC	void CAI_Stalker::wound_recovery_enabled					(bool value)
{
	m_wound_recovery_enabled	= value;
}

IC	bool CAI_Stalker::wound_recovery_enabled					() const
{
	return					(m_wound_recovery_enabled);
}

IC	bool CAI_Stalker::crawls									() const
{
	return					(m_crawl_motion != eCrawlMotionNone);
}

IC	const CAI_Stalker::CRITICAL_WOUND_WEIGHTS &CAI_Stalker::critical_wound_weights	() const
{
	VERIFY					(!m_critical_wound_weights.empty());
	return					(m_critical_wound_weights);
}

IC	const bool &CAI_Stalker::throw_enabled						()
{
	if (!m_throw_actual)
		update_throw_params	();

	return					(m_throw_enabled);
}

IC	const u32 &CAI_Stalker::last_throw_time						() const
{
	return					(m_last_throw_time);
}

IC	const bool &CAI_Stalker::can_throw_grenades					() const
{
	return					(m_can_throw_grenades);
}

IC	void CAI_Stalker::can_throw_grenades						(const bool &value)
{
	m_can_throw_grenades	= value;
}

IC	u32 CAI_Stalker::shot_count									() const
{
	return					(m_shot_count);
}

IC	float CAI_Stalker::rank_visibility							() const
{
	return					(m_fRankVisibility);
}

IC	float CAI_Stalker::rank_hearing								() const
{
	return					(m_fRankHearing);
}

IC	float CAI_Stalker::grenade_alarm_distance					() const
{
	return					(m_grenade_alarm_distance*m_fRankHearing);
}

IC	float CAI_Stalker::rank_speed								() const
{
	return					(m_fRankSpeed);
}

IC	float CAI_Stalker::rank_delay								() const
{
	return					(m_fRankDelay);
}

IC	float CAI_Stalker::rank_cover								() const
{
	return					(m_fRankCover);
}

IC	float CAI_Stalker::rank_panic								() const
{
	return					(m_fRankPanic);
}

IC	float CAI_Stalker::rank_fright								() const
{
	return					(m_fRankFright);
}

IC	float CAI_Stalker::rank_strength								() const
{
	return					(m_fRankStrength);
}

IC	StalkerSpace::EFright CAI_Stalker::fright					() const
{
	return					(m_fright);
}

IC	float CAI_Stalker::enemy_danger								() const
{
	return					(m_enemy_danger);
}

IC	StalkerSpace::EStance CAI_Stalker::stance					() const
{
	return					(m_stance);
}

IC	float CAI_Stalker::rank_suppression							() const
{
	return					(m_fRankSuppression);
}

IC	float CAI_Stalker::rank_recovery							() const
{
	return					(m_fRankRecovery);
}

IC	float CAI_Stalker::rank_last_stand							() const
{
	return					(m_fRankLastStand);
}

IC	float CAI_Stalker::rank_confusion							() const
{
	return					(m_fRankConfusion);
}

IC	float CAI_Stalker::rank_grenade								() const
{
	return					(m_fRankGrenade);
}

IC	float CAI_Stalker::rank_roll								() const
{
	return					(m_fRankRoll);
}

IC	float CAI_Stalker::rank_healing								() const
{
	return					(m_fRankHealing);
}

IC	float CAI_Stalker::rank_burst								() const
{
	return					(m_fRankBurst);
}

IC	float CAI_Stalker::melee_hit_power							() const
{
	return					(m_melee_hit_power);
}

IC	float CAI_Stalker::melee_shove_impulse						() const
{
	return					(m_melee_shove_impulse);
}

IC	float CAI_Stalker::melee_stun_power							() const
{
	return					(m_melee_stun_power);
}

IC	bool CAI_Stalker::seized									() const
{
	return					(Device.dwTimeGlobal < m_seize_end_time);
}

IC	const MotionID &CAI_Stalker::seize_motion					() const
{
	return					(m_seize_motion);
}

IC	const CDraggedBody *CAI_Stalker::dragged_body				() const
{
	return					(m_dragged_body);
}

IC	CAI_Stalker::CLaunch &CAI_Stalker::launch					()
{
	return					(m_launch);
}

IC	bool CAI_Stalker::prepares_launch							() const
{
	return					(!!m_launch.m_weapon);
}

IC	bool CAI_Stalker::launches									() const
{
	return					(m_launch.m_fires);
}

IC	const u32 &CAI_Stalker::throw_time_interval					() const
{
	return					(m_throw_time_interval);
}

IC	void CAI_Stalker::throw_time_interval						(const u32 &value)
{
	m_throw_time_interval	= value;
}

IC	const Fvector &CAI_Stalker::throw_target					() const
{
	return					(m_throw_target_position);
}

IC	void CAI_Stalker::sniper_update_rate						(bool value)
{
	m_sniper_update_rate	= value;
}

IC	bool CAI_Stalker::sniper_update_rate						() const
{
	return					(m_sniper_update_rate);
}

IC	void CAI_Stalker::hit_callback								(HitCallback const &hit_callback)
{
	m_hit_callback			= hit_callback;
}

IC	CCoverPoint const* const& CAI_Stalker::current_best_cover	() const
{
	return					(m_best_cover);
}

IC	const smart_cover::hurdle &CAI_Stalker::hurdle				() const
{
	return					(m_hurdle);
}

IC	const smart_cover::hurdle &CAI_Stalker::ledge				() const
{
	return					(m_ledge);
}

IC	void CAI_Stalker::sniper_fire_mode							(bool value)
{
	m_sniper_fire_mode		= value;
}

IC	bool CAI_Stalker::sniper_fire_mode							() const
{
	return					(m_sniper_fire_mode);
}

IC	void CAI_Stalker::take_items_enabled						(bool value)
{
	m_take_items_enabled	= value;
}

IC	bool CAI_Stalker::take_items_enabled						() const
{
	return					(m_take_items_enabled);
}

IC	void CAI_Stalker::death_sound_enabled						(bool value)
{
	m_death_sound_enabled	= value;
}

IC	bool CAI_Stalker::death_sound_enabled						() const
{
	return					(m_death_sound_enabled);
}

IC	u32 CAI_Stalker::pstl_min_queue_size_far						() const
{
	return					(m_pstl_min_queue_size_far);
}

IC	u32 CAI_Stalker::pstl_max_queue_size_far						() const
{
	return					(m_pstl_max_queue_size_far);
}

IC	u32 CAI_Stalker::pstl_min_queue_interval_far					() const
{
	return					(m_pstl_min_queue_interval_far);
}

IC	u32 CAI_Stalker::pstl_max_queue_interval_far					() const
{
	return					(m_pstl_max_queue_interval_far);
}

IC	u32 CAI_Stalker::pstl_min_queue_size_medium						() const
{
	return					(m_pstl_min_queue_size_medium);
}

IC	u32 CAI_Stalker::pstl_max_queue_size_medium						() const
{
	return					(m_pstl_max_queue_size_medium);
}

IC	u32 CAI_Stalker::pstl_min_queue_interval_medium					() const
{
	return					(m_pstl_min_queue_interval_medium);
}

IC	u32 CAI_Stalker::pstl_max_queue_interval_medium					() const
{
	return					(m_pstl_max_queue_interval_medium);
}

IC	u32 CAI_Stalker::pstl_min_queue_size_close						() const
{
	return					(m_pstl_min_queue_size_close);
}

IC	u32 CAI_Stalker::pstl_max_queue_size_close						() const
{
	return					(m_pstl_max_queue_size_close);
}

IC	u32 CAI_Stalker::pstl_min_queue_interval_close					() const
{
	return					(m_pstl_min_queue_interval_close);
}

IC	u32 CAI_Stalker::pstl_max_queue_interval_close					() const
{
	return					(m_pstl_max_queue_interval_close);
}

IC	u32 CAI_Stalker::shtg_min_queue_size_far						() const
{
	return					(m_shtg_min_queue_size_far);
}

IC	u32 CAI_Stalker::shtg_max_queue_size_far						() const
{
	return					(m_shtg_max_queue_size_far);
}

IC	u32 CAI_Stalker::shtg_min_queue_interval_far					() const
{
	return					(m_shtg_min_queue_interval_far);
}

IC	u32 CAI_Stalker::shtg_max_queue_interval_far					() const
{
	return					(m_shtg_max_queue_interval_far);
}

IC	u32 CAI_Stalker::shtg_min_queue_size_medium						() const
{
	return					(m_shtg_min_queue_size_medium);
}

IC	u32 CAI_Stalker::shtg_max_queue_size_medium						() const
{
	return					(m_shtg_max_queue_size_medium);
}

IC	u32 CAI_Stalker::shtg_min_queue_interval_medium					() const
{
	return					(m_shtg_min_queue_interval_medium);
}

IC	u32 CAI_Stalker::shtg_max_queue_interval_medium					() const
{
	return					(m_shtg_max_queue_interval_medium);
}

IC	u32 CAI_Stalker::shtg_min_queue_size_close						() const
{
	return					(m_shtg_min_queue_size_close);
}

IC	u32 CAI_Stalker::shtg_max_queue_size_close						() const
{
	return					(m_shtg_max_queue_size_close);
}

IC	u32 CAI_Stalker::shtg_min_queue_interval_close					() const
{
	return					(m_shtg_min_queue_interval_close);
}

IC	u32 CAI_Stalker::shtg_max_queue_interval_close					() const
{
	return					(m_shtg_max_queue_interval_close);
}

IC	u32 CAI_Stalker::snp_min_queue_size_far						() const
{
	return					(m_snp_min_queue_size_far);
}

IC	u32 CAI_Stalker::snp_max_queue_size_far						() const
{
	return					(m_snp_max_queue_size_far);
}

IC	u32 CAI_Stalker::snp_min_queue_interval_far					() const
{
	return					(m_snp_min_queue_interval_far);
}

IC	u32 CAI_Stalker::snp_max_queue_interval_far					() const
{
	return					(m_snp_max_queue_interval_far);
}

IC	u32 CAI_Stalker::snp_min_queue_size_medium						() const
{
	return					(m_snp_min_queue_size_medium);
}

IC	u32 CAI_Stalker::snp_max_queue_size_medium						() const
{
	return					(m_snp_max_queue_size_medium);
}

IC	u32 CAI_Stalker::snp_min_queue_interval_medium					() const
{
	return					(m_snp_min_queue_interval_medium);
}

IC	u32 CAI_Stalker::snp_max_queue_interval_medium					() const
{
	return					(m_snp_max_queue_interval_medium);
}

IC	u32 CAI_Stalker::snp_min_queue_size_close						() const
{
	return					(m_snp_min_queue_size_close);
}

IC	u32 CAI_Stalker::snp_max_queue_size_close						() const
{
	return					(m_snp_max_queue_size_close);
}

IC	u32 CAI_Stalker::snp_min_queue_interval_close					() const
{
	return					(m_snp_min_queue_interval_close);
}

IC	u32 CAI_Stalker::snp_max_queue_interval_close					() const
{
	return					(m_snp_max_queue_interval_close);
}

IC	u32 CAI_Stalker::mchg_min_queue_size_far						() const
{
	return					(m_mchg_min_queue_size_far);
}

IC	u32 CAI_Stalker::mchg_max_queue_size_far						() const
{
	return					(m_mchg_max_queue_size_far);
}

IC	u32 CAI_Stalker::mchg_min_queue_interval_far					() const
{
	return					(m_mchg_min_queue_interval_far);
}

IC	u32 CAI_Stalker::mchg_max_queue_interval_far					() const
{
	return					(m_mchg_max_queue_interval_far);
}

IC	u32 CAI_Stalker::mchg_min_queue_size_medium						() const
{
	return					(m_mchg_min_queue_size_medium);
}

IC	u32 CAI_Stalker::mchg_max_queue_size_medium						() const
{
	return					(m_mchg_max_queue_size_medium);
}

IC	u32 CAI_Stalker::mchg_min_queue_interval_medium					() const
{
	return					(m_mchg_min_queue_interval_medium);
}

IC	u32 CAI_Stalker::mchg_max_queue_interval_medium					() const
{
	return					(m_mchg_max_queue_interval_medium);
}

IC	u32 CAI_Stalker::mchg_min_queue_size_close						() const
{
	return					(m_mchg_min_queue_size_close);
}

IC	u32 CAI_Stalker::mchg_max_queue_size_close						() const
{
	return					(m_mchg_max_queue_size_close);
}

IC	u32 CAI_Stalker::mchg_min_queue_interval_close					() const
{
	return					(m_mchg_min_queue_interval_close);
}

IC	u32 CAI_Stalker::mchg_max_queue_interval_close					() const
{
	return					(m_mchg_max_queue_interval_close);
}

IC	u32 CAI_Stalker::auto_min_queue_size_far						() const
{
	return					(m_auto_min_queue_size_far);
}

IC	u32 CAI_Stalker::auto_max_queue_size_far						() const
{
	return					(m_auto_max_queue_size_far);
}

IC	u32 CAI_Stalker::auto_min_queue_interval_far					() const
{
	return					(m_auto_min_queue_interval_far);
}

IC	u32 CAI_Stalker::auto_max_queue_interval_far					() const
{
	return					(m_auto_max_queue_interval_far);
}

IC	u32 CAI_Stalker::auto_min_queue_size_medium						() const
{
	return					(m_auto_min_queue_size_medium);
}

IC	u32 CAI_Stalker::auto_max_queue_size_medium						() const
{
	return					(m_auto_max_queue_size_medium);
}

IC	u32 CAI_Stalker::auto_min_queue_interval_medium					() const
{
	return					(m_auto_min_queue_interval_medium);
}

IC	u32 CAI_Stalker::auto_max_queue_interval_medium					() const
{
	return					(m_auto_max_queue_interval_medium);
}

IC	u32 CAI_Stalker::auto_min_queue_size_close						() const
{
	return					(m_auto_min_queue_size_close);
}

IC	u32 CAI_Stalker::auto_max_queue_size_close						() const
{
	return					(m_auto_max_queue_size_close);
}

IC	u32 CAI_Stalker::auto_min_queue_interval_close					() const
{
	return					(m_auto_min_queue_interval_close);
}

IC	u32 CAI_Stalker::auto_max_queue_interval_close					() const
{
	return					(m_auto_max_queue_interval_close);
}



//IC	float CAI_Stalker::pstl_queue_fire_dist_close						() const
//{
//	return					(m_pstl_queue_fire_dist_close);
//}
IC	float CAI_Stalker::pstl_queue_fire_dist_med						() const
{
	return					(m_pstl_queue_fire_dist_med);
}
IC	float CAI_Stalker::pstl_queue_fire_dist_far						() const
{
	return					(m_pstl_queue_fire_dist_far);
}
//IC	float CAI_Stalker::shtg_queue_fire_dist_close						() const
//{
//	return					(m_shtg_queue_fire_dist_close);
//}
IC	float CAI_Stalker::shtg_queue_fire_dist_med						() const
{
	return					(m_shtg_queue_fire_dist_med);
}
IC	float CAI_Stalker::shtg_queue_fire_dist_far						() const
{
	return					(m_shtg_queue_fire_dist_far);
}
//IC	float CAI_Stalker::snp_queue_fire_dist_close						() const
//{
//	return					(m_snp_queue_fire_dist_close);
//}
IC	float CAI_Stalker::snp_queue_fire_dist_med						() const
{
	return					(m_snp_queue_fire_dist_med);
}
IC	float CAI_Stalker::snp_queue_fire_dist_far						() const
{
	return					(m_snp_queue_fire_dist_far);
}
//IC	float CAI_Stalker::mchg_queue_fire_dist_close						() const
//{
//	return					(m_mchg_queue_fire_dist_close);
//}
IC	float CAI_Stalker::mchg_queue_fire_dist_med						() const
{
	return					(m_mchg_queue_fire_dist_med);
}
IC	float CAI_Stalker::mchg_queue_fire_dist_far						() const
{
	return					(m_mchg_queue_fire_dist_far);
}
//IC	float CAI_Stalker::auto_queue_fire_dist_close						() const
//{
//	return					(m_auto_queue_fire_dist_close);
//}
IC	float CAI_Stalker::auto_queue_fire_dist_med						() const
{
	return					(m_auto_queue_fire_dist_med);
}
IC	float CAI_Stalker::auto_queue_fire_dist_far						() const
{
	return					(m_auto_queue_fire_dist_far);
}
