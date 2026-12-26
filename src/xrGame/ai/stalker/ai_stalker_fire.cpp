////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_fire.cpp
//	Created 	: 25.02.2003
//  Modified 	: 25.02.2003
//	Author		: Dmitriy Iassenev
//	Description : Fire and enemy parameters for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h" 
#include "ai_stalker.h"
#include "ai_stalker_impl.h"
#include "../../script_entity_action.h"
#include "../../inventory.h"
#include "../../ef_storage.h"
#include "../../stalker_decision_space.h"
#include "../../script_game_object.h"
#include "../../customzone.h"
#include "../../../Include/xrRender/KinematicsAnimated.h"
#include "../../agent_manager.h"
#include "../../probe_cost.h" // PROBE
#include "../../stalker_animation_manager.h"
#include "../../stalker_planner.h"
#include "../../ef_pattern.h"
#include "../../memory_manager.h"
#include "../../hit_memory_manager.h"
#include "../../enemy_manager.h"
#include "../../danger_manager.h"
#include "../../item_manager.h"
#include "../../stalker_movement_manager.h"
#include "../../entitycondition.h"
#include "../../sound_player.h"
#include "../../cover_point.h"
#include "../../cover_manager.h"
#include "../../agent_member_manager.h"
#include "../../agent_plan_manager.h"
#include "../../agent_location_manager.h"
#include "../../agent_plan_manager.h"
#include "../../danger_cover_location.h"
#include "../../object_handler_planner.h"
#include "../../object_handler_space.h"
#include "../../visual_memory_manager.h"
#include "../../detail_path_manager.h"
#include "../../weapon.h"
#include "../../WeaponMagazinedWGrenade.h"
#include "../../WeaponRPG7.h"
#include "../../WeaponShotgun.h"
#include "../../Explosive.h"
#include "../../MathUtils.h"
#include "../../agent_plan_manager.h"
#include "../../agent_enemy_manager.h"
#include "../../level_graph.h"
#include "../../actor.h"
#include "../../memory_space_impl.h"
#include "../../torch.h"
#include "../../smart_cover.h"
#include "../../../xrEngine/CameraBase.h"
#include "../../actor_memory.h"
#include "../../PHMovementControl.h"
#include "ai_stalker_space.h"
#include "../../effectorshot.h"
#include "../../BoneProtections.h"
#include "../../RadioactiveZone.h"
#include "../../restricted_object.h"
#include "../../ai_object_location.h"
#include "../../grenade.h"
#include "../../phworld.h"
#include "../../stalker_animation_names.h"
#include "../../agent_corpse_manager.h"
#include "../../clsid_game.h"
#include "../../CharacterPhysicsSupport.h"
#include "../../stalker_planner.h"
#include "../../stalker_decision_space.h"
#include "../../script_game_object.h"
#include "../../inventory.h"

#include "../../trajectories.h"
#include "../../stalker_combat_actions.h"
#include "../../motion_room.h"
#include "../../sight_manager.h"
#include "../../../xrEngine/Environment.h"
#include "../../../xrEngine/Wind.h"
#include "../../gamepersistent.h"

using namespace StalkerSpace;

extern const float MIN_SUITABLE_ENEMY_DISTANCE;

static float const DANGER_DISTANCE = 3.f;
static u32	 const DANGER_INTERVAL = 120000;

static float const PRECISE_DISTANCE = 2.5f;
static float const FLOOR_DISTANCE = 2.f;
static float const NEAR_DISTANCE = 2.5f;
static u32	 const FIRE_MAKE_SENSE_INTERVAL = 10000;
// at a wall that stops a bullet : in the light he sees at once what it is, in the dark and in smoke he may be wrong
static u32	 const WALL_FIRE_INTERVAL = 700;
static u32	 const DARK_WALL_FIRE_INTERVAL = 4000;
static float const PIERCED_SHOOT_FACTOR = .5f;
static float const DARK_DISPERSION_FACTOR = 2.f;
static float const STUNNED_DISPERSION_FACTOR = 4.f;
static float const SUPPRESSED_DISPERSION_FACTOR = 1.f;		// of the suppression, so much is added
static float const LAST_STAND_DISPERSION_FACTOR = 2.5f;		// from the ground, with a wound
static float const DRAG_DISPERSION_FACTOR = 1.6f;			// of the one who is dragged, and of the one who drags him and holds a pistol in one hand
static u32	 const SMOKE_FIRE_INTERVAL = 2500;				// so long a man of the middle rank fires where he has seen the enemy before the smoke
static float const SMOKE_DISPERSION_FACTOR = 3.f;			// of the blindness, so much is added
static float const SMOKE_CLEAR_FACTOR = .3f;				// nobody makes out a man through a thicker one
static float const BLIND_DISPERSION_FACTOR = 5.f;			// he holds the weapon over his head and does not look
static float const RECOIL_DISPERSION_FACTOR = .1f;			// of every round, for the one who shoots twice as wide with this weapon
static float const MAX_DISPERSION = 10.f;					// degrees : whatever has come together, he fires at the enemy and not at the sky

static float const min_throw_distance = 10.f;
static u32	 const pistol_type = 5;
static u32	 const shotgun_type = 9;
static u32	 const machine_gun_type = 10;
static u32	 const sniper_rifle_type = 11;
static u32	 const launcher_type = 12;			// a whole one, not that under a barrel

// So many times wider he shoots with this weapon than with one that anybody can handle, and so much longer he needs for everything he does with it.
// With a wounded arm a pistol is easier to hold than what needs both of them
float CAI_Stalker::clumsiness(const CWeapon &weapon) const
{
	static float const		s_pistol_factor = 1.3f, s_rifle_factor = 1.8f;

	float const				usual = 1.f + (m_fRankClumsiness - 1.f)*weapon.GetDifficulty();
	return					(arm_wounded() ? usual*(weapon.ef_weapon_type() == pistol_type ? s_pistol_factor : s_rifle_factor) : usual);
}

float CAI_Stalker::weapon_delay(const CWeapon &weapon) const
{
	return					(_sqrt(rank_delay()*clumsiness(weapon)));
}

// The states of a grenade last as long as the hands of the player need. The arm of a stalker is before him a quarter of a second after the beginning
// of the swing, in half a second it would swing anew. He takes the pin out and draws the arm back the sooner, the more experienced he is
float CAI_Stalker::missile_delay(u32 state) const
{
	static float const		s_swing_factor = .65f;

	switch (state) {
		case CMissile::eThrowStart:	return	(_sqrt(rank_delay()));
		case CMissile::eThrow:		return	(s_swing_factor);
		default:					return	(1.f);
	}
}

Fvector CAI_Stalker::weapon_shift(const CWeapon &weapon) const
{
	return					(animation().weapon_shift());
}

float CAI_Stalker::recoil() const
{
	static float const		fall_speed = 2.f;			// rounds in a second

	return					(_max(m_recoil - fall_speed*float(Device.dwTimeGlobal - m_recoil_time)/1000.f, 0.f));
}

// the burst of the one who cannot hold the weapon runs away
float CAI_Stalker::weapon_dispersion_factor(const CWeapon &weapon, float recoil) const
{
	return					(clumsiness(weapon)*(1.f + RECOIL_DISPERSION_FACTOR*(clumsiness(weapon) - 1.f)*recoil));
}

float CAI_Stalker::GetWeaponAccuracy() const
{
	float				base = PI / 180.f;

	//влияние ранга на меткость
	base *= m_fRankDisperison;
	if (const CWeapon *weapon = smart_cast<const CWeapon*>(inventory().ActiveItem()))
		base				*= weapon_dispersion_factor(*weapon, recoil());
	base *= STUNNED_DISPERSION_FACTOR + (1.f - STUNNED_DISPERSION_FACTOR)*awareness();

	if (const CEntityAlive *enemy = memory().enemy().selected())
		base			*= DARK_DISPERSION_FACTOR + (1.f - DARK_DISPERSION_FACTOR)*memory().visual().object_visibility(enemy);

	base				*= 1.f + SUPPRESSED_DISPERSION_FACTOR*suppression();
	base				*= 1.f + SMOKE_DISPERSION_FACTOR*blindness();

	const CStalkerCombatActionSmartCover	*action = smart_cover_action();
	if (action && action->fires_blindly())
		base			*= BLIND_DISPERSION_FACTOR;
	if (fights_on())
		base			*= LAST_STAND_DISPERSION_FACTOR;
	if (m_dragged_body || combat_action(StalkerDecisionSpace::eWorldOperatorDragWounded))
		base			*= DRAG_DISPERSION_FACTOR;

	// a machine gun is too heavy for the hip, a short weapon is made for it
	bool const			in_hands = inventory().ActiveItem() && (inventory().ActiveItem() == inventory().ItemFromSlot(RIFLE_SLOT));
	if (in_hands && hip_fire_mode())
		base			*= range_style().m_hip_factor;

	bool const			stands = movement().body_state() == eBodyStateStand;
	bool const			moves = !movement().path_completed();
	if (moves && (movement().movement_type() == eMovementTypeRun))
		base			*= 1.f + m_fRankMovement*((stands ? m_disp_run_stand : m_disp_run_crouch) - 1.f);
	else if ((moves && (movement().movement_type() == eMovementTypeWalk)) || hip_fire_mode())
		base			*= 1.f + m_fRankMovement*((stands ? m_disp_walk_stand : m_disp_walk_crouch) - 1.f);
	else if (zoom_state())
		base			*= stands ? m_disp_stand_stand : m_disp_stand_crouch;
	else
		base			*= stands ? m_disp_stand_stand_zoom : m_disp_stand_crouch_zoom;

	return				(_min(base, deg2rad(MAX_DISPERSION)));
}

void CAI_Stalker::g_fireParams(const CHudItem* pHudItem, Fvector& P, Fvector& D)
{
	// it may leave his left hand while there is a weapon in the right one
	if (smart_cast<const CMissile*>(pHudItem)) {
		update_throw_params();
		P = m_throw_position;
		D = Fvector().set(m_throw_velocity).normalize();
		VERIFY(!fis_zero(D.square_magnitude()));
		return;
	}

	//.	VERIFY				(inventory().ActiveItem());
	if (!inventory().ActiveItem()) {
#ifdef DEBUG
		Msg("! CAI_Stalker::g_fireParams() : VERIFY(inventory().ActiveItem())");
#endif // DEBUG
		P = Position();
		D = Fvector().set(0.f, 0.f, 1.f);
		return;
	}

	CWeapon				*weapon = smart_cast<CWeapon*>(inventory().ActiveItem());
	if (!weapon) {
		CMissile		*missile = smart_cast<CMissile*>(inventory().ActiveItem());
		if (missile) {
			update_throw_params();
			P = m_throw_position;
			D = Fvector().set(m_throw_velocity).normalize();
			VERIFY(!fis_zero(D.square_magnitude()));
			return;
		}

		P = eye_matrix.c;
		D = eye_matrix.k;

		if (weapon_shot_effector().IsActive())
			D = weapon_shot_effector_direction(D);

		VERIFY(!fis_zero(D.square_magnitude()));
		return;
	}

	if (!g_Alive()) {
		P = weapon->get_LastFP();
		D = weapon->get_LastFD();
		VERIFY(!fis_zero(D.square_magnitude()));
		return;
	}

	if (m_launch.m_weapon == weapon) {
		P = launch_position();
		D = launch_direction(P);
		return;
	}

	bool const				drags = animation().global_selector() && combat_action(StalkerDecisionSpace::eWorldOperatorDragWounded);
	if ((m_crawl_motion == eCrawlMotionFire) || (m_crawl_motion == eCrawlMotionDragFire) || drags) {
		P = weapon->get_LastFP();
		D = fight_direction(P);
		return;
	}

	if (!animation().script_animations().empty() || animation().global_selector()) {
		P = weapon->get_LastFP();

		if (sniper_fire_mode())
			D.setHP(-movement().m_head.target.yaw, -movement().m_head.target.pitch);
		else
			D = weapon->get_LastFD();
		VERIFY(!fis_zero(D.square_magnitude()));

		return;
	}

	switch (movement().body_state()) {
	case eBodyStateStand: {
		if (movement().movement_type() == eMovementTypeStand) {
			P = eye_matrix.c;
			D = eye_matrix.k;
			if (weapon_shot_effector().IsActive())
				D = weapon_shot_effector_direction(D);
			VERIFY(!fis_zero(D.square_magnitude()));
		}
		else {
			D.setHP(-movement().m_head.current.yaw, -movement().m_head.current.pitch);
			if (weapon_shot_effector().IsActive())
				D = weapon_shot_effector_direction(D);
			Center(P);
			P.mad(D, .5f);
			P.y += .50f;
			VERIFY(!fis_zero(D.square_magnitude()));
		}

		if (sniper_fire_mode())
			D.setHP(-movement().m_head.target.yaw, -movement().m_head.target.pitch);

		return;
	}
	case eBodyStateCrouch: {
		P = eye_matrix.c;
		D = eye_matrix.k;
		if (weapon_shot_effector().IsActive())
			D = weapon_shot_effector_direction(D);

		VERIFY(!fis_zero(D.square_magnitude()));

		if (sniper_fire_mode())
			D.setHP(-movement().m_head.target.yaw, -movement().m_head.target.pitch);

		return;
	}
	default: NODEFAULT;
	}

#ifdef DEBUG
	P = weapon->get_LastFP();
	D = weapon->get_LastFD();
	VERIFY(!fis_zero(D.square_magnitude()));
#endif
}

void CAI_Stalker::g_WeaponBones(int &L, int &R1, int &R2)
{
	int				r_hand, r_finger2, l_finger1;
	CObjectHandler::weapon_bones(r_hand, r_finger2, l_finger1);
	R1 = r_hand;
	R2 = r_finger2;
	if (animation().hand_usage())
		L = R2;
	else
		L = l_finger1;
}

BOOL CAI_Stalker::g_State(SEntityState& state) const
{
	state = SEntityState();
	state.bCrouch = (movement().body_state() == eBodyStateCrouch);
	state.fVelocity = m_pPhysics_support->movement()->GetVelocityActual();
	return TRUE;
}

void CAI_Stalker::Hit(SHit* pHDS)
{
	//хит может меняться в зависимости от ранга (новички получают больше хита, чем ветераны)
	SHit HDS = *pHDS;
	HDS.add_wound = true;

	float hit_power = HDS.power * m_fRankImmunity;

	if (m_boneHitProtection && HDS.hit_type == ALife::eHitTypeFireWound)
	{
		float BoneArmor = m_boneHitProtection->getBoneArmor(HDS.bone());
		float ap = HDS.armor_piercing;
		if (!fis_zero(BoneArmor, EPS))
		{
			if (ap > BoneArmor)
			{
				float d_hit_power = (ap - BoneArmor) / ap;
				if (d_hit_power < m_boneHitProtection->m_fHitFracNpc)
					d_hit_power = m_boneHitProtection->m_fHitFracNpc;

				hit_power *= d_hit_power;
				VERIFY(hit_power >= 0.0f);
			}
			else
			{
				hit_power *= m_boneHitProtection->m_fHitFracNpc;
				HDS.add_wound = false;
			}
		}

		if (helpless()) //уже лежит => добивание
		{
			hit_power = 1000.f;
		}
	}
	HDS.power = hit_power;

	// not every man is dead at once : he falls, and a comrade may drag him away. Nothing saves from a bullet in the head
	static float const		last_chance_health = .05f, last_chance_time = 1.5f;
	bool const				bullet = (HDS.hit_type == ALife::eHitTypeFireWound) || (HDS.hit_type == ALife::eHitTypeExplosion);
	bool const				head = (HDS.bone() != BI_NONE) && (HDS.bone() == smart_cast<IKinematics*>(Visual())->LL_BoneID(pSettings->r_string(cNameSect(), "bone_head")));
	conditions().SetLastChance(m_last_chance && bullet && !head && !wounded() ? last_chance_health : 0.f, last_chance_time);

	if (g_Alive())
	{
		bool already_critically_wounded = critically_wounded();

		if (!already_critically_wounded)
		{
			const CCoverPoint		*cover = agent_manager().member().member(this).cover();
			if (!invulnerable() && cover && HDS.initiator() &&
				(HDS.initiator()->ID() != ID()) && !fis_zero(HDS.damage()))
			{
				// he has not come to it yet, a nearer one may do now
				if (!brain().affect_cover())
					m_best_cover_actual = false;
				// the one who leans out is seen, it is not the fault of the place
				else if (!looked_out())
					agent_manager().location().add(xr_new<CDangerCoverLocation>(cover, Device.dwTimeGlobal, DANGER_INTERVAL, DANGER_DISTANCE));
			}
		}

		const CEntityAlive	*entity_alive = smart_cast<const CEntityAlive*>(HDS.initiator());
		if (entity_alive && !wounded()) {
			if (is_relation_enemy(entity_alive))
				sound().play(eStalkerSoundInjuring);
			else if (entity_alive->human_being() && (entity_alive != this) && (HDS.hit_type == ALife::eHitTypeFireWound))
				sound().play(eStalkerSoundInjuringByFriend);
		}

		int							weapon_type = -1;
		if (best_weapon())
			weapon_type = best_weapon()->object().ef_weapon_type();

		if (
			!wounded() &&
			!already_critically_wounded)
		{
			bool					became_critically_wounded = update_critical_wounded(HDS.boneID, HDS.power);
			if (
				!became_critically_wounded &&
				animation().script_animations().empty() &&
				(HDS.bone() != BI_NONE)
				)
			{
				Fvector					D;
				float					yaw, pitch;
				D.getHP(yaw, pitch);

#pragma todo("Dima to Dima : forward-back bone impulse direction has been determined incorrectly!")
				float					power_factor = m_power_fx_factor * HDS.damage() / 100.f;
				clamp(power_factor, 0.f, 1.f);

				//IKinematicsAnimated		*tpKinematics = smart_cast<IKinematicsAnimated*>(Visual());
				IKinematics *tpKinematics = smart_cast<IKinematics*>(Visual());
#ifdef DEBUG
				tpKinematics->LL_GetBoneInstance(HDS.bone());
				if (HDS.bone() >= tpKinematics->LL_BoneCount()) {
					Msg("tpKinematics has no bone_id %d", HDS.bone());
					HDS._dump();
				}
#endif
				//				int						fx_index = iFloor(tpKinematics->LL_GetBoneInstance(HDS.bone()).get_param(1) + (angle_difference(movement().m_body.current.yaw,-yaw) <= PI_DIV_2 ? 0 : 1));
				//				if (fx_index != -1)
				//					animation().play_fx	(power_factor,fx_index);
			}
			else {
				if (!already_critically_wounded && became_critically_wounded) {
					if (HDS.who) {
						CAI_Stalker		*stalker = smart_cast<CAI_Stalker*>(HDS.who);
						if (stalker && stalker->g_Alive())
							stalker->on_critical_wound_initiator(this);
					}
				}
			}
		}
	}

	if (g_Alive() && (!m_hit_callback || m_hit_callback(&HDS)))
	{
		float const damage_factor = invulnerable() ? 0.f : 100.f;
		memory().hit().add(damage_factor*HDS.damage(), HDS.direction(), HDS.who, HDS.boneID);
	}

	//conditions().health()			= 1.f;

	inherited::Hit(&HDS);
}

void CAI_Stalker::HitSignal(float amount, Fvector& vLocalDir, CObject* who, s16 element)
{
}

void CAI_Stalker::OnItemTake(CInventoryItem *inventory_item)
{
	CObjectHandler::OnItemTake(inventory_item);
	m_item_actuality = false;
	m_sell_info_actuality = false;
	if (CWeapon *PROBE_weapon = smart_cast<CWeapon*>(inventory_item)) { // PROBE
		float const PROBE_aimed = m_fRankDisperison*m_disp_stand_stand, PROBE_own = rad2deg(PROBE_weapon->GetBaseDispersion(1.f)); // PROBE
		float const PROBE_recoil = _max(10.f - 2.f*9.f*60.f/pSettings->r_float(PROBE_weapon->cNameSect(), "rpm"), 1.f); // PROBE
		Msg("PROBE_MASTERY %d rank %d %s: difficulty %.2f, clumsiness %.2f, spread of the 1st round %.2f, of the 10th %.2f degrees, %.2f of them its own, delay %.2f", ID(), Rank(), *PROBE_weapon->cNameSect(), PROBE_weapon->GetDifficulty(), clumsiness(*PROBE_weapon), PROBE_own + PROBE_aimed*weapon_dispersion_factor(*PROBE_weapon, 1.f), PROBE_own + PROBE_aimed*weapon_dispersion_factor(*PROBE_weapon, PROBE_recoil), PROBE_own, weapon_delay(*PROBE_weapon)); // PROBE
	} // PROBE
}

void CAI_Stalker::OnItemDrop(CInventoryItem *inventory_item)
{
	CObjectHandler::OnItemDrop(inventory_item);

	m_item_actuality = false;
	m_sell_info_actuality = false;

	if (!g_Alive())
		return;

	if (!critically_wounded())
		return;

	//	VERIFY						(inventory().ActiveItem());

	if (inventory().ActiveItem() && (inventory().ActiveItem() != inventory_item))
		return;

	brain().CStalkerPlanner::m_storage.set_property(StalkerDecisionSpace::eWorldPropertyCriticallyWounded, false);
}

// neither a pistol nor a launcher
static bool is_long(const CWeapon &weapon)
{
	return					((weapon.ef_weapon_type() > pistol_type) && (weapon.ef_weapon_type() < launcher_type));
}

//												name			min		best	max		hip		line			closer	away	bursts
static const SRangeStyle	s_shotgun_range		= { "shotgun",		.2f,	.3f,	.5f,	.7f,	eLineFront,		true,	false,	false };
static const SRangeStyle	s_pistol_range		= { "pistol",		.17f,	.35f,	.5f,	1.f,	eLineMiddle,	true,	false,	true };
static const SRangeStyle	s_short_range		= { "short",		.28f,	.55f,	.85f,	.6f,	eLineFront,		true,	false,	true };	// submachine guns and carbines
static const SRangeStyle	s_rifle_range		= { "rifle",		.32f,	.6f,	.95f,	1.f,	eLineMiddle,	false,	false,	true };
static const SRangeStyle	s_sniper_range		= { "sniper",		.5f,	.7f,	1.5f,	1.5f,	eLineBack,		false,	true,	true };
static const SRangeStyle	s_machine_gun_range	= { "machine gun",	.6f,	1.f,	1.45f,	2.5f,	eLineBack,		false,	true,	true };
static const SRangeStyle	s_launcher_range	= { "launcher",		.5f,	.65f,	.85f,	1.f,	eLineBack,		false,	true,	false };

static const u32			sniper_main_type = 3;		// of the config, a vintorez too : it is nearer and quieter
static const u32			short_animation_slot = 8;	// it is held as a short one

static const SRangeStyle &range_style_of(const CWeapon &weapon)
{
	if (weapon.ef_weapon_type() <= pistol_type)
		return				(s_pistol_range);
	if (weapon.ef_weapon_type() == shotgun_type)
		return				(s_shotgun_range);
	if (weapon.ef_weapon_type() == machine_gun_type)
		return				(s_machine_gun_range);
	if (weapon.ef_weapon_type() == launcher_type)
		return				(s_launcher_range);
	if (weapon.ef_main_weapon_type() == sniper_main_type)
		return				(s_sniper_range);

	return					(weapon.animation_slot() == short_animation_slot ? s_short_range : s_rifle_range);
}

static float launch_max_distance(const CWeapon &launcher);

static SRange range_of(const CWeapon &weapon)
{
	static const float		max_reach = 100.f;		// farther nobody sees anything

	const SRangeStyle		&style = range_style_of(weapon);
	float const				reach = _min(weapon.ef_weapon_type() == launcher_type ? launch_max_distance(weapon) : weapon.GetReach(), max_reach);
	return					{ style.m_min*reach, style.m_best*reach, style.m_max*reach };
}

// how many metres it is too near or too far for this weapon
static float range_error(const CWeapon &weapon, float distance)
{
	SRange const			range = range_of(weapon);
	return					(_max(_max(range.m_min - distance, distance - range.m_max), 0.f));
}

// in his hands, or on his back while he has a pistol in them
static const CWeapon *main_weapon(const CAI_Stalker &stalker)
{
	const CWeapon			*weapon = smart_cast<const CWeapon*>(stalker.inventory().ItemFromSlot(RIFLE_SLOT));
	return					(weapon ? weapon : smart_cast<const CWeapon*>(stalker.best_weapon()));
}

const SRangeStyle &CAI_Stalker::range_style() const
{
	const CWeapon			*weapon = main_weapon(*this);
	return					(weapon ? range_style_of(*weapon) : s_pistol_range);
}

// the shotgun of the enemy if he has seen it in his hands
static const CWeapon *enemy_shotgun(const CAI_Stalker &stalker)
{
	const CEntityAlive		*enemy = stalker.memory().enemy().selected();
	const CInventoryOwner	*owner = smart_cast<const CInventoryOwner*>(enemy);
	if (!owner || (stalker.memory().visual().visible_object_time_last_seen(enemy) == u32(-1)))
		return				(0);

	const CWeapon			*weapon = smart_cast<const CWeapon*>(owner->inventory().ActiveItem());
	return					(weapon && (weapon->ef_weapon_type() == shotgun_type) ? weapon : 0);
}

// a novice is mistaken by a half, another time in another way, a master hardly at all
SRange CAI_Stalker::range() const
{
	static const float		max_mistake = .7f;		// of the one who does not think at all
	static const u32		period = 30000;

	const CWeapon			*weapon = main_weapon(*this);
	if (!weapon)
		return				{ MIN_SUITABLE_ENEMY_DISTANCE, 10.f, 170.f };

	CRandom					random(s32(u32(ID())*83492791 ^ (Device.dwTimeGlobal/period)*19349663));
	float const				factor = 1.f + (1.f - _min(rank_cover(), 1.f))*random.randFs(max_mistake);
	SRange					result = range_of(*weapon);
	result.m_min			*= factor;
	result.m_best			*= factor;
	result.m_max			*= factor;

	// a shotgun must not come near, those who go to the enemy themselves do not think of it
	const CWeapon			*shotgun = (range_style().m_line != eLineFront) && thinks_of_covers() ? enemy_shotgun(*this) : 0;
	if (shotgun) {
		result.m_min		= _max(result.m_min, shotgun->GetReach());
		result.m_best		= _max(result.m_best, result.m_min);
		result.m_max		= _max(result.m_max, 1.5f*result.m_min);
	}
	return					(result);
}

bool CAI_Stalker::comes_closer(const Fvector &enemy_position) const
{
	return					(range_style().m_comes_closer && (Position().distance_to(enemy_position) > (shotgunner() ? shot_distance() : range().m_max)));
}

// long before it is too late
bool CAI_Stalker::keeps_away(const Fvector &enemy_position) const
{
	static const float		near_factor = .6f;		// of the minimum

	float const				distance = Position().distance_to(enemy_position);
	if (range_style().m_keeps_away && (distance < near_factor*range().m_min))
		return				(true);

	const CWeapon			*shotgun = (range_style().m_line != eLineFront) && thinks_of_covers() ? enemy_shotgun(*this) : 0;
	return					(shotgun && (distance < shotgun->GetReach()));
}

// what a weapon is worth against his enemy at this moment
float CAI_Stalker::evaluate(const CInventoryItem *item) const
{
	static float const	draw_distance = 10.f;		// a pistol is drawn when the enemy is so near
	static float const	hold_distance = 15.f;		// and put away when he is so far
	static float const	reload_factor = .01f;
	static float const	launcher_factor = 2.f;		// so much farther a grenade is of no use
	static float const	max_clumsiness = 1.7f;		// with it he still trusts himself
	static float const	hold_error = 5.f;			// metres, he does not change them all the time
	static float const	monster_error = 5.f;		// a shotgun is better against a beast

	ai().ef_storage().non_alife().member_item() = &item->object();
	float const			result = ai().ef_storage().m_pfWeaponEffectiveness->ffGetValue();

	const CWeapon		*weapon = smart_cast<const CWeapon*>(item);
	const CEntityAlive	*enemy = memory().enemy().selected();
	if (!enemy || !weapon)
		return				(result);

	// with a bullet in his arm he puts the long one away and fires his pistol, if he has one
	if (arm_wounded() && (weapon->ef_weapon_type() != pistol_type))
		for (const CInventoryItem *other : inventory().m_all) {
			const CWeapon	*pistol = smart_cast<const CWeapon*>(other);
			if (pistol && (pistol->ef_weapon_type() == pistol_type) && pistol->can_kill())
				return		(reload_factor*result);
		}

	// a rocket waits for a target that is worth it, a grenade is not for one who is near or for a beast
	if (weapon->ef_weapon_type() == launcher_type) {
		float const		distance = launcher_factor*(inventory().ActiveItem() == item ? draw_distance : hold_distance);
		bool const		useless = !launch_style(*weapon).m_arc || !enemy->human_being() || (Position().distance_to_sqr(enemy->Position()) < _sqr(distance));
		return			(useless ? reload_factor*result : result);
	}

	// of two long weapons he takes the one that suits the distance
	if (is_long(*weapon)) {
		float const			distance = Position().distance_to(enemy->Position());
		auto				error = [&](const CWeapon &other) {
			float const		result = range_error(other, distance) + (!enemy->human_being() && (other.ef_weapon_type() != shotgun_type) ? monster_error : 0.f);
			return			(inventory().ActiveItem() == &other ? result - hold_error : result);
		};
		for (const CInventoryItem *other : inventory().m_all) {
			const CWeapon	*other_weapon = other != item ? smart_cast<const CWeapon*>(other) : 0;
			if (other_weapon && is_long(*other_weapon) && other_weapon->can_kill() && (error(*other_weapon) < error(*weapon)))
				return		(reload_factor*result);
		}
	}

	// the experienced draw another weapon that is loaded, it is quicker than to reload. A sniper rifle is too long for one who is near,
	// and the others put it or a machine gun away then because they cannot handle it
	bool const			experienced = rank_delay() < 1.f;
	bool const			sniper_rifle = weapon->ef_weapon_type() == sniper_rifle_type;
	bool const			unwieldy = (sniper_rifle || (weapon->ef_weapon_type() == machine_gun_type)) && (clumsiness(*weapon) > max_clumsiness);
	if (!unwieldy && (!experienced || (weapon->GetAmmoElapsed() && !sniper_rifle)))
		return				(result);

	float const			distance = inventory().ActiveItem() == item ? draw_distance : hold_distance;
	return					(Position().distance_to_sqr(enemy->Position()) < _sqr(distance) ? reload_factor*result : result);
}

void CAI_Stalker::update_best_item_info()
{
	{

		ai().ef_storage().alife_evaluation(false);
		if (
			m_item_actuality &&
			m_best_item_to_kill &&
			m_best_item_to_kill->can_kill()
			) {

			if (!memory().enemy().selected() || keeps_weapon())
				return;

			ai().ef_storage().non_alife().member() = this;
			ai().ef_storage().non_alife().enemy() = memory().enemy().selected() ? memory().enemy().selected() : this;
			// he goes back to the rifle as soon as the pistol is not needed any more
			float const								value = evaluate(m_best_item_to_kill);
			if (fsimilar(value, m_best_item_value) && (m_best_item_to_kill->object().ef_weapon_type() != 5))
				return;
		}

		// initialize parameters
		m_item_actuality = true;
		ai().ef_storage().non_alife().member() = this;
		ai().ef_storage().non_alife().enemy() = memory().enemy().selected() ? memory().enemy().selected() : this;
		m_best_item_to_kill = 0;
		m_best_ammo = 0;
		m_best_found_item_to_kill = 0;
		m_best_found_ammo = 0;
		m_best_item_value = 0.f;

		// try to find the best item which can kill
		{
			TIItemContainer::iterator					I = inventory().m_all.begin();
			TIItemContainer::iterator					E = inventory().m_all.end();
			for (; I != E; ++I) {
				if ((*I)->can_kill()) {
					float								value;
					if (memory().enemy().selected())
						value = evaluate(*I);
					else
						value = (float)(*I)->Cost();

					if (!fsimilar(value, m_best_item_value) && (value < m_best_item_value))
						continue;

					if (!fsimilar(value, m_best_item_value) && (value > m_best_item_value)) {
						m_best_item_value = value;
						m_best_item_to_kill = *I;
						continue;
					}

					VERIFY(fsimilar(value, m_best_item_value));
					if (m_best_item_to_kill && ((*I)->Cost() <= m_best_item_to_kill->Cost()))
						continue;

					m_best_item_value = value;
					m_best_item_to_kill = *I;
				}
			}
		}

		// check if we found
		if (m_best_item_to_kill) {
			m_best_ammo = m_best_item_to_kill;
			return;
		}

		// so we do not have such an item
		// check if we remember we saw item which can kill
		// or items which can make my item killing
	{
		xr_vector<const CGameObject*>::const_iterator	I = memory().item().objects().begin();
		xr_vector<const CGameObject*>::const_iterator	E = memory().item().objects().end();
		for (; I != E; ++I) {
			const CInventoryItem	*inventory_item = smart_cast<const CInventoryItem*>(*I);
			if (!inventory_item || !memory().item().useful(&inventory_item->object()))
				continue;
			CInventoryItem			*item = inventory_item->can_kill(&inventory());
			if (item) {
				ai().ef_storage().non_alife().member_item() = &inventory_item->object();
				float value = ai().ef_storage().m_pfWeaponEffectiveness->ffGetValue();
				if (value > m_best_item_value) {
					m_best_item_value = value;
					m_best_found_item_to_kill = inventory_item;
					m_best_found_ammo = 0;
					m_best_ammo = item;
				}
			}
			else {
				item = inventory_item->can_make_killing(&inventory());
				if (!item)
					continue;

				ai().ef_storage().non_alife().member_item() = &item->object();
				float value = ai().ef_storage().m_pfWeaponEffectiveness->ffGetValue();
				if (value > m_best_item_value) {
					m_best_item_value = value;
					m_best_item_to_kill = item;
					m_best_found_item_to_kill = 0;
					m_best_found_ammo = inventory_item;
				}
			}
		}
	}

	// check if we found such an item
	if (m_best_found_item_to_kill || m_best_found_ammo)
		return;

	// check if we remember we saw item to kill
	// and item which can make this item killing
	xr_vector<const CGameObject*>::const_iterator	I = memory().item().objects().begin();
	xr_vector<const CGameObject*>::const_iterator	E = memory().item().objects().end();
	for (; I != E; ++I) {
		const CInventoryItem	*inventory_item = smart_cast<const CInventoryItem*>(*I);
		if (!inventory_item || !memory().item().useful(&inventory_item->object()))
			continue;
		const CInventoryItem	*item = inventory_item->can_kill(memory().item().objects());
		if (item) {
			ai().ef_storage().non_alife().member_item() = &inventory_item->object();
			float value = ai().ef_storage().m_pfWeaponEffectiveness->ffGetValue();
			if (value > m_best_item_value) {
				m_best_item_value = value;
				m_best_found_item_to_kill = inventory_item;
				m_best_found_ammo = item;
			}
		}
	}
	}
}



bool CAI_Stalker::item_to_kill()
{
	update_best_item_info();
	return					(!!m_best_item_to_kill);
}

bool CAI_Stalker::item_can_kill()
{
	update_best_item_info();
	return					(!!m_best_ammo);
}

bool CAI_Stalker::remember_item_to_kill()
{
	update_best_item_info();
	return					(!!m_best_found_item_to_kill);
}

bool CAI_Stalker::remember_ammo()
{
	update_best_item_info();
	return					(!!m_best_found_ammo);
}

bool CAI_Stalker::ready_to_kill()
{
	return					(
		m_best_item_to_kill &&
		inventory().ActiveItem() &&
		(inventory().ActiveItem()->object().ID() == m_best_item_to_kill->object().ID()) &&
		m_best_item_to_kill->ready_to_kill()
		);
}

bool CAI_Stalker::ready_to_detour()
{
	if (!ready_to_kill())
		return			(false);

	CWeapon				*weapon = smart_cast<CWeapon*>(m_best_item_to_kill);
	if (!weapon)
		return			(false);

	return				(weapon->GetAmmoElapsed() > weapon->GetAmmoMagSize() / 2);
}

class ray_query_param	{
public:
	CAI_Stalker				*m_holder;
	float					m_power;
	float					m_power_threshold;
	bool					m_can_kill_enemy;
	float					m_pick_distance;

public:
	IC				ray_query_param(const CAI_Stalker *holder, float power_threshold, float distance)
	{
		m_holder = const_cast<CAI_Stalker*>(holder);
		m_power_threshold = power_threshold;
		m_power = 1.f;
		m_can_kill_enemy = false;
		m_pick_distance = distance;
	}
};

IC BOOL ray_query_callback(collide::rq_result& result, LPVOID params)
{
	ray_query_param						*param = (ray_query_param*)params;

	// friends are looked for by where they are, see can_kill_member
	CEntityAlive						*entity_alive = smart_cast<CEntityAlive*>(result.O);
	if (entity_alive && !param->m_holder->is_relation_enemy(entity_alive))
		return							(true);

	float								power = param->m_holder->feel_vision_mtl_transp(result.O, result.element);
	param->m_power *= power;

	//	if (power >= .05f) {
	//		param->m_pick_distance			= result.range;
	//		return							(true);
	//	}

	if (!result.O) {
		if (param->m_power > param->m_power_threshold)
			return						(true);

		param->m_pick_distance = result.range;
		return							(false);
	}

	if (!entity_alive) {
		if (param->m_power > param->m_power_threshold)
			return						(true);

		param->m_pick_distance = result.range;
		return							(false);
	}

	param->m_can_kill_enemy = true;
	param->m_pick_distance = result.range;
	return								(false);
}

void CAI_Stalker::can_kill_entity(const Fvector &position, const Fvector &direction, float distance, collide::rq_results& rq_storage)
{
	VERIFY(!fis_zero(direction.square_magnitude()));

	collide::ray_defs				ray_defs(position, direction, distance, CDB::OPT_CULL, collide::rqtBoth);
	VERIFY(!fis_zero(ray_defs.dir.square_magnitude()));

	ray_query_param					params(this, memory().visual().transparency_threshold(), distance);

	Level().ObjectSpace.RayQuery(rq_storage, ray_defs, ray_query_callback, &params, NULL, this);
	m_can_kill_enemy = m_can_kill_enemy || params.m_can_kill_enemy;
	m_pick_distance = _max(m_pick_distance, params.m_pick_distance);
}

// a man of his squad, or somebody else whom the squad has seen and who is no enemy : a neutral man, the actor
template <typename _predicate>
static bool has_friend(const CAI_Stalker &stalker, const _predicate &predicate)
{
	for (const CMemberOrder *order : stalker.agent_manager().member().members()) {
		const CAI_Stalker	&member = order->object();
		if ((&member != &stalker) && member.g_Alive() && predicate(member))
			return			(true);
	}

	for (const MemorySpace::CVisibleObject &object : stalker.memory().visual().objects()) {
		const CEntityAlive	*entity = smart_cast<const CEntityAlive*>(object.m_object);
		// the relation costs more than all the rest
		if (entity && (entity != &stalker) && entity->g_Alive() && predicate(*entity) && !stalker.is_relation_enemy(entity))
			return			(true);
	}

	return					(false);
}

Fvector get_velocity(const CEntityAlive &entity)
{
	Fvector					result = Fvector().set(0.f, 0.f, 0.f);
	CCharacterPhysicsSupport	*physics_support = const_cast<CEntityAlive&>(entity).character_physics_support();
	if (physics_support && physics_support->movement()->CharacterExist())
		physics_support->movement()->GetCharacterVelocity(result);
	return					(result);
}

// where he is and where he will be in the next seconds : a stalker goes along his path, the others go on as they move now
template <typename _predicate>
static bool has_position(const CEntityAlive &entity, float time, const _predicate &predicate)
{
	static const float		step = 1.f;
	static const float		run_speed = 4.f;		// of a stalker, he may walk now and run a moment later
	static const float		max_lead_time = 2.f;	// nobody knows where the others go

	Fvector					position = entity.Position();
	if (predicate(position))
		return				(true);

	if (fis_zero(time))
		return				(false);

	xr_vector<Fvector>		way;
	Fvector const			velocity = get_velocity(entity);
	float					distance = velocity.magnitude()*_min(time, max_lead_time);
	if (const CAI_Stalker *stalker = smart_cast<const CAI_Stalker*>(&entity)) {
		const CStalkerMovementManager	&movement = stalker->movement();
		if (movement.actual() && !movement.path_completed() && !movement.path().empty())
			for (u32 i = movement.detail().curr_travel_point_index() + 1; i < movement.path().size(); ++i)
				way.push_back(movement.path()[i].position);
		way.push_back		(stalker->target_cover().position());
		distance = run_speed*time;
	}
	else
		way.push_back		(Fvector().mad(position, velocity, max_lead_time));

	for (const Fvector &next : way) {
		Fvector				direction = Fvector().sub(next, position);
		float				left = direction.magnitude();
		if (fis_zero(left))
			continue;

		for (direction.div(left); (left > 0.f) && (distance > 0.f); ) {
			float const		move = _min(_min(left, distance), step);
			position.mad	(direction, move);
			left -= move;
			distance -= move;
			if (predicate(position))
				return		(true);
		}
	}
	return					(false);
}

// is there a friend in the way of a bullet, or so near to it that he may be hit
bool CAI_Stalker::can_kill_member(const Fvector &position, const Fvector &direction, float distance) const
{
	static const float		body_height = 1.8f;		// the one who sits may stand up at any moment
	static const float		body_radius = .35f;
	static const float		safe_distance = .2f;	// from the body to the bullet
	static const float		lead_time = .5f;		// he runs and will be in the way so soon, seconds

	CWeapon					*weapon = smart_cast<CWeapon*>(inventory().ActiveItem());
	float const				dispersion = weapon ? weapon->GetFireDispersion(true) : 0.f;
	Fvector const			forward = Fvector().set(direction.x, 0.f, direction.z);
	Fvector const			right = Fvector().set(direction.z, 0.f, -direction.x).normalize_safe();

	return					(has_friend(*this, [&](const CEntityAlive &entity) {
		Fvector				offset = Fvector().sub(entity.Position(), position);

		// the moment when he is the nearest to the line
		Fvector const		velocity = get_velocity(entity);
		float const			side_speed = velocity.dotproduct(right);
		if (!fis_zero(side_speed))
			offset.mad		(velocity, clampr(-offset.dotproduct(right)/side_speed, 0.f, lead_time));

		float const			range = offset.dotproduct(forward)/_max(forward.square_magnitude(), EPS_L);
		if ((range < 0.f) || (range > distance))
			return			(false);

		// the one who lies does not get up
		const CAI_Stalker	*stalker = smart_cast<const CAI_Stalker*>(&entity);
		float const			height = stalker && stalker->wounded() ? entity.BoundingBox().max.y : body_height;
		float const			line_height = range*direction.y - offset.y;		// over his feet
		float const			height_gap = _max(_max(line_height - height, -line_height), 0.f);
		float const			side_gap = _max(_abs(offset.dotproduct(right)) - body_radius, 0.f);
		return				(_sqr(side_gap) + _sqr(height_gap) < _sqr(safe_distance + range*tanf(dispersion)));
	}));
}

// would a friend be in the way if he stood there
bool CAI_Stalker::can_kill_member_from(const Fvector &position, const Fvector &enemy_position) const
{
	static const float		barrel_height = 1.5f, chest_height = 1.2f;

	Fvector const			barrel = Fvector().set(position.x, position.y + barrel_height, position.z);
	Fvector const			direction = Fvector().set(enemy_position.x, enemy_position.y + chest_height, enemy_position.z).sub(barrel);
	return					(can_kill_member(barrel, Fvector(direction).normalize_safe(), direction.magnitude()));
}

// is there a friend near the place, or will he come there in the next seconds; a wall between them saves him
bool CAI_Stalker::can_kill_member(const Fvector &position, float radius, float time) const
{
	static const float		burst_height = .5f;
	static const float		heights[] = { .9f, 1.6f };	// of the chest and of the head
	static const float		min_shoot_factor = .1f;

	Fvector const			burst = Fvector().set(position.x, position.y + burst_height, position.z);
	return					(has_friend(*this, [&](const CEntityAlive &entity) {
		return				(has_position(entity, time, [&](const Fvector &place) {
			return			((place.distance_to_sqr(position) < _sqr(radius)) && std::any_of(std::begin(heights), std::end(heights), [&](float height) {
				return		(smart_cover::shoot_factor(burst, Fvector().set(place.x, place.y + height, place.z), const_cast<CAI_Stalker*>(this)) >= min_shoot_factor);
			}));
		}));
	}));
}

// The same for a grenade or a barrel that bursts there in so many seconds, he himself too. The experienced leave a margin and think of those who run,
// a novice only sees who is there now
bool CAI_Stalker::can_kill_member_by_grenade(const Fvector &position, float radius, float time) const
{
	static const float		margin = 2.5f;			// of the most experienced

	float const				full_radius = radius + rank_cover()*margin;
	return					((Position().distance_to_sqr(position) < _sqr(full_radius)) || can_kill_member(position, full_radius, thinks_of_covers() ? time : 0.f));
}

void CAI_Stalker::can_kill_entity_from(const Fvector &position, Fvector direction, float distance)
{
	m_pick_distance = 0.f;
	rq_storage.r_clear();
	can_kill_entity(position, direction, distance, rq_storage);

	// nobody is hit behind a wall or behind the enemy
	const CEntityAlive		*enemy = memory().enemy().selected();
	m_can_kill_member = can_kill_member(position, direction, enemy ? _min(m_pick_distance, position.distance_to(enemy->Position())) : m_pick_distance);
	if (m_can_kill_member && m_can_kill_enemy)
		return;

	float					yaw, pitch, safety_fire_angle = 1.f*PI_DIV_8*.5f;
	direction.getHP(yaw, pitch);


	direction.setHP(yaw, pitch - safety_fire_angle);
	can_kill_entity(position, direction, distance, rq_storage);
	if (m_can_kill_member && m_can_kill_enemy)
		return;

	direction.setHP(yaw, pitch + safety_fire_angle);
	can_kill_entity(position, direction, distance, rq_storage);
	if (m_can_kill_member)
		return;

	bool can_kill_enemy = m_can_kill_enemy;

	direction.setHP(yaw - safety_fire_angle, pitch);
	can_kill_entity(position, direction, distance, rq_storage);
	m_can_kill_enemy = can_kill_enemy;
	if (m_can_kill_member)
		return;

	direction.setHP(yaw + safety_fire_angle, pitch);
	can_kill_entity(position, direction, distance, rq_storage);
	m_can_kill_enemy = can_kill_enemy;
}

IC	float CAI_Stalker::start_pick_distance() const
{
	float					result = 50.f;
	if (!memory().enemy().selected())
		return				(result);

	return					(
		_max(
		result,
		memory().enemy().selected()->Position().distance_to(Position()) + 1.f
		)
		);
}

float CAI_Stalker::pick_distance()
{
	if (!inventory().ActiveItem())
		return				(start_pick_distance());

	update_can_kill_info();
	return					(m_pick_distance);
}

void CAI_Stalker::update_can_kill_info()
{
	if (m_pick_frame_id == Device.dwFrame)
		return;

	m_pick_frame_id = Device.dwFrame;
	bool const				could_kill_member = m_can_kill_member;
	m_can_kill_member = false;
	m_can_kill_enemy = false;

	Fvector					position, direction;
	VERIFY(inventory().ActiveItem());
	g_fireParams(0, position, direction);
	can_kill_entity_from(position, direction, start_pick_distance());

	if (!could_kill_member || !m_can_kill_member)
		m_can_kill_member_time = Device.dwTimeGlobal;
}

bool CAI_Stalker::undetected_anomaly()
{
	return					(inside_anomaly() || brain().CStalkerPlanner::m_storage.property(StalkerDecisionSpace::eWorldPropertyAnomaly));
}

bool CAI_Stalker::inside_anomaly()
{
	xr_vector<CObject*>::const_iterator	I = feel_touch.begin();
	xr_vector<CObject*>::const_iterator	E = feel_touch.end();
	for (; I != E; ++I) {
		CCustomZone			*zone = smart_cast<CCustomZone*>(*I);
		if (zone && (zone->restrictor_type() != RestrictionSpace::eRestrictorTypeNone)) {
			if (smart_cast<CRadioactiveZone*>(zone))
				continue;

			return			(true);
		}
	}
	return					(false);
}

bool CAI_Stalker::zoom_state() const
{
	if (!inventory().ActiveItem())
		return				(false);

	if ((movement().movement_type() != eMovementTypeStand) && (movement().body_state() != eBodyStateCrouch) && !movement().path_completed())
		return				(false);

	switch (CObjectHandler::planner().current_action_state_id()) {
	case ObjectHandlerSpace::eWorldOperatorAim1:
	case ObjectHandlerSpace::eWorldOperatorAim2:
	case ObjectHandlerSpace::eWorldOperatorAimingReady1:
	case ObjectHandlerSpace::eWorldOperatorAimingReady2:
	case ObjectHandlerSpace::eWorldOperatorQueueWait1:
	case ObjectHandlerSpace::eWorldOperatorQueueWait2:
	case ObjectHandlerSpace::eWorldOperatorFire1:
		// we need this 2 operators to prevent fov/range switching
	case ObjectHandlerSpace::eWorldOperatorReload1:
	case ObjectHandlerSpace::eWorldOperatorReload2:
	case ObjectHandlerSpace::eWorldOperatorForceReload1:
	case ObjectHandlerSpace::eWorldOperatorForceReload2:
		return			(true);
	}

	return					(false);
}

void CAI_Stalker::update_range_fov(float &new_range, float &new_fov, float start_range, float start_fov)
{
	float					range = start_range, fov = start_fov;

	if (zoom_state())
		inventory().ActiveItem()->modify_holder_params(range, fov);

	VERIFY2(start_fov < 180.f, make_string("[%s] %f", cName().c_str(), start_fov));
	VERIFY2(fov < 180.f, make_string("fix addon multiplier for weapon or scope %s (fov=%f)", inventory().ActiveItem()->object().cName().c_str(), fov));

	return					(inherited::update_range_fov(new_range, new_fov, range, fov));
}

static bool smoke_between(const Fvector &from, const Fvector &to)
{
	return					(g_pGamePersistent->Environment().eff_Wind->GetClear(from, to) < SMOKE_CLEAR_FACTOR);
}

bool CAI_Stalker::fire_make_sense()
{
	// if we do not have an enemy
	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy)
		return				(false);

	// a beast at his throat is nearer than a wall may be
	if (inventory().ActiveItem() && can_kill_enemy())
		return				(true);

	if ((pick_distance() + PRECISE_DISTANCE) < Position().distance_to(enemy->Position()))
		return				(false);

	if (_abs(Position().y - enemy->Position().y) > FLOOR_DISTANCE)
		return				(false);

	if (pick_distance() < NEAR_DISTANCE)
		return				(false);

	if (memory().visual().visible_right_now(enemy))
		return				(true);

	u32						last_time_seen = memory().visual().visible_object_time_last_seen(enemy);
	if (last_time_seen == u32(-1))
		return				(false);

	if (Device.dwTimeGlobal > last_time_seen + FIRE_MAKE_SENSE_INTERVAL)
		return				(false);

	// into smoke he fires at random for a while, and then only shows where he is
	if (smoke_between(eye_matrix.c, memory().memory(enemy).m_object_params.m_position) && (Device.dwTimeGlobal > last_time_seen + iFloor(rank_delay()*float(SMOKE_FIRE_INTERVAL))))
		return				(false);

	// the one who covers his comrades or goes back keeps the head of the enemy down, whatever he hides behind
	const CAgentPlanManager	&plan = agent_manager().plan();
	// a novice goes on firing at where he has lost him, the experienced keeps his rounds, and who has not seen him himself has nothing to fire at
	if (!plan.covers(this) && !plan.withdraws(this) && (Device.dwTimeGlobal > memory().own_seen_time(enemy) + iFloor(_sqr(rank_delay())*float(FIRE_MAKE_SENSE_INTERVAL))))
		return				(false);

	if (!plan.covers(this) && !plan.withdraws(this) && (Device.dwTimeGlobal > last_time_seen + WALL_FIRE_INTERVAL)) {
		// an experienced one knows what can be shot through
		float const			factor = smart_cover::shoot_factor(eye_matrix.c, memory().memory(enemy).m_object_params.m_position, this);
		bool const			stops = factor < (rank_delay() < 1.f ? PIERCED_SHOOT_FACTOR : 1.f);
		float const			dark = 1.f - memory().visual().object_visibility(enemy);
		if (stops && (Device.dwTimeGlobal > last_time_seen + WALL_FIRE_INTERVAL + u32(dark*float(DARK_WALL_FIRE_INTERVAL - WALL_FIRE_INTERVAL))))
			return			(false);
	}

	// if we do not have a weapon
	if (!best_weapon())
		return				(false);

	// if we do not have automatic weapon
	switch (best_weapon()->object().ef_weapon_type()) {
	case 6:
	case 7:
	case 8:
	case 10:
		break;
	default:
		return			(false);
	}

	return					(true);
}

// he walks back or aside, not at the enemy
bool CAI_Stalker::steps_back() const
{
	static const float		max_distance = 50.f;

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy || (movement().movement_type() != eMovementTypeWalk))
		return				(false);

	Fvector const			to_enemy = Fvector().sub(enemy->Position(), Position());
	float const				distance = to_enemy.magnitude();
	return					((distance < max_distance) && (movement().detail().direction().dotproduct(to_enemy) < .5f*distance));
}

// the weapon goes to the hip at once, but it does not jump to the eye and back while he starts and stops, the experienced raises it sooner
bool CAI_Stalker::hip_fire_mode() const
{
	static const u32		hold_time = 700;			// of a man of the middle rank

	return					(memory().enemy().selected() && m_hip_fire_time && (Device.dwTimeGlobal < m_hip_fire_time + iFloor(rank_delay()*hold_time)));
}

// he has no time to aim : he runs, steps back or aside, or the enemy is too near. Or he has no strength to hold it at his shoulder
void CAI_Stalker::update_hip_fire_mode()
{
	static const float		max_distance = 6.f;

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy)
		return;

	bool const				runs = !movement().path_completed() && (movement().movement_type() == eMovementTypeRun);
	if (runs || steps_back() || (memory().visual().visible_now(enemy) && (hardly_stands() || (Position().distance_to_sqr(enemy->Position()) < _sqr(max_distance)))))
		m_hip_fire_time		= Device.dwTimeGlobal;
}

// what he carries, whatever he holds at the moment
static bool has_rifle(const CAI_Stalker &stalker, u32 type)
{
	const CWeapon			*weapon = smart_cast<const CWeapon*>(stalker.inventory().ItemFromSlot(RIFLE_SLOT));
	return					(weapon && (weapon->ef_weapon_type() == type));
}

bool CAI_Stalker::sniper() const
{
	const CWeapon			*weapon = smart_cast<const CWeapon*>(inventory().ItemFromSlot(RIFLE_SLOT));
	return					(weapon && (&range_style_of(*weapon) == &s_sniper_range));
}

bool CAI_Stalker::machine_gunner() const
{
	return					(has_rifle(*this, machine_gun_type));
}

// the one who has nothing but a launcher for a main weapon : he keeps behind the others while there are grenades for it
bool CAI_Stalker::grenadier() const
{
	return					(has_rifle(*this, launcher_type) && smart_cast<const CWeapon*>(inventory().ItemFromSlot(RIFLE_SLOT))->GetSuitableAmmoTotal());
}

// while he holds it : the one who has a rifle too fights from afar as the others do
bool CAI_Stalker::shotgunner() const
{
	return					(has_rifle(*this, shotgun_type));
}

// a novice fires as soon as it may do some harm, a master when one shot is enough. A beast is faster than he
float CAI_Stalker::shot_distance() const
{
	static const float		factor = .9f;				// of a man of the middle rank
	static const float		monster_factor = 1.2f;

	const CWeaponShotgun	*weapon = smart_cast<const CWeaponShotgun*>(inventory().ItemFromSlot(RIFLE_SLOT));
	if (!weapon)
		return				(flt_max);

	const CEntityAlive		*enemy = memory().enemy().selected();
	return					((enemy && !enemy->human_being() ? monster_factor : factor*rank_delay())*weapon->GetReach());
}

// he looks somewhere else, loads his weapon, is held down by bullets or stunned
bool CAI_Stalker::enemy_distracted() const
{
	static const float		look_angle = PI_DIV_3;

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy)
		return				(false);

	if (enemy->stunned() || enemy->blinded() || agent_manager().plan().enemy_held_down())
		return				(true);

	// he is not seen while he comes through the smoke
	if (smoke_between(eye_matrix.c, enemy->Position()))
		return				(true);

	const CInventoryOwner	*owner = smart_cast<const CInventoryOwner*>(enemy);
	const CWeapon			*weapon = owner ? smart_cast<const CWeapon*>(owner->inventory().ActiveItem()) : 0;
	if (weapon && (weapon->GetState() == CWeapon::eReload))
		return				(true);

	float					yaw, pitch, enemy_yaw;
	Fvector().sub(Position(), enemy->Position()).getHP(yaw, pitch);
	Fvector(enemy->Direction()).getHP(enemy_yaw, pitch);
	return					(angle_difference(yaw, enemy_yaw) > look_angle);
}

// A sniper who has been aiming since then fires when the enemy stands still, or when he can wait no longer : the less experienced, the sooner.
// A machine gun is fired on the move only in need, a shotgun from afar only for comrades, for his life or by a novice, and seldom
bool CAI_Stalker::good_shot(u32 start_time) const
{
	static const float		max_speed = 1.f;			// of the enemy
	static const float		min_aim_time = 700.f;		// of a man of the middle rank
	static const float		max_wait_time = 6000.f;		// of the most experienced
	static const float		far_shot_interval = 4.f;	// seconds, of a man of the middle rank
	static const float		max_far_factor = 1.4f;		// of his distance, farther it is only noise

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (enemy && too_far_to_kill_enemy(enemy->Position())) {
		if (Position().distance_to(enemy->Position()) > max_far_factor*shot_distance())
			return			(false);

		const CAgentPlanManager	&plan = agent_manager().plan();
		bool const			needed = plan.covers(this) || plan.need_covering_fire() || (hit_lately() && enemies_see_me()) || (enemy->human_being() && !thinks_of_covers());
		return				(needed && (Device.fTimeGlobal > smart_cast<const CWeapon*>(best_weapon())->m_fPredBulletTime + rank_delay()*far_shot_interval));
	}

	if (!enemy || !enemy->human_being() || (!sniper() && !machine_gunner()) || (best_weapon() != inventory().ItemFromSlot(RIFLE_SLOT)))
		return				(true);

	if (machine_gunner())
		return				((movement().movement_type() == eMovementTypeStand) || enemy_near());

	if (!memory().visual().visible_now(enemy) || (movement().movement_type() != eMovementTypeStand) || (Device.dwTimeGlobal < start_time + iFloor(rank_delay()*min_aim_time)))
		return				(false);

	return					(enemies_see_me() || (get_velocity(*enemy).magnitude() < max_speed) || (Device.dwTimeGlobal >= start_time + iFloor(rank_cover()*max_wait_time)));
}

// he does not go to look for the enemy whom he has lost, another place may be better to see him from
bool CAI_Stalker::waits_for_enemy() const
{
	static const u32		max_wait_time = 90000;

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (enemy && lies_in_wait())
		return				(true);

	if (!enemy || !enemy->human_being() || (!sniper() && !grenadier()))
		return				(false);

	u32 const				last_time_seen = memory().visual().visible_object_time_last_seen(enemy);
	return					((last_time_seen != u32(-1)) && (Device.dwTimeGlobal < last_time_seen + max_wait_time));
}

// The light of a torch on him and on the wall before him tells for certain that somebody is behind him, wherever he looks. Not in the light of the day
void CAI_Stalker::notice_torch()
{
	static const float		max_distance = 20.f;
	static const float		cone_cos = .87f;				// 30 degrees from the middle of the light
	static const float		max_luminocity = .5f;			// of the full one, that comes from the sky to where he stands
	static const float		min_part = .3f;					// of the light that gets to him
	static const float		reaction_time = 500.f;			// of a man of the middle rank

	if (!g_actor || !g_actor->g_Alive() || !is_relation_enemy(g_actor) || memory().visual().visible_now(g_actor) || wounded()) {
		m_torch_light_time	= 0;
		return;
	}

	bool					shines = false;
	for (CAttachableItem *item : g_actor->attached_objects()) {
		CTorch const* const	torch = smart_cast<CTorch*>(item);
		shines				= shines || (torch && torch->torch_active());
	}

	Fvector					chest, eyes = g_actor->Position();
	Center					(chest);
	eyes.y					+= g_actor->CameraHeight();
	Fvector const			way = Fvector().sub(chest, eyes);
	float const				distance = way.magnitude();
	if (!shines || (distance > max_distance) || (way.dotproduct(g_actor->cam_Active()->vDirection) < cone_cos*distance) ||
		(smart_cover::sky_luminocity(chest, this) > max_luminocity*memory().visual().current_state().m_full_luminocity) || (smart_cover::shoot_factor(eyes, chest, this) < min_part)) {
		m_torch_light_time	= 0;
		return;
	}

	if (!m_torch_light_time)
		m_torch_light_time	= Device.dwTimeGlobal;
	if (Device.dwTimeGlobal < m_torch_light_time + iFloor(rank_delay()*reaction_time))
		return;

	Msg("PROBE_TORCH %d rank %d notices the torch %.1f m behind him, after %d ms, has an enemy %d", ID(), Rank(), distance, Device.dwTimeGlobal - m_torch_light_time, memory().enemy().selected() != 0); // PROBE
	m_torch_light_time		= 0;
	memory().make_object_visible_somewhen(g_actor);
}

bool CAI_Stalker::lies_in_wait() const
{
	return					(Device.dwTimeGlobal < m_ambush_end_time);
}

bool CAI_Stalker::springs_ambush() const
{
	return					(Device.dwTimeGlobal < m_spring_end_time);
}

// The enemy has got lost and does not know where he is : he stays behind his wall, neither looks out nor fires nor cries, listens, and lets the other one come near
// or go past him. The more experienced he is, the longer he bears it and the nearer he lets him come, a novice fires too soon. In a squad the others drive the enemy to him
void CAI_Stalker::update_ambush()
{
	static const u32		lost_time = 2500, heard_time = 1000;
	static const u32		pause_time = 20000;				// from one time to the other
	static const u32		spring_time = 2500;
	static const u32		min_time = 8000, max_time = 60000;
	static const float		max_enemy_distance = 35.f;
	static const float		near_distance = 5.f, novice_distance = 20.f;
	static const float		back_distance = 15.f, back_cos = .3f;	// he has gone past and shows his back
	static const u32		men_for_one = 3;				// so many fight where one of them may hide

	float const				skill = 2.f*rank_cover() - 1.f;
	const CEntityAlive		*enemy = memory().enemy().selected();
	MemorySpace::CMemoryInfo const	known = enemy ? memory().memory(enemy) : MemorySpace::CMemoryInfo();
	float const				distance = known.m_object ? Position().distance_to(known.m_object_params.m_position) : flt_max;

	if (!lies_in_wait()) {
		// nobody has come, the next time he waits somewhere else
		if (m_ambush_end_time) {
			Msg("PROBE_AMBUSH %d rank %d has waited in vain", ID(), Rank()); // PROBE
			m_ambush_end_time	= 0;
			m_ambush_time	= Device.dwTimeGlobal + pause_time;
			best_cover_invalidate();
			return;
		}

		bool const			hidden = combat_action(StalkerDecisionSpace::eWorldOperatorInSmartCover) || combat_action(StalkerDecisionSpace::eWorldOperatorHoldPosition);
		if ((Device.dwTimeGlobal < m_ambush_time) || !hidden || !known.m_object || !enemy->human_being() || (distance > max_enemy_distance))
			return;

		if (sniper() || grenadier() || machine_gunner() || under_fire() || enemies_see_me())
			return;

		u32 const			last_time_seen = memory().visual().visible_object_time_last_seen(enemy);
		if ((last_time_seen == u32(-1)) || (Device.dwTimeGlobal < last_time_seen + lost_time))
			return;

		m_ambush_time		= Device.dwTimeGlobal + pause_time;
		CAgentMemberManager::MEMBER_STORAGE const	&members = agent_manager().member().combat_members();
		u32 const			count = u32(std::count_if(members.begin(), members.end(), [](const CMemberOrder *order) { return (order->object().lies_in_wait()); }));
		if ((members.size() > 1) && ((count + 1)*men_for_one > members.size()))
			return;

		if (::Random.randF() > .2f + .6f*skill)
			return;

		m_ambush_end_time	= Device.dwTimeGlobal + min_time + iFloor(skill*::Random.randF(.6f, 1.f)*float(max_time - min_time));
		m_ambush_distance	= (near_distance + (1.f - skill)*(novice_distance - near_distance))*::Random.randF(.8f, 1.3f);
		Msg("PROBE_AMBUSH %d rank %d lies in wait for %.1f s at most, lets him come to %.1f m, enemy %.1f m off, pose %d, %d of them fight", ID(), Rank(), float(m_ambush_end_time - Device.dwTimeGlobal)/1000.f, m_ambush_distance, distance, combat_action(StalkerDecisionSpace::eWorldOperatorInSmartCover) != 0, members.size()); // PROBE
		return;
	}

	bool const				sees = enemy && memory().visual().visible_now(enemy);
	bool const				hears = known.m_sound_info && (Device.dwTimeGlobal < known.m_level_time + heard_time);
	bool const				shows_back = sees && (distance < back_distance) && (enemy->Direction().dotproduct(Fvector().sub(Position(), enemy->Position()).normalize_safe()) < -back_cos);
	bool const				springs = shows_back || ((sees || hears) && (distance < m_ambush_distance));
	if (!springs && enemy && !hit_lately() && !enemies_see_me())
		return;

	Msg("PROBE_AMBUSH %d rank %d %s, enemy %.1f m off, sees %d hears %d back %d", ID(), Rank(), springs ? "springs" : "is found", distance, sees, hears, shows_back); // PROBE
	m_ambush_end_time		= 0;
	m_ambush_time			= Device.dwTimeGlobal + pause_time;
	if (springs)
		m_spring_end_time	= Device.dwTimeGlobal + spring_time;
}

bool CAI_Stalker::experienced_sniper() const
{
	static int const		min_rank = READ_IF_EXISTS(pSettings, r_s32, "ranks_properties", "experienced_sniper_rank", 600);
	return					(sniper() && (Rank() >= min_rank));
}

// the experienced goes away when he is discovered, the others count their shots, and a novice does not think of it for a long time
bool CAI_Stalker::should_change_place() const
{
	// no arc goes from here
	if (grenadier())
		return				(launch_failed());

	if (!sniper())
		return				(should_dash());

	if (experienced_sniper()) {
		const CEntityAlive	*enemy = memory().enemy().selected();
		bool const			enemy_comes = enemy && memory().visual().visible_now(enemy) && keeps_away(enemy->Position());
		// from a new place he fires at least once
		return				(enemy_comes || (m_shot_count && (enemies_see_me() || !undiscovered())));
	}

	u32 const				max_shot_count = 2 + ID() % 2;
	return					(float(m_shot_count)*rank_cover() >= float(max_shot_count));
}

// The enemy knows this place by now, or nobody is to be seen from it : he runs to another one, see find_best_smart_cover. A master stays nowhere for long
bool CAI_Stalker::should_dash() const
{
	static const float		max_stay_time = 12000.f;	// of a man of the middle rank

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!m_best_cover || !enemy || !enemy->human_being() || machine_gunner() || limps() || outmatched() || avoids_enemy() || suppressed() || lies_in_wait())
		return				(false);

	const CAgentPlanManager	&plan = agent_manager().plan();
	switch (plan.current_plan()) {
	case CAgentPlanManager::ePlanNone:
	case CAgentPlanManager::ePlanPress:
	case CAgentPlanManager::ePlanPincer:
	case CAgentPlanManager::ePlanAttack:
	case CAgentPlanManager::ePlanStrike:
		return				(!plan.covers(this) && (Device.dwTimeGlobal > m_left_cover_time + iFloor(rank_delay()*max_stay_time)));
	default:
		return				(false);
	}
}

// the actor does not know where the experienced sniper is
bool CAI_Stalker::undiscovered() const
{
	static const u32		known_time = 8000;
	return					(experienced_sniper() && (!m_discovery_time || (Device.dwTimeGlobal > m_discovery_time + known_time)));
}

// the actor discovers him when he looks closely at him, when he fires at him or near him, or when he comes up; a shot helps to find him
void CAI_Stalker::update_discovery()
{
	static const float		near_distance = 10.f;
	static const float		forget_time = 10.f;			// seconds
	static const float		shot_time = 1.f, shot_factor = 3.f;

	if (!experienced_sniper() || !g_actor || !g_actor->g_Alive())
		return;

	const CWeapon			*weapon = smart_cast<const CWeapon*>(inventory().ActiveItem());
	bool const				flash = weapon && !weapon->IsSilencerAttached() && (Device.fTimeGlobal < weapon->m_fPredBulletTime + shot_time);
	float const				attention = g_actor->memory().attention(*this)*(flash ? shot_factor : 1.f);
	bool const				near_actor = (attention > 0.f) && (Position().distance_to_sqr(g_actor->Position()) < _sqr(near_distance));
	bool const				fired_at = hit_lately() || !fis_zero(suppression());
	m_discovery				= clampr(m_discovery + m_fTimeUpdateDelta*(attention > 0.f ? attention : -1.f/forget_time), 0.f, 1.f);
	if ((m_discovery < 1.f) && !near_actor && !fired_at)
		return;

	if (undiscovered()) Msg("PROBE_DISCOVERED %d %.1f m off, sure %.2f, near %d fired at %d", ID(), Position().distance_to(g_actor->Position()), m_discovery, near_actor, fired_at); // PROBE
	m_discovery_time		= Device.dwTimeGlobal;
}

typedef CActionPlannerActionScript<CAI_Stalker>	combat_planner_type;

static combat_planner_type *get_combat_planner(const CAI_Stalker &stalker)
{
	if (!stalker.brain().initialized() || (stalker.brain().current_action_id() != StalkerDecisionSpace::eWorldOperatorCombatPlanner))
		return				(0);

	combat_planner_type		*planner = smart_cast<combat_planner_type*>(&stalker.brain().current_action());
	VERIFY(planner);
	return					(planner->initialized() ? planner : 0);
}

u32 CAI_Stalker::combat_action_id() const
{
	combat_planner_type		*planner = get_combat_planner(*this);
	return					(planner ? planner->current_action_id() : u32(-1));
}

// 0 if he does something else now
const CStalkerActionBase *CAI_Stalker::combat_action(u32 action_id) const
{
	if (combat_action_id() != action_id)
		return				(0);

	return					(smart_cast<const CStalkerActionBase*>(&get_combat_planner(*this)->current_action()));
}

// 0 if he does not fight from a pose now
const CStalkerCombatActionSmartCover *CAI_Stalker::smart_cover_action() const
{
	return					(smart_cast<const CStalkerCombatActionSmartCover*>(combat_action(StalkerDecisionSpace::eWorldOperatorInSmartCover)));
}

// of a smart cover, at this very moment
bool CAI_Stalker::looked_out() const
{
	const CStalkerCombatActionSmartCover	*action = smart_cover_action();
	return					(action && action->looked_out());
}

bool CAI_Stalker::can_give_sign() const
{
	if (!g_Alive() || wounded() || hardly_stands() || stunned() || launches() || under_fire() || enemies_see_me())
		return				(false);

	const CStalkerCombatActionSmartCover	*action = smart_cover_action();
	if (action ? !action->can_give_sign() : !!animation().global_selector())
		return				(false);

	const CWeapon			*weapon = smart_cast<const CWeapon*>(inventory().ActiveItem());
	return					(weapon && (weapon->GetState() == CWeapon::eIdle) && (movement().movement_type() == eMovementTypeStand));
}

// the enemy is before him and his hands reach him
bool CAI_Stalker::enemy_reached(const CEntityAlive &enemy) const
{
	static const float		max_height = 1.f;

	const CActor			*actor = smart_cast<const CActor*>(&enemy);
	if (actor && const_cast<CActor*>(actor)->Holder())
		return				(false);

	Fvector const			direction = Fvector().sub(enemy.Position(), Position());
	if ((_abs(direction.y) > max_height) || (_sqr(direction.x) + _sqr(direction.z) > _sqr(m_melee_distance)))
		return				(false);

	float					yaw, pitch;
	direction.getHP(yaw, pitch);
	if (angle_difference(movement().m_body.current.yaw, -yaw) >= PI_DIV_3)
		return				(false);

	// he may see a head over a crate, but his hands do not go through it
	Fvector					center, enemy_center;
	Center					(center);
	enemy.Center			(enemy_center);
	return					(smart_cover::shoot_factor(center, enemy_center, const_cast<CAI_Stalker*>(this)) >= 1.f);
}

// what he fires with, or what he has fired with till it was empty
CWeapon *CAI_Stalker::melee_weapon() const
{
	CInventoryItem			*items[] = { best_weapon(), inventory().ItemFromSlot(RIFLE_SLOT), inventory().ItemFromSlot(PISTOL_SLOT) };
	for (CInventoryItem *item : items)
		if (CWeapon *weapon = smart_cast<CWeapon*>(item))
			return			(weapon);

	return					(0);
}

// of the animations, 0 - his hands are free
u32 CAI_Stalker::melee_slot() const
{
	CInventoryItem			*item = inventory().ActiveItem();
	if (!item)
		return				(0);

	CWeapon					*weapon = smart_cast<CWeapon*>(item);
	if (!weapon)
		return				(u32(-1));

	return					(weapon_strapped(weapon) ? 0 : weapon->animation_slot());
}

// the knife, grenades and bolts have none
MotionID CAI_Stalker::melee_animation(EMeleeAnimation animation, u32 slot) const
{
	static LPCSTR const		names[] = { "norm_facer_%d_0", "norm_facer_%d_1", "free_facer_%d" };

	// the others of this kind are blows with a butt, these two push with the left hand and keep the weapon at the shoulder
	if (animation == eMeleeAnimationShove)
		slot				= _min(slot, u32(1));

	string64				name;
	sprintf_s(name, names[animation], slot);
	return					(smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe(name));
}

MotionID CAI_Stalker::find_motion(const xr_vector<MotionID> &motions, float max_turn, const CObject *ignore_object)
{
	motion_room::request	wish;
	wish.m_object			= this;
	wish.m_ignore_object	= ignore_object;
	wish.m_position			= Position();
	wish.m_direction		= Fvector().setHP(-movement().m_body.current.yaw, 0.f);
	wish.m_max_turn			= max_turn;
	wish.m_min_time			= 0.f;
	std::copy_if			(motions.begin(), motions.end(), std::back_inserter(wish.m_motions), [](MotionID motion) { return motion.valid(); });
	if (wish.m_motions.empty())
		return				(MotionID());

	motion_room::place		place;
	motion_room::find_place	(wish, place);
	if (!place.m_direction.similar(wish.m_direction)) {
		sight().setup		(CSightAction(SightManager::eSightTypeDirection, place.m_direction, true));
		sight().turning_in_place(true);
	}
	return					(place.m_motion);
}

bool CAI_Stalker::can_start_melee()
{
	if (Device.dwTimeGlobal < m_last_melee_time + iFloor(rank_delay()*float(m_melee_interval)))
		return				(false);

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy || !enemy->g_Alive() || !enemy_reached(*enemy) || !memory().visual().visible_now(enemy))
		return				(false);

	// a shot is better than a blow while there is room for the barrel, and always against a beast
	if (ready_to_kill() && (!enemy->human_being() || (Position().distance_to_sqr(enemy->Position()) > _sqr(m_melee_pressed_distance))))
		return				(false);

	return					(melee_weapon() && melee_animation(eMeleeAnimationBlow, melee_slot()));
}

bool CAI_Stalker::should_attack_melee()
{
	static const float		max_run_distance = 15.f;
	static const u32		max_unseen_time = 5000;		// then he gives it up

	if (can_start_melee())
		return				(true);

	// there is nothing to fire with and nothing to pick up : if he is not frightened, he runs up to the enemy, but not a sniper
	if (sniper() || item_to_kill() || remember_item_to_kill() || remember_ammo() || !melee_weapon())
		return				(false);

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy || !enemy->g_Alive())
		return				(false);

	u32 const				last_time_seen = memory().visual().visible_object_time_last_seen(enemy);
	if ((last_time_seen == u32(-1)) || (Device.dwTimeGlobal > last_time_seen + max_unseen_time))
		return				(false);

	return					((Position().distance_to_sqr(memory().memory(enemy).m_object_params.m_position) < _sqr(max_run_distance)) && !panic());
}

// With a shotgun he runs out to an enemy who is near : a novice as soon as he can, the others when the enemy has no time for him, or when all attack
bool CAI_Stalker::should_attack_close()
{
	static const u32		known_time = 5000;			// so long ago somebody has seen or heard the enemy
	static const u32		search_interval = 500;
	static const float		max_distance = 16.f;		// of a man of the middle rank

	const CEntityAlive		*enemy = memory().enemy().selected();
	if ((Device.dwTimeGlobal < m_next_close_attack_time) || !enemy || !enemy->human_being() || !enemy->g_Alive() || !shotgunner() || !ready_to_kill())
		return				(false);

	const CWeapon			*weapon = smart_cast<const CWeapon*>(best_weapon());
	if (!weapon || (best_weapon() != inventory().ItemFromSlot(RIFLE_SLOT)) || (weapon->GetAmmoElapsed() < _min(weapon->GetAmmoMagSize(), 2)))
		return				(false);

	MemorySpace::CMemoryInfo	mem_object = memory().memory(enemy);
	if (!mem_object.m_object || (Device.dwTimeGlobal > mem_object.m_level_time + known_time) || limps() || hardly_stands() || hit_lately() || suppressed() || outmatched())
		return				(false);

	// he can fire from where he is
	Fvector const			&position = mem_object.m_object_params.m_position;
	bool const				visible = memory().visual().visible_now(enemy);
	if ((Position().distance_to(position) > rank_delay()*max_distance) || (visible && !too_far_to_kill_enemy(position)))
		return				(false);

	// the squad has its own time for that, and there may be too many of them
	const CAgentPlanManager	&plan = agent_manager().plan();
	bool const				reckless = !thinks_of_covers();
	bool const				all_attack = (plan.current_plan() == CAgentPlanManager::ePlanAttack) || (plan.current_plan() == CAgentPlanManager::ePlanStrike);
	if (!plan.can_attack() || !plan.can_advance() || (!reckless && !all_attack && (!enemy_distracted() || (fear_value() >= 1.f))))
		return				(false);

	if (find_close_cover(*enemy, 0.f))
		return				(true);

	m_next_close_attack_time = Device.dwTimeGlobal + search_interval;
	return					(false);
}

bool CAI_Stalker::attacks_close() const
{
	return					(!!combat_action(StalkerDecisionSpace::eWorldOperatorAttackClose));
}

// a novice fires till he has nothing to fire with
u32 CAI_Stalker::max_close_shot_count() const
{
	static const float		master_delay = .8f, experienced_delay = 1.1f;	// of a rank that is so quick

	return					(rank_delay() < master_delay ? 2 : (rank_delay() <= experienced_delay ? 3 : u32(-1)));
}

void CAI_Stalker::on_close_attack_completed()
{
	static const float		interval = 5000.f;			// of a man of the middle rank

	m_next_close_attack_time = Device.dwTimeGlobal + iFloor(rank_delay()*interval);
}

void CAI_Stalker::on_melee_completed()
{
	m_last_melee_time = Device.dwTimeGlobal;
}

// he loses his balance and steps back, but neither into a wall nor off the ai map
void CAI_Stalker::on_shove(const Fvector &direction, float impulse)
{
	static const float		distance = 1.f;		// about as far as the impulse carries him

	if (!g_Alive() || wounded())
		return;

	CPHMovementControl		*movement_control = character_physics_support()->movement();
	u32 const				vertex_id = ai().level_graph().check_position_in_direction(ai_location().level_vertex_id(), Position(), Fvector().mad(Position(), direction, distance));
	if (!movement_control->CharacterExist() || !ai().level_graph().valid_vertex_id(vertex_id) || !movement().restrictions().accessible(vertex_id))
		return;

	// on a path he would be put back at once
	movement().clear_path();
	movement_control->ApplyImpulse(direction, impulse);
}

// he staggers from a weak one, for a strong one see CStalkerCombatActionStunned
void CAI_Stalker::stun(float power, const Fvector &position)
{
	if (!g_Alive() || wounded() || invulnerable())
		return;

	power					*= rank_delay();
	if (m_boneHitProtection && !fis_zero(m_boneHitProtection->getBoneArmor(smart_cast<IKinematics*>(Visual())->LL_BoneID("bip01_head")), EPS))
		power				*= m_stun_armor_factor;

	bool const				already_critically_wounded = critically_wounded();
	inherited::stun(power, position);
	remember_blow(position);

	if (already_critically_wounded || should_kneel() || !critical_wound_external_conditions_suitable())
		return;

	m_critical_wound_type = ::Random.randI(2) ? critical_wound_type_head : critical_wound_type_torso;
	critical_wounded_state_start();
}

// it is worth while only for a long one, he needs time to stand up as well
bool CAI_Stalker::should_kneel() const
{
	return					(stunned(m_stun_kneel_time));
}

bool CAI_Stalker::should_grope() const
{
	static const u32		period = 7000, start_time = 1500;	// he begins in the first of these seconds, everybody has his own

	u32 const				time = Device.dwTimeGlobal + ID()*977;
	if ((time%period > start_time) || smart_cover_action() || seized() || wounded() || enemy_near())
		return				(false);

	CRandom					random(s32(u32(ID())*73856093 ^ (time/period)*19349663));
	return					((random.randF() < rank_fright()) && blinded());
}

bool CAI_Stalker::makes_use_of_smoke() const
{
	const CEntityAlive		*enemy = memory().enemy().selected();
	return					(enemy && enemy->human_being() && (rank_delay() < 1.f) && !limps() && !sniper() && !machine_gunner() && !outmatched() && blinded());
}

// he has not heard what it was, but he remembers where
void CAI_Stalker::remember_blow(const Fvector &position)
{
	if (!memory().enemy().selected())
		memory().danger().add(CDangerObject(0, position, Device.dwTimeGlobal, CDangerObject::eDangerTypeAttackSound, CDangerObject::eDangerPerceiveTypeSound));
}

// A beast at this position holds him and says so again and again, when it is silent he is free and only stunned, see CStalkerCombatActionStunned.
// false : he does not play the motion, he has just been seized or something else leads him
bool CAI_Stalker::seize(const Fvector &position, LPCSTR motion)
{
	static const u32		hold_time = 600;		// longer than from one update of a beast to another

	if (!g_Alive() || wounded())
		return				(false);

	bool const				obeys = seized() && (animation().global().animation() == m_seize_motion);
	if (!seized())
		remember_blow(position);

	inherited::stun(1.f, position);
	m_seize_position		= position;
	m_seize_motion			= smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe(motion);
	m_seize_end_time		= Device.dwTimeGlobal + hold_time;
	return					(obeys);
}

// it turns him round to itself
void CAI_Stalker::update_seize()
{
	static const float		turn_speed = 1.5f*PI;

	if (!seized())
		return;

	float					yaw, pitch;
	Fvector().sub(m_seize_position, Position()).getHP(yaw, pitch);
	movement().m_body.current.yaw	= angle_normalize(movement().m_body.current.yaw);
	angle_lerp(movement().m_body.current.yaw, angle_normalize(-yaw), turn_speed, client_update_fdelta());
	movement().m_body.target	= movement().m_body.current;
	movement().m_head.current	= movement().m_body.current;
	movement().m_head.target	= movement().m_body.current;
}

static const SLaunchStyle	s_barrel_launch = { 60.f, 2.2f, 400.f, 20000.f, 1, true };
static const SLaunchStyle	s_grenadier_launch = { 55.f, 2.5f, 350.f, 9000.f, 3, true };
static const SLaunchStyle	s_rocket_launch = { 90.f, 1.2f, 1000.f, 25000.f, 1, false };

const SLaunchStyle &CAI_Stalker::launch_style(const CWeapon &launcher)
{
	if (smart_cast<const CWeaponRPG7*>(&launcher))
		return				(s_rocket_launch);

	return					(launcher.ef_weapon_type() == launcher_type ? s_grenadier_launch : s_barrel_launch);
}

CWeapon *CAI_Stalker::grenade_launcher() const
{
	CWeaponMagazinedWGrenade	*rifle = smart_cast<CWeaponMagazinedWGrenade*>(inventory().ItemFromSlot(RIFLE_SLOT));
	if (rifle && rifle->IsGrenadeLauncherAttached() && rifle->GetGrenadeTotal())
		return				(rifle);

	for (CInventoryItem *item : inventory().m_all) {
		CWeapon				*weapon = smart_cast<CWeapon*>(item);
		if (weapon && (weapon->ef_weapon_type() == launcher_type) && weapon->GetSuitableAmmoTotal())
			return			(weapon);
	}

	return					(0);
}

// of the worst grenade that it may be loaded with
static float launch_radius(const CWeapon &launcher)
{
	LPCSTR const			section = *launcher.cNameSect();
	if (!CAI_Stalker::launch_style(launcher).m_arc)
		return				(CExplosive::GetDangerRadius(pSettings->r_string(section, "rocket_class")));

	LPCSTR const			grenades = pSettings->r_string(section, launcher.ef_weapon_type() == launcher_type ? "ammo_class" : "grenade_class");
	float					result = 0.f;
	string128				grenade;
	for (int i = 0, n = _GetItemCount(grenades); i < n; ++i)
		result				= _max(result, CExplosive::GetDangerRadius(pSettings->r_string(_GetItem(grenades, i, grenade), "fake_grenade_name")));
	return					(result);
}

float CAI_Stalker::launch_min_distance(const CWeapon &launcher)
{
	static const float		radius_factor = 3.f;

	return					(radius_factor*launch_radius(launcher));
}

static float launch_speed(const CWeapon &launcher)
{
	const CRocketLauncher	*rocket_launcher = dynamic_cast<const CRocketLauncher*>(&launcher);
	VERIFY(rocket_launcher);
	return					(rocket_launcher->launch_speed());
}

// as far as the grenade flies at 45 degrees
static float launch_max_distance(const CWeapon &launcher)
{
	const SLaunchStyle		&style = CAI_Stalker::launch_style(launcher);
	return					(style.m_arc ? _min(_sqr(launch_speed(launcher))/ph_world->Gravity(), style.m_max_distance) : style.m_max_distance);
}

// what every kind of a launcher is for
bool CAI_Stalker::worth_grenade(const CWeapon &launcher, const CEntityAlive &enemy, const Fvector &position) const
{
	static const float		group_radius = 6.f;
	static const u32		group_count = 2, monster_group_count = 3;
	static const float		strong_monster = 1.5f*.35f;	// as good as so many men, see get_monsters
	static const u32		hide_time = 3000;			// so long he has been behind the wall

	u32						count = 0;
	for (const CEntityAlive *other : memory().enemy().objects()) {
		MemorySpace::CMemoryInfo	mem_object = memory().memory(other);
		if (other->g_Alive() && mem_object.m_object && (mem_object.m_object_params.m_position.distance_to_sqr(position) < _sqr(group_radius)))
			++count;
	}

	bool const				human_being = enemy.human_being();
	if (count >= (human_being ? group_count : monster_group_count))
		return				(true);

	if (!human_being)
		return				(agent_manager().enemy().evaluate(&enemy, this) >= strong_monster);

	if (!launch_style(launcher).m_arc) {
		// a machine gunner in his nest, or there is nothing else to fire with
		const CAI_Stalker	*stalker = smart_cast<const CAI_Stalker*>(&enemy);
		return				((best_weapon() == &launcher) || (stalker && stalker->machine_gunner()));
	}

	if (launcher.ef_weapon_type() == launcher_type)
		return				(true);

	// a novice does not think of it for a long time
	if (!thinks_of_covers())
		return				(false);

	// the one who has a launcher begins
	const CAgentPlanManager	&plan = agent_manager().plan();
	if ((plan.current_plan() == CAgentPlanManager::ePlanAttack) || (plan.current_plan() == CAgentPlanManager::ePlanStrike))
		return				(true);

	u32 const				last_time_seen = memory().visual().visible_object_time_last_seen(&enemy);
	if ((last_time_seen != u32(-1)) && (Device.dwTimeGlobal < last_time_seen + hide_time))
		return				(false);

	// bullets do not help, or he will run right to a comrade who goes round him
	return					(plan.enemy_held_down() || agent_manager().member().cover_detouring() || (smart_cover::shoot_factor(eye_matrix.c, position, const_cast<CAI_Stalker*>(this)) < PIERCED_SHOOT_FACTOR));
}

bool CAI_Stalker::can_launch_at(const CWeapon &launcher, const CEntityAlive &enemy) const
{
	static const u32		known_time = 20000;			// so long he remembers where the enemy is

	MemorySpace::CMemoryInfo	mem_object = memory().memory(&enemy);
	if (!enemy.g_Alive() || !mem_object.m_object || (Device.dwTimeGlobal > mem_object.m_level_time + known_time))
		return				(false);

	Fvector const			&position = mem_object.m_object_params.m_position;
	float const				distance = Position().distance_to(position);
	return					((distance >= launch_min_distance(launcher)) && (distance <= launch_max_distance(launcher)) && worth_grenade(launcher, enemy, position));
}

bool CAI_Stalker::ready_to_launch() const
{
	return					((Device.dwTimeGlobal >= m_next_launch_time) && !avoids_enemy() && grenade_launcher());
}

bool CAI_Stalker::should_launch_grenade()
{
	static const u32		search_interval = 1000;		// of a place, it costs rays

	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy || !ready_to_launch() || launch_failed() || !agent_manager().member().can_throw_grenade() || !agent_manager().plan().can_launch_grenade())
		return				(false);

	// it is a slow business, nobody does it before the eyes of the enemy
	if (enemy->human_being() && enemies_see_me())
		return				(false);

	m_next_launch_time = Device.dwTimeGlobal + search_interval;
	return					(find_launch(*grenade_launcher()));
}

// the others must not run to where it bursts
void CAI_Stalker::on_grenade_launched()
{
	add_danger_location		(m_launch.m_burst, launch_radius(*m_launch.m_weapon));
}

void CAI_Stalker::on_launch_completed(u32 count)
{
	static const float		failed_interval = 4000.f;	// of a man of the middle rank

	CWeapon					*launcher = grenade_launcher();
	float const				interval = count && launcher ? launch_style(*launcher).m_interval : failed_interval;
	m_next_launch_time = Device.dwTimeGlobal + iFloor(rank_delay()*interval);
	if (count)
		agent_manager().member().on_throw_completed();
}

// the chest of the one who stands or sits there
static Fvector launch_chest(const Fvector &place, bool crouch)
{
	return					(Fvector().set(place.x, place.y + (crouch ? 1.05f : 1.45f), place.z));
}

// is there nothing before the barrel, with a margin : the edge of his own wall, a branch, a ceiling, the back of a friend
static bool launch_way_free(const Fvector &position, const Fvector &direction, CObject *object)
{
	static const float		distance = 3.f, margin = .3f;

	CObjectSpace			&space = Level().ObjectSpace;
	if (space.RayTest(position, direction, distance, collide::rqtBoth, NULL, object))
		return				(false);

	Fvector					up, right;
	Fvector::generate_orthonormal_basis(direction, up, right);
	Fvector const			sides[] = { up, right, Fvector(up).invert(), Fvector(right).invert() };
	for (const Fvector &side : sides)
		if (space.RayTest(position, side, margin, collide::rqtBoth, NULL, object) || space.RayTest(Fvector().mad(position, side, margin), direction, distance, collide::rqtBoth, NULL, object))
			return			(false);

	return					(true);
}

// there are two arcs to every place, a flat one and a steep one
static bool calc_launch_direction(const CWeapon &launcher, const Fvector &position, const Fvector &target, bool steep, Fvector &result)
{
	Fvector const			transference = Fvector().sub(target, position);
	if (!CAI_Stalker::launch_style(launcher).m_arc) {
		result.normalize(transference);
		return				(true);
	}

	Fvector					directions[2];
	u8 const				count = TransferenceAndThrowVelToThrowDir(transference, launch_speed(launcher), ph_world->Gravity(), directions);
	if (count <= u8(steep))
		return				(false);

	result = directions[steep];
	return					(true);
}

bool CAI_Stalker::launches_rocket() const
{
	return					(m_launch.m_weapon && !launch_style(*m_launch.m_weapon).m_arc);
}

Fvector CAI_Stalker::launch_direction(const Fvector &position) const
{
	Fvector					result;
	if (!calc_launch_direction(*m_launch.m_weapon, position, m_launch.m_target, m_launch.m_steep, result))
		// as far as it flies
		result.set(m_launch.m_target.x - position.x, 0.f, m_launch.m_target.z - position.z).normalize_safe().add(Fvector().set(0.f, 1.f, 0.f)).normalize();
	return					(result);
}

// the barrel may have come through the wall before him, then the grenade starts from this side of it
Fvector CAI_Stalker::launch_position() const
{
	bool const				barrel = m_launch.m_weapon->ef_weapon_type() != launcher_type;
	Fvector const			muzzle = barrel ? m_launch.m_weapon->get_LastFP2() : m_launch.m_weapon->get_LastFP();
	Fvector const			chest = launch_chest(Position(), movement().body_state() == eBodyStateCrouch);
	Fvector					direction = Fvector().sub(muzzle, chest);
	float const				distance = direction.magnitude();
	if (fis_zero(distance) || !Level().ObjectSpace.RayTest(chest, direction.div(distance), distance, collide::rqtBoth, NULL, const_cast<CAI_Stalker*>(this)))
		return				(muzzle);

	return					(chest);
}

static float launch_flight_time(const CWeapon &launcher, const Fvector &position, const Fvector &direction, const Fvector &target)
{
	static const float		rocket_speed = 60.f;

	if (!CAI_Stalker::launch_style(launcher).m_arc)
		return				(position.distance_to(target)/rocket_speed);

	return					(_sqrt(_sqr(target.x - position.x) + _sqr(target.z - position.z))/(launch_speed(launcher)*_max(_sqrt(_sqr(direction.x) + _sqr(direction.z)), EPS_L)));
}

// somebody of his own is beside the way of the grenade or comes there, not only right before the barrel
static bool friend_on_way(const CAI_Stalker &stalker, const CWeapon &launcher, const Fvector &position, const Fvector &direction, const Fvector &target, float time)
{
	static const float		step = 1.2f, radius = .8f, min_height = -.3f, max_height = 2.2f;

	bool const				arc = CAI_Stalker::launch_style(launcher).m_arc;
	float const				speed = arc ? launch_speed(launcher) : 1.f;
	float const				flight_time = arc ? launch_flight_time(launcher, position, direction, target) : position.distance_to(target);
	float const				gravity = arc ? ph_world->Gravity() : 0.f;
	return					(has_friend(stalker, [&](const CEntityAlive &entity) {
		return				(has_position(entity, time, [&](const Fvector &place) {
			for (float t = 0.f; t < flight_time; t += step/speed) {
				Fvector		offset = Fvector().mad(position, direction, speed*t).sub(place);
				offset.y	-= gravity*_sqr(t)/2.f;
				if ((offset.y > min_height) && (offset.y < max_height) && (_sqr(offset.x) + _sqr(offset.z) < _sqr(radius)))
					return	(true);
			}
			return			(false);
		}));
	}));
}

// before every grenade he looks once more : something is before the barrel, or a friend has come there
bool CAI_Stalker::launch_blocked()
{
	const CWeapon			&launcher = *m_launch.m_weapon;
	Fvector const			position = launch_position(), direction = launch_direction(position);
	float const				time = launch_flight_time(launcher, position, direction, m_launch.m_target);
	return					(
		!launch_way_free(position, direction, this) ||
		can_kill_member_by_grenade(m_launch.m_burst, launch_radius(launcher), time) ||
		friend_on_way(*this, launcher, position, direction, m_launch.m_target, thinks_of_covers() ? time : 0.f)
	);
}

// he has tried it from here not long ago, and neither he nor the enemy has moved
bool CAI_Stalker::launch_failed() const
{
	static const u32		failed_time = 10000;
	static const float		same_distance = 2.f;

	const CEntityAlive		*enemy = memory().enemy().selected();
	return					(
		enemy && m_launch.m_failed_time && (Device.dwTimeGlobal < m_launch.m_failed_time + failed_time) &&
		(Position().distance_to_sqr(m_launch.m_failed_place) < _sqr(same_distance)) &&
		(memory().memory_position(enemy).distance_to_sqr(m_launch.m_failed_target) < _sqr(same_distance))
	);
}

// the enemy whom he fights with, or another one if there is no way to him
bool CAI_Stalker::find_launch(CWeapon &launcher)
{
	static const u32		max_enemy_count = 2;		// the search costs rays

	typedef std::pair<float, const CEntityAlive*>	ENEMY;
	const CEntityAlive		*selected = memory().enemy().selected();
	xr_vector<ENEMY>		enemies;
	for (const CEntityAlive *enemy : memory().enemy().objects())
		if (can_launch_at(launcher, *enemy))
			enemies.push_back(ENEMY(enemy == selected ? 0.f : Position().distance_to(memory().memory_position(enemy)), enemy));
	std::sort				(enemies.begin(), enemies.end());
	if (enemies.size() > max_enemy_count)
		enemies.resize		(max_enemy_count);

	bool					no_way = false;
	for (const ENEMY &enemy : enemies) {
		Fvector				enemy_position, target;
		if (!find_launch_target(launcher, *enemy.second, enemy_position, target))
			continue;

		if (find_launch_place(launcher, *enemy.second, enemy_position, target))
			return			(true);

		no_way = true;
	}

	if (no_way && selected) {
		m_launch.m_failed_time = Device.dwTimeGlobal;
		m_launch.m_failed_place = Position();
		m_launch.m_failed_target = memory().memory_position(selected);
	}
	return					(false);
}

// the enemy, or a place behind or beside him if a friend is too near : the edge of the blast reaches him there too
bool CAI_Stalker::find_launch_target(const CWeapon &launcher, const CEntityAlive &enemy, Fvector &enemy_position, Fvector &result) const
{
	static const Fvector2	offsets[] = { {0.f, 0.f}, {0.f, 1.f}, {.7f, .7f}, {-.7f, .7f}, {1.f, 0.f}, {-1.f, 0.f} };	// to the right and away from him
	static const float		edge_factor = .6f;			// of the radius
	static const float		prepare_time = 4.f, next_time = 1.f;	// before the first one and before another one, seconds
	static const float		flight_factor = 1.4f;		// an arc is longer

	const SLaunchStyle		&style = launch_style(launcher);
	const CLevelGraph		&graph = ai().level_graph();
	Fvector					position = memory().memory_position(&enemy);
	u32 const				enemy_vertex_id = graph.vertex_id(position);
	if (!graph.valid_vertex_id(enemy_vertex_id))
		return				(false);

	float const				radius = launch_radius(launcher);
	float const				speed = style.m_arc ? launch_speed(launcher)/flight_factor : flt_max;
	float const				time = (prepares_launch() ? next_time : prepare_time) + Position().distance_to(position)/speed;

	// he runs : the more experienced the man is, the better he knows where the enemy will be. The last place of the one whom nobody sees is all that they know
	u32						vertex_id = enemy_vertex_id;
	if (prepares_launch() && memory().visual().visible_now(&enemy)) {
		Fvector const		velocity = get_velocity(enemy);
		Fvector const		lead = Fvector().mad(position, Fvector().set(velocity.x, 0.f, velocity.z), rank_cover()*time);
		u32 const			lead_vertex_id = graph.check_position_in_direction(enemy_vertex_id, position, lead);
		if (graph.valid_vertex_id(lead_vertex_id)) {
			vertex_id = lead_vertex_id;
			position.set	(lead.x, graph.vertex_plane_y(lead_vertex_id, lead.x, lead.z), lead.z);
		}
	}

	enemy_position = position;
	Fvector const			forward = Fvector().set(position.x - Position().x, 0.f, position.z - Position().z).normalize_safe();
	Fvector const			right = Fvector().set(forward.z, 0.f, -forward.x);
	Fvector					miss = Fvector().random_dir();
	miss.y = 0.f;
	miss.normalize_safe().mul(::Random.randF(rank_delay()*style.m_miss));

	for (const Fvector2 &offset : offsets) {
		result.mad			(position, right, edge_factor*radius*offset.x).mad(forward, edge_factor*radius*offset.y);
		if (&offset != offsets) {
			u32 const		target_vertex_id = graph.check_position_in_direction(vertex_id, position, result);
			if (!style.m_arc || !graph.valid_vertex_id(target_vertex_id))
				continue;

			result.y = graph.vertex_plane_y(target_vertex_id, result.x, result.z);
		}
		result.add			(miss);
		if ((Position().distance_to(result) < launch_min_distance(launcher)) || can_kill_member_by_grenade(result, radius, time))
			continue;

		if (&offset != offsets) Msg("PROBE_LAUNCHER %d takes a point %.1f m from the enemy %d, a friend is near him", ID(), result.distance_to(position), enemy.ID()); // PROBE
		return				(true);
	}

	float PROBE_distance = flt_max; u16 PROBE_id = u16(-1); has_friend(*this, [&](const CEntityAlive &entity) { float const distance = entity.Position().distance_to(position); if ((distance < PROBE_distance) && !is_relation_enemy(&entity)) { PROBE_distance = distance; PROBE_id = entity.ID(); } return false; }); // PROBE
	Msg("PROBE_LAUNCHER %d holds: friend %d at %.1f m from the enemy %d, radius %.1f", ID(), PROBE_id, PROBE_distance, enemy.ID(), radius); // PROBE
	return					(false);
}

// where he fires from : over his cover on a knee if he can, a step back when the wall is too near, a rocket beside the wall and standing
bool CAI_Stalker::find_launch_place(const CWeapon &launcher, const CEntityAlive &enemy, const Fvector &enemy_position, const Fvector &target)
{
	static const Fvector2	arc_offsets[] = { {0.f, 0.f}, {0.f, -1.f}, {0.f, -2.f} };		// to the right and to the enemy
	static const Fvector2	straight_offsets[] = { {0.f, 0.f}, {1.5f, 0.f}, {-1.5f, 0.f}, {2.5f, 0.f}, {-2.5f, 0.f}, {0.f, -1.f} };
	// he aims at the feet, over a low wall the grenade flies higher and falls behind it or hits what is there
	static const float		aim_heights[] = { .3f, 1.5f };
	static const float		chest_height = .8f;		// of the enemy, he may crouch
	static const float		edge_factor = .8f;		// of the radius, the blast has to reach him
	static const float		min_shoot_factor = .3f;
	static const float		fall_time = .3f;		// after the target
	static const float		flame_distance = 2.f, flame_radius = 1.2f, max_flame_distance = 5.f;	// behind the tube

	const SLaunchStyle		&style = launch_style(launcher);
	Fvector const			forward = Fvector().set(target.x - Position().x, 0.f, target.z - Position().z).normalize_safe();
	Fvector const			right = Fvector().set(forward.z, 0.f, -forward.x);
	const CLevelGraph		&graph = ai().level_graph();

	float const				radius = launch_radius(launcher);
	Fvector const			enemy_chest = Fvector().set(enemy_position.x, enemy_position.y + chest_height, enemy_position.z);
	u32 PROBE_no_arc = 0, PROBE_barrel = 0, PROBE_friend = 0, PROBE_far = 0, PROBE_wall = 0; // PROBE
	auto					reaches_enemy = [&](const Fvector &burst, const Fvector &direction) {
		if (burst.distance_to(enemy_chest) > edge_factor*radius) { ++PROBE_far; // PROBE
			return			(false); } // PROBE

		// on this side of what it has hit
		Fvector const		source = Fvector().mad(burst, direction, -.2f);
		if (smart_cover::shoot_factor(Fvector().set(source.x, source.y + .2f, source.z), enemy_chest, this) >= min_shoot_factor)
			return			(true);

		++PROBE_wall; // PROBE
		return				(false);
	};
	auto					suitable = [&](const Fvector &place, const Fvector &aim, bool crouch, bool steep, Fvector &burst) {
		Fvector const		chest = launch_chest(place, crouch);
		Fvector				direction;
		if (!calc_launch_direction(launcher, chest, aim, steep, direction)) { ++PROBE_no_arc; // PROBE
			return			(false); } // PROBE
		if (!launch_way_free(chest, direction, this)) { ++PROBE_barrel; // PROBE
			return			(false); } // PROBE

		float const			time = launch_flight_time(launcher, chest, direction, aim);
		if (friend_on_way(*this, launcher, chest, direction, aim, thinks_of_covers() ? time : 0.f)) { ++PROBE_friend; // PROBE
			return			(false); } // PROBE

		float const			distance = chest.distance_to(aim);
		if (!style.m_arc) {
			collide::rq_result	result;
			BOOL const		hit = Level().ObjectSpace.RayPick(chest, direction, distance, collide::rqtBoth, result, this);
			burst.mad		(chest, direction, hit ? result.range : distance);
			if (!reaches_enemy(burst, direction))
				return		(false);

			// nobody and nothing in the flame behind him
			Fvector const	back = Fvector(direction).invert();
			return			(
				!Level().ObjectSpace.RayTest(chest, back, flame_distance, collide::rqtStatic, NULL, this) &&
				!has_friend(*this, [&](const CEntityAlive &entity) {
					Fvector const	offset = Fvector().sub(entity.Position(), place);
					float const		range = offset.dotproduct(back);
					return			((range > 0.f) && (range < max_flame_distance) && (offset.square_magnitude() - _sqr(range) < _sqr(flame_radius)));
				})
			);
		}

		Fvector const		velocity = Fvector().mul(direction, launch_speed(launcher));
		Fvector const		gravity = Fvector().set(0.f, -ph_world->Gravity(), 0.f);
		float const			end_time = time + fall_time;
		Fvector const		end = Fvector().mad(chest, velocity, end_time).mad(gravity, _sqr(end_time)/2.f);
		if (!trajectory_intersects_geometry(end_time, chest, end, velocity, burst, this, const_cast<CEntityAlive*>(&enemy), rq_storage, 0, 0, Fvector().set(0.f, 0.f, 0.f)))
			burst = end;
		return				(reaches_enemy(burst, Fvector().mad(velocity, gravity, time).normalize_safe()) && !can_kill_member_by_grenade(burst, radius, time));
	};

	const Fvector2			*offsets = style.m_arc ? arc_offsets : straight_offsets;
	u32 const				offset_count = style.m_arc ? sizeof(arc_offsets)/sizeof(arc_offsets[0]) : sizeof(straight_offsets)/sizeof(straight_offsets[0]);
	for (u32 i = 0; i < offset_count; ++i) {
		Fvector				place = Fvector().mad(Position(), right, offsets[i].x).mad(forward, offsets[i].y);
		u32 const			vertex_id = i ? graph.check_position_in_direction(ai_location().level_vertex_id(), Position(), place) : ai_location().level_vertex_id();
		if (!graph.valid_vertex_id(vertex_id) || !movement().restrictions().accessible(vertex_id))
			continue;

		place.y = i ? graph.vertex_plane_y(vertex_id, place.x, place.z) : Position().y;
		for (u32 pose = style.m_arc ? 0 : 2; pose < (style.m_arc ? 4u : 3u); ++pose) {
			bool const		crouch = pose < 2, steep = (pose % 2) == 1;
			for (float height : aim_heights) {
				// a steep one falls behind the wall in any case
				if (steep && (height != aim_heights[0]))
					break;

				Fvector const	aim = Fvector().set(target.x, target.y + height, target.z);
				Fvector		burst;
				if (!suitable(place, aim, crouch, steep, burst))
					continue;

				m_launch.m_place = place;
				m_launch.m_level_vertex_id = vertex_id;
				m_launch.m_target = aim;
				m_launch.m_burst = burst;
				m_launch.m_crouch = crouch;
				m_launch.m_steep = steep;
				return		(true);
			}
		}
	}

	Msg						("PROBE_LAUNCHER %d has no way for %s to %d, %.1f m : no arc %d, something before the barrel %d, a friend on the way %d, bursts too far %d, behind a wall %d", ID(), *launcher.cNameSect(), enemy.ID(), Position().distance_to(target), PROBE_no_arc, PROBE_barrel, PROBE_friend, PROBE_far, PROBE_wall); // PROBE
	return					(false);
}

// shot effector stuff
void CAI_Stalker::on_weapon_shot_start(CWeapon *weapon)
{
	weapon_shot_effector().SetRndSeed(m_weapon_shot_random_seed);
	weapon_shot_effector().Shot(weapon);
	++m_shot_count;
	if ((weapon->ef_weapon_type() == shotgun_type) && memory().enemy().selected()) Msg("PROBE_SHOTGUN %d rank %d fires %s at %.1f m, one shot kills at %.1f m, he waits till %.1f m, action %d, left %d", ID(), Rank(), *weapon->cNameSect(), Position().distance_to(memory().enemy().selected()->Position()), weapon->GetReach(), shot_distance(), int(combat_action_id()), weapon->GetAmmoElapsed()); // PROBE

	static float const		max_recoil = 10.f;
	m_recoil				= _min(recoil() + 1.f, max_recoil);
	m_recoil_time			= Device.dwTimeGlobal;
}

void CAI_Stalker::on_weapon_shot_update()
{
}

void CAI_Stalker::on_weapon_shot_stop()
{
}

void CAI_Stalker::on_weapon_shot_remove(CWeapon *weapon)
{
}

void CAI_Stalker::on_weapon_hide(CWeapon *weapon)
{
}

void CAI_Stalker::notify_on_wounded_or_killed(CObject *object)
{
	CAI_Stalker							*stalker = smart_cast<CAI_Stalker*>(object);
	if (stalker && stalker->g_Alive())
		stalker->on_enemy_wounded_or_killed(this);

	// the others know now what he is worth
	const CEntityAlive					*enemy = smart_cast<const CEntityAlive*>(object);
	if (!g_Alive() && enemy && is_relation_enemy(enemy))
		agent_manager().enemy().on_member_killed(enemy);

	// his comrades react whoever has done it, the actor too
	notify_comrades();
	if (!g_Alive() && enemy && enemy->human_being() && is_relation_enemy(enemy))
		agent_manager().plan().on_member_killed(this, enemy);
}

void CAI_Stalker::notify_comrades()
{
	typedef CAgentCorpseManager::MEMBER_CORPSES	MEMBER_CORPSES;
	static const float					near_distance = 6.f;

	for (const CMemberOrder *order : agent_manager().member().members())
		if ((&order->object() != this) && (order->object().Position().distance_to_sqr(Position()) < _sqr(near_distance)))
			order->object().frighten	(g_Alive() ? eFrightWound : eFrightDeath);

	const MEMBER_CORPSES				&corpses = agent_manager().corpse().corpses();
	if (std::find(corpses.begin(), corpses.end(), this) != corpses.end())
		return;

	agent_manager().corpse().register_corpse(this);
}

void CAI_Stalker::notify_on_wounded_or_killed()
{
	ALife::_OBJECT_ID					last_hit_object_id = memory().hit().last_hit_object_id();
	if (last_hit_object_id == ALife::_OBJECT_ID(-1))
		return;

	CObject								*object = Level().Objects.net_Find(last_hit_object_id);
	if (!object)
		return;

	notify_on_wounded_or_killed(object);
}

void CAI_Stalker::wounded(bool value)
{
	if (m_wounded == value)
		return;

	if (!g_Alive())
		return;

	if (value)
		notify_on_wounded_or_killed();

	if (fights_on() && !value) PROBE_last_stand(*this, "gets up"); // PROBE
	m_wounded = value;
	// nothing is wrong with his hands when it is his leg
	static float const			leg_last_stand = .75f;
	m_fights_on = value && can_fight_on() && (::Random.randF() < (leg_wounded() ? _max(rank_last_stand(), leg_last_stand) : rank_last_stand()));
	m_feigns = m_fights_on && pSettings->section_exist("communities_feigning") && (::Random.randF() < READ_IF_EXISTS(pSettings, r_float, "communities_feigning", *CharacterInfo().Community().id(), 0.f));
	if (m_feigns) Msg("PROBE_FEIGN %d (%s, rank %d) lies as if he could do nothing", ID(), *CharacterInfo().Community().id(), Rank()); // PROBE
	if (value) PROBE_last_stand(*this, m_fights_on ? "falls and fights on" : "falls and lies"); // PROBE

	if (!m_wounded && g_Alive())
	//	character_physics_support()->CreateCharacterSafe();
	character_physics_support()->CreateCharacter();

	if (!m_wounded)
		return;

	character_physics_support()->movement()->DestroyCharacter();

	if (!agent_manager().member().registered_in_combat(this))
		return;

	agent_manager().member().unregister_in_combat(this);
}

bool CAI_Stalker::helpless(const CRestrictedObject *object) const
{
	if (!helpless())
		return				(false);

	VERIFY(object);
	if (!object->accessible(Position()))
		return				(false);

	if (!object->accessible(ai_location().level_vertex_id()))
		return				(false);

	return					(true);
}

bool CAI_Stalker::use_default_throw_force()
{
	return					(false);
}

bool CAI_Stalker::use_throw_randomness()
{
	return					(false);
}

float CAI_Stalker::missile_throw_force()
{
	update_throw_params();
	return					(m_throw_velocity.magnitude());
}

void CAI_Stalker::compute_throw_miss(u32 const vertex_id)
{
	float const throw_miss_radius = rank_delay()*::Random.randF(2.f, 5.f);
	u32 const try_count = 6;

	CLevelGraph const& level_graph = ai().level_graph();
	for (u32 i = 0; i < try_count; ++i) {
		Fvector const direction = Fvector().random_dir();
		Fvector const check_position = Fvector().mad(m_throw_target_position, direction, throw_miss_radius);
		u32 const check_vertex_id = level_graph.check_position_in_direction(vertex_id, m_throw_target_position, check_position);
		if (!level_graph.valid_vertex_id(check_vertex_id))
			continue;

		m_throw_target_position = check_position;
		return;
	}
}

void CAI_Stalker::throw_target_impl(const Fvector &position, CObject *throw_ignore_object)
{
	float					distance_to_sqr = position.distance_to_sqr(m_throw_target_position);
	m_throw_actual = m_throw_actual && (distance_to_sqr < _sqr(.1f));
	m_throw_target_position = position;
	m_throw_ignore_object = throw_ignore_object;
}

void CAI_Stalker::throw_target(const Fvector &position, CObject *throw_ignore_object)
{
	throw_target_impl(position, throw_ignore_object);
}

void CAI_Stalker::throw_target(const Fvector &position, u32 const vertex_id, CObject *throw_ignore_object)
{
	throw_target_impl(position, throw_ignore_object);
	compute_throw_miss(vertex_id);
}

// delete this function!!!!
bool CAI_Stalker::throw_check_error(
	float low,
	float high,
	const Fvector &position,
	const Fvector &velocity,
	const Fvector &gravity
	)
{
	return		true;
}

void CAI_Stalker::check_throw_trajectory(const float &throw_time)
{
	m_throw_enabled = false;

	xr_vector<trajectory_pick> * trajectory_picks = NULL;
	xr_vector<Fvector> *		collide_tris = NULL;
#ifdef DEBUG
	trajectory_picks = &m_throw_picks;
	collide_tris = &m_throw_collide_tris;
#endif // #ifdef DEBUG

	Fvector box_size = { 0.f, 0.f, 0.f };
	//Fvector box_size				=	{ 0.1f, 0.1f , 0.1f };

	if (!trajectory_intersects_geometry(throw_time,
		m_throw_position,
		m_throw_target_position,
		m_throw_velocity,
		m_throw_collide_position,
		this,
		m_throw_ignore_object,
		rq_storage,
		trajectory_picks,
		collide_tris,
		box_size))
	{
		m_throw_collide_position = Fvector().set(flt_max, flt_max, flt_max);
		m_throw_enabled = true;
	}
}

void CAI_Stalker::update_throw_params()
{
	if (m_throw_actual) {
		if (m_computed_object_position.similar(Position())) {
			if (m_computed_object_direction.similar(Direction())) {
				VERIFY(_valid(m_throw_velocity));
				return;
			}
		}
	}

	m_throw_actual = true;
	m_computed_object_position = Position();
	m_computed_object_direction = Direction();

	const CStalkerCombatActionSmartCover	*action = smart_cover_action();
	if (!smart_cast<CMissile*>(inventory().ActiveItem()) && action && action->can_throw_grenade())
		m_throw_position = action->throw_position();
	else {
		// where his hand lets it go, also when it is not in his hand yet
		static Fvector const	s_hand = {.3f, 1.7f, .5f};	// to the right, up and to the enemy
		Fvector const			to = Fvector().set(m_throw_target_position.x - Position().x, 0.f, m_throw_target_position.z - Position().z).normalize_safe();
		m_throw_position.set(to.z, 0.f, -to.x).mul(s_hand.x).mad(to, s_hand.z).add(Position());
		m_throw_position.y		+= s_hand.y;
	}

	static float const distances[] = {
		30.f, 40.f, 50.f, 60.f
	};
	VERIFY(g_SingleGameDifficulty < sizeof(distances) / sizeof(distances[0]));
	float const max_distance = distances[g_SingleGameDifficulty];

	Fvector const			way = Fvector().sub(m_throw_target_position, m_throw_position);
	if (way.magnitude() > max_distance) {
		m_throw_enabled = false;

#ifdef DEBUG
		m_throw_picks.clear();
#endif // DEBUG
		return;
	}

	// An experienced man throws it hard and flat, there is no time to run away from it, and over a wall in a high arc if it can not go straight.
	// A novice throws it as softly as he can and harder only under a ceiling
	static float const time_factors[] = { .45f, .65f, 1.f, 1.4f };	// of the flight with the least force
	static u32 const count = sizeof(time_factors)/sizeof(time_factors[0]);
	bool const				experienced = rank_delay() < 1.f;
	float const				max_speed = experienced ? 25.f : 19.f;
	float const				min_force_time = ThrowMinVelTime(way, ph_world->Gravity());
	m_throw_enabled = false;
	for (u32 i = 0; (i < count) && !m_throw_enabled; ++i) {
		float const			time = time_factors[experienced ? i : (i + 2) % count]*min_force_time;
		Fvector				velocity = way;
		TransferenceToThrowVel(velocity, time, ph_world->Gravity());
		if (velocity.magnitude() > max_speed)
			continue;

		m_throw_velocity = velocity;
		check_throw_trajectory(time);
	}

	float const				error = .015f*rank_delay();
	m_throw_velocity.mul(::Random.randF(1.f - error, 1.f + error));
}

static CGrenade *find_grenade(const CInventory &inventory, bool smoke)
{
	for (CInventoryItem *item : inventory.m_all) {
		CGrenade			*grenade = smart_cast<CGrenade*>(item);
		if (grenade && (grenade->IsSmoke() == smoke))
			return			(grenade);
	}
	return					(0);
}

CGrenade *CAI_Stalker::splinter_grenade() const
{
	return					(find_grenade(inventory(), false));
}

CGrenade *CAI_Stalker::smoke_grenade() const
{
	return					(find_grenade(inventory(), true));
}

// all of them have one slot
void CAI_Stalker::take_grenade(CGrenade &grenade)
{
	CInventoryItem			*item = inventory().ItemFromSlot(GRENADE_SLOT);
	if (item == &grenade)
		return;

	if (item)
		inventory().Ruck(item);
	inventory().Slot(&grenade, true);
}

// comrades choose other places for a while
void CAI_Stalker::add_danger_location(const Fvector &position, float radius)
{
	static const u32		burst_time = 5000;

	u32 const				vertex_id = ai().level_graph().vertex_id(position);
	if (!fis_zero(radius) && ai().level_graph().valid_vertex_id(vertex_id))
		agent_manager().location().add(xr_new<CDangerCoverLocation>(ai().cover_manager().cover_point(vertex_id), Device.dwTimeGlobal, burst_time, radius));
}

// before it is in his hand he may still change his mind
bool CAI_Stalker::can_kill_member_by_throw(const CGrenade &grenade, const Fvector &position) const
{
	static const float		throw_time = 2.f;			// he takes it out and throws
	static const float		run_factor = .6f;			// of the radius, those who are farther run away while it lies there, he cries of it

	return					(can_kill_member_by_grenade(position, run_factor*CExplosive::GetDangerRadius(*grenade.cNameSect()), throw_time));
}

// the target is set and the grenade is in its slot then
bool CAI_Stalker::should_throw_grenade()
{
	PROBE_COST("grenade"); // PROBE
	static const u32		throw_search_interval = 500;

	// do not throw grenades too often
	if ((last_throw_time() + throw_time_interval() >= Device.dwTimeGlobal) || avoids_enemy())
		return				(false);

	// do not throw grenades when there is no enemies
	const CEntityAlive		*enemy = memory().enemy().selected();
	if (!enemy)
		return				(false);

	if (!enemy->human_being())
		return				(false);

	// a smoke grenade has its own purpose, it does not matter whether he sees the enemy
	CGrenade				*smoke_grenade = this->smoke_grenade();
	Fvector					smoke_target;
	if (smoke_grenade && agent_manager().plan().find_smoke_target(smoke_target)) {
		throw_target		(smoke_target, 0);
		if (throw_enabled()) {
			take_grenade	(*smoke_grenade);
			return			(true);
		}
	}

	// throw grenades only in case when we have them
	CGrenade				*grenade = splinter_grenade();
	if (!grenade)
		return				(false);

	if (memory().visual().visible_now(enemy))
		return				(false);

	// do not throw grenades when object is not in our memory (how this can be?)
	CMemoryInfo				mem_object = memory().memory(enemy);
	if (!mem_object.m_object)
		return				(false);

	Fvector const&			position = mem_object.m_object_params.m_position;
	u32 const&				enemy_vertex_id = mem_object.m_object_params.m_level_vertex_id;
	if (Position().distance_to_sqr(position) < _sqr(min_throw_distance))
		return				(false);

	if (!agent_manager().member().can_throw_grenade())
		return				(false);

	// here we should check if we are unable to stop grenade throwing
	// in this case we should return true
	if (inventory().ActiveItem() == grenade) {
		throw_target		(position, const_cast<CEntityAlive*>(enemy));
		return				(true);
	}

	// the search costs rays
	if (Device.dwTimeGlobal < m_throw_search_time)
		return				(false);
	m_throw_search_time		= Device.dwTimeGlobal + throw_search_interval;

	// setup throw target, do not throw grenades when throw trajectory is obstructed
	bool					found = false;
	if (!can_kill_member_by_throw(*grenade, position)) {
		throw_target		(position, enemy_vertex_id, const_cast<CEntityAlive*>(enemy));
		found				= throw_enabled();
	}
	bool const				PROBE_straight = found; // PROBE
	if (!found && !find_throw_target(*grenade, position, enemy_vertex_id, const_cast<CEntityAlive*>(enemy))) {
		static u32 PROBE_refused = 0; if (!(++PROBE_refused % 20)) Msg("PROBE_THROWN refused %d times, the last by %d, enemy %.1f m, comrades there %d", PROBE_refused, ID(), Position().distance_to(position), can_kill_member_by_throw(*grenade, position)); // PROBE
		return				(false);
	}
	Msg("PROBE_THROWN %d rank %d throws %s, enemy %.1f m, falls %.1f m from him, speed %.1f", ID(), Rank(), PROBE_straight ? "at him" : "to the corner", Position().distance_to(position), m_throw_target_position.distance_to(position), m_throw_velocity.magnitude()); // PROBE

	// do throw grenade
	take_grenade			(*grenade);
	add_danger_location		(m_throw_target_position, CExplosive::GetDangerRadius(*grenade->cNameSect()));
	return					(true);
}

void CAI_Stalker::on_throw_completed()
{
	agent_manager().member().on_throw_completed();
	m_last_throw_time = Device.dwTimeGlobal;
}

// of any kind
CInventoryItem *CAI_Stalker::medkit() const
{
	return					(inventory().Get(CLSID_IITEM_MEDKIT, true));
}

bool CAI_Stalker::critically_wounded()
{
	if ((critical_wound_type() != critical_wound_type_dummy) && !brain().CStalkerPlanner::m_storage.property(StalkerDecisionSpace::eWorldPropertyCriticallyWounded))
		critical_wounded_state_stop();

	return						(stunned() || (critical_wound_type() != critical_wound_type_dummy));
}

bool CAI_Stalker::critical_wound_external_conditions_suitable()
{
	if (movement().body_state() != eBodyStateStand)
		return						(false);

	if (animation().non_script_need_update())
		return						(false);

	CWeapon							*active_weapon = smart_cast<CWeapon*>(inventory().ActiveItem());
	if (!active_weapon)
		return						(false);

	// in a smart cover he hides when he is hit
	if (animation().global_selector())
		return						(false);

	switch (active_weapon->animation_slot()) {
	case 1: // pistols
	case 2: // automatic weapon
	case 3: // rifles
		break;
	default:
		return					(false);
	}

	if (!agent_manager().member().registered_in_combat(this))
		return						(false);

	//	Msg								("%6d executing critical hit",Device.dwTimeGlobal);
	animation().global().make_inactual();
	return							(true);
}

void CAI_Stalker::remove_critical_hit()
{
	brain().CStalkerPlanner::m_storage.set_property(
		StalkerDecisionSpace::eWorldPropertyCriticallyWounded,
		false
		);

	animation().global().remove_callback(
		CStalkerAnimationPair::CALLBACK_ID(
		this,
		&CAI_Stalker::remove_critical_hit
		)
		);
}

void CAI_Stalker::critical_wounded_state_start()
{
	brain().CStalkerPlanner::m_storage.set_property(
		StalkerDecisionSpace::eWorldPropertyCriticallyWounded,
		true
		);

	animation().global().add_callback(
		CStalkerAnimationPair::CALLBACK_ID(
		this,
		&CAI_Stalker::remove_critical_hit
		)
		);
}

bool CAI_Stalker::can_cry_enemy_is_wounded() const
{
	if (!brain().initialized())
		return						(false);

	if (brain().current_action_id() != StalkerDecisionSpace::eWorldOperatorCombatPlanner)
		return						(false);

	if (!agent_manager().member().group_behaviour())
		return						(false);

	typedef CActionPlannerActionScript<CAI_Stalker>	planner_type;
	planner_type					*planner = smart_cast<planner_type*>(&brain().current_action());
	VERIFY(planner);

	switch (planner->current_action_id()) {
	case StalkerDecisionSpace::eWorldOperatorGetReadyToKill:
	case StalkerDecisionSpace::eWorldOperatorGetReadyToDetour:
	case StalkerDecisionSpace::eWorldOperatorKillEnemy:
	case StalkerDecisionSpace::eWorldOperatorTakeCover:
	case StalkerDecisionSpace::eWorldOperatorLookOut:
	case StalkerDecisionSpace::eWorldOperatorHoldPosition:
	case StalkerDecisionSpace::eWorldOperatorDetourEnemy:
	case StalkerDecisionSpace::eWorldOperatorSearchEnemy:
	case StalkerDecisionSpace::eWorldOperatorKillEnemyIfNotVisible:
	case StalkerDecisionSpace::eWorldOperatorKillEnemyIfCriticallyWounded:
	case StalkerDecisionSpace::eWorldOperatorThrowGrenade:
	case StalkerDecisionSpace::eWorldOperatorAttackClose:
	case StalkerDecisionSpace::eWorldOperatorGetDistance:
//	case StalkerDecisionSpace::eWorldOperatorLowCover:
	case StalkerDecisionSpace::eWorldOperatorInSmartCover:
		return					(true);
	case StalkerDecisionSpace::eWorldOperatorGetItemToKill:
	case StalkerDecisionSpace::eWorldOperatorRetreatFromEnemy:
	case StalkerDecisionSpace::eWorldOperatorPostCombatWait:
	case StalkerDecisionSpace::eWorldOperatorHideFromGrenade:
	case StalkerDecisionSpace::eWorldOperatorSuddenAttack:
	case StalkerDecisionSpace::eWorldOperatorKillEnemyIfPlayerOnThePath:
	case StalkerDecisionSpace::eWorldOperatorKillWoundedEnemy:
	case StalkerDecisionSpace::eWorldOperatorCriticallyWounded:
	case StalkerDecisionSpace::eWorldOperatorMakeItemKilling:
	default:
		return					(false);
	}
}

void CAI_Stalker::on_critical_wound_initiator(const CAI_Stalker *critically_wounded)
{
	if (!g_Alive())
		return;

	if (!can_cry_enemy_is_wounded())
		return;

	agent_manager().member().cry_noninfo_phrase(this, eStalkerSoundEnemyCriticallyWounded);
}

void CAI_Stalker::on_enemy_wounded_or_killed(const CAI_Stalker *wounded_or_killed)
{
	if (!g_Alive())
		return;

	if (!can_cry_enemy_is_wounded())
		return;

	agent_manager().member().cry_info_phrase(this, eStalkerSoundEnemyKilledOrWounded);
}

// under the eyes of the enemy he needs somebody who fires for him
void CAI_Stalker::on_weapon_reload()
{
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (enemy && enemy->human_being() && (under_fire() || enemies_see_me()) && (agent_manager().member().combat_members().size() > 1))
		agent_manager().member().cry_info_phrase(this, eStalkerSoundBackup);
}

void CAI_Stalker::on_friend_bullet_near()
{
	agent_manager().member().cry_noninfo_phrase(this, eStalkerSoundInjuringByFriend);
}

bool CAI_Stalker::can_kill_member()
{
	// a scene has its own targets, but not when he fights
	if (!animation().script_animations().empty() && !memory().enemy().selected())
		return				(false);

	// till the very shot, a grenade that touches something before the barrel kills him and his comrades
	if (m_launch.m_fires)
		return				(launch_blocked());

	update_can_kill_info();
	return					(m_can_kill_member);
}

// a friend is in the way and does not go, it is time to take another place
bool CAI_Stalker::fire_blocked()
{
	static const float		max_wait_time = 1000.f;		// of a man of the middle rank

	return					(inventory().ActiveItem() && can_kill_member() && (Device.dwTimeGlobal >= m_can_kill_member_time + iFloor(rank_delay()*max_wait_time)));
}

bool CAI_Stalker::can_kill_enemy()
{
	VERIFY(inventory().ActiveItem());
	update_can_kill_info();
	return					(m_can_kill_enemy);
}

// with a shotgun, for the others see fire_make_sense
bool CAI_Stalker::too_far_to_kill_enemy(const Fvector &position) const
{
	return					(shotgunner() && (best_weapon() == inventory().ItemFromSlot(RIFLE_SLOT)) && (Position().distance_to_sqr(position) > _sqr(shot_distance())));
}
