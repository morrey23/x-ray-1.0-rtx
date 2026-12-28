////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker.h
//	Created 	: 25.02.2003
//  Modified 	: 25.02.2003
//	Author		: Dmitriy Iassenev
//	Description : AI Behaviour for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../../CustomMonster.h"
#include "../../object_handler.h" 
#include "../../AI_PhraseDialogManager.h"
#include "../../step_manager.h"
#include "../../script_export_space.h"
#include "../../smart_cover.h"
#include "ai_stalker_space.h"

#ifdef DEBUG
template <typename _object_type>
class CActionBase;

template <typename _object_type>
class CPropertyEvaluator;

template <
	typename _object_type,
	bool	 _reverse_search,
	typename _world_operator,
	typename _condition_evaluator,
	typename _world_operator_ptr,
	typename _condition_evaluator_ptr
>
class CActionPlanner;

typedef CActionPlanner<
	CScriptGameObject,
	false,
	CActionBase<CScriptGameObject>,
	CPropertyEvaluator<CScriptGameObject>,
	CActionBase<CScriptGameObject>*,
	CPropertyEvaluator<CScriptGameObject>*
>								script_planner;
#endif

namespace MonsterSpace {
	enum EMovementDirection;
};

namespace MemorySpace {
	struct CMemoryInfo;
};

namespace StalkerSpace {
	enum EBodyAction;
	enum EFright;
	enum EStance;
	enum EMeleeAnimation;
	struct SLaunchStyle;
	struct SRangeStyle;
	struct SRange;
};

namespace smart_cover {
	class cover;
	class loophole;

	namespace transitions {
		class action;
	};
};

enum ECriticalWoundType;

class CALifeSimulator;
class CCharacterPhysicsSupport;
class CWeapon;
class CGrenade;
class CExplosiveItem;
class CPhysicsShellHolder;
class CCoverPoint;
class CCoverEvaluatorCloseToEnemy;
class CCoverEvaluatorFarFromEnemy;
class CCoverEvaluatorBest;
class CCoverEvaluatorAngle;
class CCoverEvaluatorSafe;
class CCoverEvaluatorAmbush;
class CCoverEvaluatorBestByTime;
class CAgentManager;
class CMotionDef;
class CStalkerAnimationManager;
class CStalkerPlanner;
class CSightManager;
class CStalkerMovementManager;
class CStalkerSoundDataVisitor;
class CWeaponShotEffector;
struct SBoneProtections;
class CDangerLocation;
class CStalkerActionBase;
class CStalkerCombatActionSmartCover;
class CRestrictedObject;
class CDraggedBody;

class CAI_Stalker :
	public CCustomMonster,
	public CObjectHandler,
	public CAI_PhraseDialogManager,
	public CStepManager
{
private:
	typedef CCustomMonster								inherited;

public:
	using inherited::useful;
	using inherited::evaluate;

private:
	CStalkerAnimationManager		*m_animation_manager;
	CStalkerPlanner					*m_brain;
	CSightManager					*m_sight_manager;
	CStalkerMovementManager			*m_movement_manager;

#ifdef DEBUG
	const script_planner			*m_debug_planner;
#endif

	// ALife
private:
	SBoneProtections*				m_boneHitProtection;

	// weapon dispersion
private:
	float							m_disp_walk_stand;
	float							m_disp_walk_crouch;
	float							m_disp_run_stand;
	float							m_disp_run_crouch;
	float							m_disp_stand_stand;
	float							m_disp_stand_crouch;
	float							m_disp_stand_stand_zoom;
	float							m_disp_stand_crouch_zoom;

private:
	float							m_power_fx_factor;

private:
	float							m_fRankDisperison;
	float							m_fRankVisibility;
	float							m_fRankHearing;		// how loud the steps and the knocks are to him
	float							m_fRankImmunity;
	float							m_fRankSpeed;		// of his legs in a fight
	float							m_fRankDelay;		// between his bursts, and while he hides
	float							m_fRankCover;		// the part of a fight when he thinks of a cover
	float							m_fRankPanic;		// how easily he loses his head, 0 - never
	float							m_fRankFright;		// how often he cowers, 0 - never
	float							m_fRankStrength;		// what he is worth against a beast, as so many men
	float							m_fRankSuppression;	// how much the bullets that pass near press him to the ground, 0 - not at all
	float							m_fRankMovement;	// how much his steps and the hip spoil his aim, 0 - not at all
	float							m_fRankRecovery;	// of his health in a second while he lies wounded, 0 - he needs help
	float							m_fRankLastStand;	// the probability that he fights on when he falls
	bool							m_last_chance;		// the bullet that would kill him knocks him down, once in his life
	float							m_fRankClumsiness;	// so many times wider he shoots with the weapon that is the hardest of all
	float							m_fRankBurst;		// how long he fires at one who is near, a part of the burst of his weapon
	float							m_fRankConfusion;	// so many seconds he is lost when a grenade falls near
	float							m_fRankGrenade;		// how well he knows what to do then, from 0 to 1
	float							m_fRankGrenadeMistakes[StalkerSpace::eGrenadeMistakeNone];	// the probability of every mistake then
	float							m_fRankRoll;		// how often he throws himself behind a cover with a roll, 0 - he can not do it
	float							m_fRankHealing;		// the probability that he can heal himself
	float							m_fRankGreed;		// how far he goes to search a body and how much he takes, 0 - he does not

	// what his own shots have done to his aim
private:
	float							m_recoil;			// in rounds, when he fired the last of them
	u32								m_recoil_time;

	// the bullets that have passed near him
private:
	float							m_suppression;		// when the last of them passed
	u32								m_suppression_time;

	// he does not know what to do for a moment
private:
	StalkerSpace::EFright			m_fright;			// the last one
	u32								m_fright_end_time;

	// against his enemies, when he thought of them last
	float							m_enemy_danger;
	StalkerSpace::EStance			m_stance;

	// hand to hand
private:
	float							m_melee_distance;
	float							m_melee_pressed_distance;
	u32								m_melee_interval;
	float							m_melee_hit_power;
	float							m_melee_shove_impulse;
	float							m_melee_stun_power;
	u32								m_last_melee_time;

	float							m_grenade_min_delay;
	float							m_grenade_max_delay;
	float							m_grenade_alarm_distance;

	// launchers
public:
	struct CLaunch {
		CWeapon						*m_weapon;			// 0 if he does not launch anything
		Fvector						m_place;			// he fires from there
		u32							m_level_vertex_id;
		Fvector						m_target;			// he aims there
		Fvector						m_burst;			// and there it goes off, something may be on the way
		bool						m_crouch;
		bool						m_steep;			// the higher of the two arcs
		bool						m_fires;			// at this very moment
		u32							m_failed_time;		// when there was no way to the enemy, 0 : never
		Fvector						m_failed_place;
		Fvector						m_failed_target;
	};

private:
	CLaunch							m_launch;
	u32								m_next_launch_time;

	// shotguns
	u32								m_last_advance_time;		// from one cover to another that is nearer to the enemy
	u32								m_next_close_attack_time;

	// things of the level
	u16								m_thing_id;					// he fires at it
	u32								m_thing_end_time;
	u32								m_next_thing_time;			// when he looks for one again

public:
	struct CKick {
		u16							m_thing_id;
		Fvector						m_place;			// he stands there
		u32							m_level_vertex_id;
		Fvector						m_direction;		// it flies there
	};

private:
	CKick							m_kick;
	u32								m_next_kick_time;			// when he looks for a thing to kick again

	// bodies of enemies
	u16								m_body_id;					// he goes to it and looks through its things
	u32								m_next_search_time;			// when he gives it up or looks for another one
	bool							m_searched;					// he is dead, and somebody has done it

	smart_cover::hurdle				m_ledge;					// beasts do not reach him there
	bool							m_ledge_found;
	u32								m_next_ledge_time;			// when he looks for one again

	u32								m_next_push_time;

	u32								m_stun_kneel_time;
	float							m_stun_armor_factor;

	// by a beast
	Fvector							m_seize_position;
	MotionID						m_seize_motion;
	u32								m_seize_end_time;

	// by a comrade, while he lies
	CDraggedBody					*m_dragged_body;
	u32								m_drag_end_time;

	// best item/ammo selection members
public:
	bool							m_item_actuality;
	CInventoryItem					*m_best_item_to_kill;
	float							m_best_item_value;
	CInventoryItem					*m_best_ammo;
	const CInventoryItem			*m_best_found_item_to_kill;
	const CInventoryItem			*m_best_found_ammo;

	// covers being used
public:
	CCoverEvaluatorCloseToEnemy		*m_ce_close;
	CCoverEvaluatorFarFromEnemy		*m_ce_far;
	CCoverEvaluatorBest				*m_ce_best;
	CCoverEvaluatorAngle			*m_ce_angle;
	CCoverEvaluatorSafe				*m_ce_safe;
	CCoverEvaluatorAmbush			*m_ce_ambush;
	CCoverEvaluatorBestByTime		*m_ce_best_by_time;

	// physics support
public:
	CCharacterPhysicsSupport		*m_pPhysics_support;

public:
	bool							m_wounded;

public:
	CAI_Stalker();
	virtual								~CAI_Stalker();

public:
	virtual	CCharacterPhysicsSupport*	character_physics_support()						{ return m_pPhysics_support; }
	virtual	CCharacterPhysicsSupport*	character_physics_support() const				{ return m_pPhysics_support; }
	virtual CPHDestroyable*				ph_destroyable();
	virtual CAttachmentOwner*			cast_attachment_owner()						{ return this; }
	virtual CInventoryOwner*			cast_inventory_owner()						{ return this; }
	virtual CEntityAlive*				cast_entity_alive()						{ return this; }
	virtual CEntity*					cast_entity()						{ return this; }
	virtual CGameObject*				cast_game_object()						{ return this; }
	virtual CPhysicsShellHolder*		cast_physics_shell_holder()						{ return this; }
	virtual CParticlesPlayer*			cast_particles_player()						{ return this; }
	virtual	Feel::Sound*				dcast_FeelSound()						{ return this; }
	virtual CAI_Stalker*				cast_stalker()						{ return this; }
	virtual CCustomMonster*				cast_custom_monster()						{ return this; }
	virtual CScriptEntity*				cast_script_entity()						{ return this; }

public:
	void						init();
	virtual void						Load(LPCSTR	section);
	virtual	void						reinit();
	virtual void						reload(LPCSTR	section);
	virtual void						LoadSounds(LPCSTR section);

	virtual BOOL						net_Spawn(CSE_Abstract* DC);
	virtual void						net_Export(NET_Packet& P);
	virtual void						net_Import(NET_Packet& P);
	virtual void						net_Destroy();
	virtual void						net_Save(NET_Packet& P);
	virtual	BOOL						net_SaveRelevant();
	virtual void						net_Relcase(CObject*	 O);

	//save/load server serialization
	virtual void						save(NET_Packet &output_packet);
	virtual void						load(IReader &input_packet);

	virtual void						UpdateCL();
	virtual void						shedule_Update(u32 dt);
	virtual void						Think();
	virtual void						SelectAnimation(const Fvector& _view, const Fvector& _move, float speed);
	virtual BOOL						UsedAI_Locations();

	virtual void						g_WeaponBones(int &L, int &R1, int &R2);
	virtual void						g_fireParams(const CHudItem* pHudItem, Fvector& P, Fvector& D);
	virtual BOOL						g_State(SEntityState& state) const;
	virtual void						HitSignal(float P, Fvector& vLocalDir, CObject* who, s16 element);
	virtual void						Die(CObject* who);

	virtual void						OnEvent(NET_Packet& P, u16 type);
	virtual void						feel_touch_new(CObject* O);
	virtual void						feel_touch_delete(CObject* O);
	void						on_ownership_reject(CObject*O, bool just_before_destroy);
	virtual void						renderable_Render();
	virtual void						Exec_Look(float dt);
	virtual	void						Hit(SHit* pHDS);
	virtual	void						PHHit(SHit &H);
	virtual BOOL						feel_vision_isRelevant(CObject* who);
	virtual float						Radius() const;
#ifdef DEBUG
	virtual void						OnHUDDraw(CCustomHUD* hud);
	virtual void						OnRender();
	void						debug_text();
	bool						m_dbg_hud_draw;
#endif

	virtual bool						useful(const CItemManager *manager, const CGameObject *object) const;
	virtual	float						evaluate(const CItemManager *manager, const CGameObject *object) const;
	virtual bool						useful(const CEnemyManager *manager, const CEntityAlive *object) const;
	virtual bool						useful(const CDangerManager *manager, const CDangerObject &object) const;

	// PDA && Dialogs
	//	virtual void						ReceivePdaMessage					(u16 who, EPdaMsg msg, shared_str info_id);
	virtual void						UpdateAvailableDialogs(CPhraseDialogManager* partner);

	// scripts
	virtual CWeapon						*GetCurrentWeapon() const;
	virtual u32							GetWeaponAmmo() const;
	//	virtual CInventoryItem				*GetCurrentEquipment	() const; <- moved to InventoryOwner::GetCurrentOutfit
	virtual CInventoryItem				*GetMedikit() const;
	virtual CInventoryItem				*GetFood() const;
	virtual	bool						bfAssignMovement(CScriptEntityAction			*tpEntityAction);
	virtual	bool						bfAssignWatch(CScriptEntityAction			*tpEntityAction);
	virtual	void						ResetScriptData(void					*P = 0);
	virtual	bool						bfAssignObject(CScriptEntityAction			*tpEntityAction);
	virtual	bool						bfAssignAnimation(CScriptEntityAction			*tpEntityAction);

	// physics
	virtual u16							PHGetSyncItemsNumber()			{ return inherited::PHGetSyncItemsNumber(); }
	virtual CPHSynchronize*				PHGetSyncItem(u16 item)	{ return inherited::PHGetSyncItem(item); }
	virtual void						PHUnFreeze()			{ return inherited::PHUnFreeze(); }
	virtual void						PHFreeze()			{ return inherited::PHFreeze(); }

	// miscellanious functions
	void						DropItemSendMessage(CObject *O);
	bool						bfCheckForNodeVisibility(u32 dwNodeID, bool bIfRyPick = false);
	virtual	ALife::ERelationType 		tfGetRelationType(const CEntityAlive *tpEntityAlive) const;
	virtual const SRotation				Orientation() const;
	virtual	const MonsterSpace::SBoneRotation &head_orientation() const;

	//InventoryOwner stuff
	virtual bool						CanPutInSlot(PIItem item, u32 slot)		{ return(slot != OUTFIT_SLOT) && (slot != PDA_SLOT); };

	//////////////////////////////////////////////////////////////////////////
	// action/evaluators support functions
	//////////////////////////////////////////////////////////////////////////
public:
	virtual void						OnItemTake(CInventoryItem *inventory_item);
	virtual void						OnItemDrop(CInventoryItem *inventory_item);
	bool						item_to_kill();
	bool						item_can_kill();
	bool						remember_item_to_kill();
	bool						remember_ammo();
	bool						ready_to_kill();
	bool						ready_to_detour();
	bool						panic();
	IC		float						enemy_danger() const;
	float						torso_armor() const;
	bool						retreating() const;
	bool						frighten(StalkerSpace::EFright fright);	// true if he shows it, then for a second or two he does nothing else
	void						calm_down();
	bool						frightened() const;
	bool						should_cower() const;	// the one who hides in a pose only stays there longer
	IC		StalkerSpace::EFright		fright() const;
	void						update_stance();
	IC		StalkerSpace::EStance		stance() const;
	bool						outmatched() const;			// his enemies are too strong for him
	bool						afraid_of_monster() const;
	bool						avoids_enemy() const;		// he does not attack such a man first, he hides and lets him pass
	bool						enemies_see_me() const;
	bool						sees_me(const CEntityAlive &enemy) const;
	bool						steals_up() const;			// to an enemy who has not noticed him, he does not run
	bool						keeps_weapon() const;		// a change would be heard
	bool						watched_by(const CEntityAlive &enemy) const;	// as he feels it, the enemy may not see him yet
	bool						should_drop_back(const CEntityAlive &enemy) const;	// into the dark, from the one who has noticed him
	StalkerSpace::SStealthStyle	stealth_style() const;
	float						stealth_speed() const;		// a part of the usual one
	bool						enemy_near() const;
	bool						hit_lately() const;
	bool						exposed() const;
	bool						under_fire() const;
	xr_vector<Fvector>			flee_positions() const;
	bool						sniper() const;
	bool						machine_gunner() const;
	bool						grenadier() const;
	bool						shotgunner() const;
	const StalkerSpace::SRangeStyle	&range_style() const;		// of his main weapon
	StalkerSpace::SRange		range() const;
	bool						comes_closer(const Fvector &enemy_position) const;	// it is too far for his weapon
	bool						hunts() const;				// a man who is much weaker than he and hides
	bool						keeps_away(const Fvector &enemy_position) const;	// it is too near
	float						shot_distance() const;		// the one with a shotgun waits till the enemy is so near
	bool						enemy_distracted() const;
	bool						waits_for_enemy() const;
	bool						good_shot(u32 start_time) const;
	bool						keeps_enemy() const;		// while he hides from him in a pose
	bool						should_change_place(u32 start_time) const;	// he is at this place since then
	bool						should_dash(u32 start_time) const;
	bool						experienced_sniper() const;
	bool						undiscovered() const;
	void						update_discovery();
	void						notice_torch();
	Fvector						expected_place(const MemorySpace::CMemoryInfo &enemy);	// to look at while the enemy is out of sight
	void						update_ambush();
	bool						lies_in_wait() const;		// for an enemy who does not know of him, see update_ambush
	bool						should_sacrifice() const;	// himself, with the enemies beside him
	void						sacrifice(u32 fuse_time);
	bool						springs_ambush() const;		// he comes out and fires at once
	IC		u32							shot_count() const;
	float						suppression() const;
	bool						suppressed() const;
	void						on_bullet_near(float power);
	void						on_friend_bullet_near();
	void						on_weapon_reload();
	void						update_best_item_info();
	void						update_best_item_info_impl();
	float						evaluate(const CInventoryItem *item) const;
	float						clumsiness(const CWeapon &weapon) const;
	float						recoil() const;
	float						weapon_dispersion_factor(const CWeapon &weapon, float recoil) const;
	virtual float						GetWeaponAccuracy() const;
	virtual float						step_volume() const;
	virtual float						weapon_delay(const CWeapon &weapon) const;
	virtual float						missile_delay(u32 state) const;
	virtual Fvector						weapon_shift(const CWeapon &weapon) const;
	virtual bool						unlimited_ammo();
	virtual	void						spawn_supplies();
	IC		CAgentManager				&agent_manager() const;

	virtual bool						human_being() const
	{
		return							(true);
	}

	bool						undetected_anomaly();
	bool						inside_anomaly();
	bool						IsGhost() { return m_bIsGhost; };

private:
	bool				m_can_kill_member;
	u32					m_can_kill_member_time;		// since when a friend is in the way
	u32					m_shot_count;				// from the place that he has now
	float				m_discovery;				// how sure the actor is that the sniper is there, from 0 to 1
	u32					m_discovery_time;			// when he was sure last, 0 : never
	u32					m_torch_light_time;			// since when the torch of the actor shines on him, 0 : it does not
	u32					m_ambush_time;				// not before that he lies in wait again
	u32					m_ambush_end_time;
	u32					m_spring_end_time;
	float				m_ambush_distance;			// so near he lets him come
	u32					m_expected_time;			// till then he does not think again where the enemy will come from
	Fvector				m_expected_for;				// where that one was
	Fvector				m_expected_place;			// the same if nothing is between them
	bool				m_can_kill_enemy;
	float				m_pick_distance;
	u32					m_pick_frame_id;
	collide::rq_results	rq_storage;

private:
	float						fear_value() const;
	float						calc_enemy_danger() const;
	StalkerSpace::EStance		choose_stance() const;
	bool						provoked() const;
	bool						worth_grenade(const CWeapon &launcher, const CEntityAlive &enemy, const Fvector &position) const;
	bool						can_launch_at(const CWeapon &launcher, const CEntityAlive &enemy) const;
	bool						launch_failed() const;		// from here, not long ago
	bool						find_launch_target(const CWeapon &launcher, const CEntityAlive &enemy, Fvector &enemy_position, Fvector &result) const;
	bool						find_launch_place(const CWeapon &launcher, const CEntityAlive &enemy, const Fvector &enemy_position, const Fvector &target);
	void						add_danger_location(const Fvector &position, float radius);
	void						can_kill_entity(const Fvector &position, const Fvector &direction, float distance, collide::rq_results& rq_storage);
	void						can_kill_entity_from(const Fvector &position, Fvector direction, float distance);
	bool						can_kill_member(const Fvector &position, const Fvector &direction, float distance) const;
	void						update_can_kill_info();

public:
	bool						can_kill_member();
	bool						can_kill_member(const Fvector &position, float radius, float time = 0.f) const;
	bool						can_kill_member_by_grenade(const Fvector &position, float radius, float time) const;
	bool						can_kill_member_by_throw(const CGrenade &grenade, const Fvector &position) const;
	bool						can_kill_member_from(const Fvector &position, const Fvector &enemy_position) const;
	bool						fire_blocked();
	bool						can_kill_enemy();
	float						pick_distance();
	IC		float						start_pick_distance() const;
	bool						fire_make_sense();
	bool						steps_back() const;
	bool						hip_fire_mode() const;
	void						update_hip_fire_mode();
	bool						looked_out() const;
	u32							combat_action_id() const;	// -1 if he does not fight
	const CStalkerActionBase	*combat_action(u32 action_id) const;
	const CStalkerCombatActionSmartCover	*smart_cover_action() const;

	bool						can_start_melee();
	bool						should_attack_melee();
	bool						should_attack_close();
	bool						thinks_of_thing(const CObject &thing) const;
	bool						can_fire_at_thing(const CExplosiveItem &thing) const;
	const CExplosiveItem		*target_thing();
	CExplosiveItem				*thing_to_watch() const;	// he waits for the moment to fire at it, 0 when it burns
	void						watch_thing(const CPhysicsShellHolder &thing);
	void						remember_explosive_thing(const CGameObject &thing) const;

	float						kick_speed(const CPhysicsShellHolder &thing) const;
	bool						shoves_things() const;		// he has no mind for covers, he sends all that lies before him at the enemy
	bool						reaches_thing(const CPhysicsShellHolder &thing) const;
	bool						find_kick(const CPhysicsShellHolder &thing, CKick &result) const;
	bool						should_kick_thing();
	CPhysicsShellHolder			*thing_to_kick() const;
	MotionID					kick_animation(u32 slot) const;
	void						on_kick_completed(bool kicked);

	bool						should_search_body();
	CAI_Stalker					*body_to_search() const;
	void						on_search_completed();

	bool						find_ledge();
	bool						safe_on_ledge() const;		// of all whom he fights only the one that leaps gets him there
	IC		const smart_cover::hurdle	&ledge() const;
	void						on_climb_completed();

	void						push_things();

	bool						attacks_close() const;
	u32							max_close_shot_count() const;	// from one place, then he disappears
	const CCoverPoint			*find_close_cover(const CEntityAlive &enemy, float min_step) const;
	void						on_close_attack_completed();
	bool						enemy_reached(const CEntityAlive &enemy) const;
	CWeapon						*melee_weapon() const;
	u32							melee_slot() const;
	MotionID					melee_animation(StalkerSpace::EMeleeAnimation animation, u32 slot) const;
	// the first of them that has room, or the one that goes on for the longest time; he turns for it by so much at the most
	MotionID					find_motion(const xr_vector<MotionID> &motions, float max_turn, const CObject *ignore_object = 0);
	IC		float						melee_hit_power() const;
	IC		float						melee_shove_impulse() const;
	IC		float						melee_stun_power() const;
	void						on_melee_completed();
	void						on_shove(const Fvector &direction, float impulse);

	CGrenade					*splinter_grenade() const;
	CGrenade					*smoke_grenade() const;
	void						take_grenade(CGrenade &grenade);
	CInventoryItem				*medkit() const;
	bool						can_search_body(const CAI_Stalker &body) const;
	xr_vector<CInventoryItem*>	useful_loot(const CAI_Stalker &body) const;

	static const StalkerSpace::SLaunchStyle	&launch_style(const CWeapon &launcher);
	static float				launch_min_distance(const CWeapon &launcher);	// nearer he kills himself, or the grenade is not armed yet
	CWeapon						*grenade_launcher() const;	// that he can fire from, 0 if he has no grenades for it
	bool						ready_to_launch() const;
	bool						should_launch_grenade();
	void						on_grenade_launched();
	void						on_launch_completed(u32 count);
	bool						find_launch(CWeapon &launcher);
	bool						launch_blocked();
	Fvector						launch_position() const;		// of the grenade, as he stands now
	Fvector						launch_direction(const Fvector &position) const;
	IC		CLaunch						&launch();
	IC		bool						prepares_launch() const;	// from the choice of the place to the last shot
	IC		bool						launches() const;
	bool						can_give_sign() const;	// nobody sees him, he stands still and his left hand is free
	bool						launches_rocket() const;	// he stands in the open for it

	virtual	void						stun(float power, const Fvector &position);
	bool						should_kneel() const;
	bool						should_grope() const;	// a novice in thick smoke covers his eyes with his hand, and after a while again
	bool						makes_use_of_smoke() const;	// he knows where the enemy is, and the enemy does not know where he goes
	bool						seize(const Fvector &position, LPCSTR motion);
	IC		bool						seized() const;
	IC		const MotionID				&seize_motion() const;
	bool						drag(const Fvector &collar, float time_delta);
	IC		const CDraggedBody			*dragged_body() const;	// 0 : nobody drags him
	void						find_collar(Fvector &position, Fvector &direction) const;
	const CCoverPoint			*find_drag_cover(const CAI_Stalker &wounded) const;
private:
	bool						waits_for_drag() const;
	void						place_dragged_body();
	void						update_drag(float time_delta);
	void						update_seize();
	void						remember_blow(const Fvector &position);

public:
	virtual LPCSTR						Name() const;
	virtual BOOL						feel_touch_contact(CObject* O);
	virtual BOOL						feel_touch_on_contact(CObject* O);

	//флаги, какие действия совершал актер по отношению к сталкеру
	//(помог, атаковал и т.д.)
	Flags32								m_actor_relation_flags;

	// ALife
private:
	struct CTradeItem {
		CInventoryItem					*m_item;
		ALife::_OBJECT_ID				m_owner_id;
		ALife::_OBJECT_ID				m_new_owner_id;

		IC					CTradeItem(
			CInventoryItem		*item,
			ALife::_OBJECT_ID	owner_id,
			ALife::_OBJECT_ID	new_owner_id
			)
		{
			m_item = item;
			m_owner_id = owner_id;
			m_new_owner_id = new_owner_id;
		}

		IC	bool			operator<	(const CTradeItem &trade_item) const;
		IC	bool			operator==	(u16 id) const;
	};

private:
	CGameObject							*m_trader_game_object;
	CInventoryOwner						*m_current_trader;
	xr_vector<CTradeItem>				m_temp_items;
	u32									m_total_money;
	bool								m_sell_info_actuality;
	bool								m_can_select_weapon;
public:
	bool								can_select_weapon() { return m_can_select_weapon; };
	void								can_select_weapon(bool can) { m_can_select_weapon = can; };
	bool						can_take(CInventoryItem const * item);

protected:
	u32							fill_items(CInventory &inventory, CGameObject *old_owner, ALife::_OBJECT_ID new_owner_id);

	IC		void						buy_item_virtual(CTradeItem &item);
	void						attach_available_ammo(CWeapon *weapon);
	void						choose_food();
	void						choose_weapon(ALife::EWeaponPriorityType weapon_priority_type);
	void						choose_medikit();
	void						choose_detector();
	void						choose_equipment();

	void						select_items();
	void						transfer_item(CInventoryItem *item, CGameObject *old_owner, CGameObject *new_owner);

	void						update_sell_info();
	bool						tradable_item(CInventoryItem *inventory_item, const u16 &current_owner_id);
	bool						can_sell(CInventoryItem  const * item);

	bool						non_conflicted(const CInventoryItem *item, const CWeapon *new_weapon) const;
	bool						enough_ammo(const CWeapon *new_weapon) const;
	bool						conflicted(const CInventoryItem *item, const CWeapon *new_weapon, bool new_wepon_enough_ammo, int new_weapon_rank) const;
	void						update_conflicted(CInventoryItem *item, const CWeapon *new_weapon);
	void						remove_personal_only_ammo(const CInventoryItem *item);
	void						on_after_take(const CGameObject *object);
	virtual bool					AllowItemToTrade(CInventoryItem const * item, EItemPlace place) const;
public:
	IC		CStalkerAnimationManager	&animation() const;
	IC		CStalkerPlanner				&brain() const;
	IC		CSightManager				&sight() const;

private:
	CStalkerSoundDataVisitor			*m_sound_user_data_visitor;

protected:
	virtual CSound_UserDataVisitor		*create_sound_visitor();
	virtual CMemoryManager				*create_memory_manager();
	virtual CMovementManager			*create_movement_manager();

public:
	IC		CStalkerMovementManager		&movement() const;
	virtual DLL_Pure					*_construct();

private:
	IC		bool						frame_check(u32 &frame);
	virtual bool						natural_weapon() const { return false; }
	virtual bool						natural_detector() const { return false; }
	virtual bool						use_center_to_aim() const;
	void						process_enemies();

private:
	bool								m_group_behaviour;
	bool								m_bIsGhost;
public:
	IC		bool						group_behaviour() const;
	virtual	void						update_range_fov(float &new_range, float &new_fov, float start_range, float start_fov);
	void __stdcall				update_object_handler();
	bool						zoom_state() const;
	StalkerSpace::EGrenadeMistake	grenade_mistake(const CObject *grenade) const;
	IC		float						grenade_alarm_distance() const;	// so far he hears a comrade who cries of it
	void						notice_grenade(const CEntityAlive *initiator, const CGameObject *grenade) const;
	void						react_on_grenades();
	const CObject				*grenade() const;
	Fvector						grenade_position() const;
	float						grenade_time() const;
	float						grenade_radius() const;
	bool						believes_in_grenade() const;
	bool						hears_grenade_alarm() const;
	void						react_on_member_death();
	bool						member_death_noticed(const CAI_Stalker *member) const;
	u32							last_member_death_time() const;
private:
	CWeaponShotEffector					*m_weapon_shot_effector;
	s32									m_weapon_shot_random_seed;

public:
	virtual	void						on_weapon_shot_start(CWeapon *weapon);
	virtual	void						on_weapon_shot_update();
	virtual	void						on_weapon_shot_stop();
	virtual	void						on_weapon_shot_remove(CWeapon *weapon);
	virtual	void						on_weapon_hide(CWeapon *weapon);
	IC		CWeaponShotEffector			&weapon_shot_effector() const;
	IC		Fvector						weapon_shot_effector_direction(const Fvector &current) const;
	virtual void						UpdateCamera();
	virtual	bool						can_attach(const CInventoryItem *inventory_item) const;
	// because we don't want to use this feature for stalkers
	virtual	bool						use_simplified_visual() const { return false; } //(already_dead());};
#ifdef DEBUG
	void						debug_planner(const script_planner *planner);
#endif

private:
	u32				m_pstl_min_queue_size_far;
	u32				m_pstl_max_queue_size_far;
	u32				m_pstl_min_queue_interval_far;
	u32				m_pstl_max_queue_interval_far;

	u32				m_pstl_min_queue_size_medium;
	u32				m_pstl_max_queue_size_medium;
	u32				m_pstl_min_queue_interval_medium;
	u32				m_pstl_max_queue_interval_medium;

	u32				m_pstl_min_queue_size_close;
	u32				m_pstl_max_queue_size_close;
	u32				m_pstl_min_queue_interval_close;
	u32				m_pstl_max_queue_interval_close;


	u32				m_shtg_min_queue_size_far;
	u32				m_shtg_max_queue_size_far;
	u32				m_shtg_min_queue_interval_far;
	u32				m_shtg_max_queue_interval_far;

	u32				m_shtg_min_queue_size_medium;
	u32				m_shtg_max_queue_size_medium;
	u32				m_shtg_min_queue_interval_medium;
	u32				m_shtg_max_queue_interval_medium;

	u32				m_shtg_min_queue_size_close;
	u32				m_shtg_max_queue_size_close;
	u32				m_shtg_min_queue_interval_close;
	u32				m_shtg_max_queue_interval_close;


	u32				m_snp_min_queue_size_far;
	u32				m_snp_max_queue_size_far;
	u32				m_snp_min_queue_interval_far;
	u32				m_snp_max_queue_interval_far;

	u32				m_snp_min_queue_size_medium;
	u32				m_snp_max_queue_size_medium;
	u32				m_snp_min_queue_interval_medium;
	u32				m_snp_max_queue_interval_medium;

	u32				m_snp_min_queue_size_close;
	u32				m_snp_max_queue_size_close;
	u32				m_snp_min_queue_interval_close;
	u32				m_snp_max_queue_interval_close;


	u32				m_mchg_min_queue_size_far;
	u32				m_mchg_max_queue_size_far;
	u32				m_mchg_min_queue_interval_far;
	u32				m_mchg_max_queue_interval_far;

	u32				m_mchg_min_queue_size_medium;
	u32				m_mchg_max_queue_size_medium;
	u32				m_mchg_min_queue_interval_medium;
	u32				m_mchg_max_queue_interval_medium;

	u32				m_mchg_min_queue_size_close;
	u32				m_mchg_max_queue_size_close;
	u32				m_mchg_min_queue_interval_close;
	u32				m_mchg_max_queue_interval_close;


	u32				m_auto_min_queue_size_far;
	u32				m_auto_max_queue_size_far;
	u32				m_auto_min_queue_interval_far;
	u32				m_auto_max_queue_interval_far;

	u32				m_auto_min_queue_size_medium;
	u32				m_auto_max_queue_size_medium;
	u32				m_auto_min_queue_interval_medium;
	u32				m_auto_max_queue_interval_medium;

	u32				m_auto_min_queue_size_close;
	u32				m_auto_max_queue_size_close;
	u32				m_auto_min_queue_interval_close;
	u32				m_auto_max_queue_interval_close;

	//	float			m_pstl_queue_fire_dist_close;
	float			m_pstl_queue_fire_dist_med;
	float			m_pstl_queue_fire_dist_far;

	//	float			m_shtg_queue_fire_dist_close;
	float			m_shtg_queue_fire_dist_med;
	float			m_shtg_queue_fire_dist_far;

	//	float			m_snp_queue_fire_dist_close;
	float			m_snp_queue_fire_dist_med;
	float			m_snp_queue_fire_dist_far;

	//	float			m_mchg_queue_fire_dist_close;
	float			m_mchg_queue_fire_dist_med;
	float			m_mchg_queue_fire_dist_far;

	//	float			m_auto_queue_fire_dist_close;
	float			m_auto_queue_fire_dist_med;
	float			m_auto_queue_fire_dist_far;
public:
	IC		u32							pstl_min_queue_size_far() const;
	IC		u32							pstl_max_queue_size_far() const;
	IC		u32							pstl_min_queue_interval_far() const;
	IC		u32							pstl_max_queue_interval_far() const;

	IC		u32							pstl_min_queue_size_medium() const;
	IC		u32							pstl_max_queue_size_medium() const;
	IC		u32							pstl_min_queue_interval_medium() const;
	IC		u32							pstl_max_queue_interval_medium() const;

	IC		u32							pstl_min_queue_size_close() const;
	IC		u32							pstl_max_queue_size_close() const;
	IC		u32							pstl_min_queue_interval_close() const;
	IC		u32							pstl_max_queue_interval_close() const;


	IC		u32							shtg_min_queue_size_far() const;
	IC		u32							shtg_max_queue_size_far() const;
	IC		u32							shtg_min_queue_interval_far() const;
	IC		u32							shtg_max_queue_interval_far() const;

	IC		u32							shtg_min_queue_size_medium() const;
	IC		u32							shtg_max_queue_size_medium() const;
	IC		u32							shtg_min_queue_interval_medium() const;
	IC		u32							shtg_max_queue_interval_medium() const;

	IC		u32							shtg_min_queue_size_close() const;
	IC		u32							shtg_max_queue_size_close() const;
	IC		u32							shtg_min_queue_interval_close() const;
	IC		u32							shtg_max_queue_interval_close() const;


	IC		u32							snp_min_queue_size_far() const;
	IC		u32							snp_max_queue_size_far() const;
	IC		u32							snp_min_queue_interval_far() const;
	IC		u32							snp_max_queue_interval_far() const;

	IC		u32							snp_min_queue_size_medium() const;
	IC		u32							snp_max_queue_size_medium() const;
	IC		u32							snp_min_queue_interval_medium() const;
	IC		u32							snp_max_queue_interval_medium() const;

	IC		u32							snp_min_queue_size_close() const;
	IC		u32							snp_max_queue_size_close() const;
	IC		u32							snp_min_queue_interval_close() const;
	IC		u32							snp_max_queue_interval_close() const;

	IC		u32							mchg_min_queue_size_far() const;
	IC		u32							mchg_max_queue_size_far() const;
	IC		u32							mchg_min_queue_interval_far() const;
	IC		u32							mchg_max_queue_interval_far() const;

	IC		u32							mchg_min_queue_size_medium() const;
	IC		u32							mchg_max_queue_size_medium() const;
	IC		u32							mchg_min_queue_interval_medium() const;
	IC		u32							mchg_max_queue_interval_medium() const;

	IC		u32							mchg_min_queue_size_close() const;
	IC		u32							mchg_max_queue_size_close() const;
	IC		u32							mchg_min_queue_interval_close() const;
	IC		u32							mchg_max_queue_interval_close() const;


	IC		u32							auto_min_queue_size_far() const;
	IC		u32							auto_max_queue_size_far() const;
	IC		u32							auto_min_queue_interval_far() const;
	IC		u32							auto_max_queue_interval_far() const;

	IC		u32							auto_min_queue_size_medium() const;
	IC		u32							auto_max_queue_size_medium() const;
	IC		u32							auto_min_queue_interval_medium() const;
	IC		u32							auto_max_queue_interval_medium() const;

	IC		u32							auto_min_queue_size_close() const;
	IC		u32							auto_max_queue_size_close() const;
	IC		u32							auto_min_queue_interval_close() const;
	IC		u32							auto_max_queue_interval_close() const;

	//	IC		float						pstl_queue_fire_dist_close		() const;
	IC		float						pstl_queue_fire_dist_med() const;
	IC		float						pstl_queue_fire_dist_far() const;

	//	IC		float						shtg_queue_fire_dist_close		() const;
	IC		float						shtg_queue_fire_dist_med() const;
	IC		float						shtg_queue_fire_dist_far() const;

	//	IC		float						snp_queue_fire_dist_close		() const;
	IC		float						snp_queue_fire_dist_med() const;
	IC		float						snp_queue_fire_dist_far() const;

	//	IC		float						mchg_queue_fire_dist_close		() const;
	IC		float						mchg_queue_fire_dist_med() const;
	IC		float						mchg_queue_fire_dist_far() const;

	//	IC		float						auto_queue_fire_dist_close		() const;
	IC		float						auto_queue_fire_dist_med() const;
	IC		float						auto_queue_fire_dist_far() const;
public:
	typedef fastdelegate::FastDelegate<void(const CCoverPoint *, const CCoverPoint *)>	on_best_cover_changed_delegate;
	typedef	fastdelegate::FastDelegate<bool(SHit const*)>								HitCallback;

private:
	typedef xr_vector<on_best_cover_changed_delegate>	cover_delegates;

private:
	cover_delegates						m_cover_delegates;
	const CCoverPoint					*m_best_cover;
	float								m_best_cover_value;
	bool								m_best_cover_actual;
	Fvector								m_left_cover_position;		// the place that he has given up last
	u32									m_left_cover_time;
	bool								m_best_cover_can_try_advance;
	const CCoverPoint					*m_best_cover_advance_cover;
	smart_cover::loophole				m_best_loophole;
	const CCoverPoint					*m_best_loophole_cover;		// the cover and the enemy it was looked for
	Fvector								m_best_loophole_enemy_position;
	smart_cover::hurdle					m_hurdle;
	u32									m_last_jump_time;
	u32									m_last_roll_time;

public:
	const CCoverPoint			*find_best_cover(const Fvector &position_to_cover_from);
	const CCoverPoint			*find_retreat_cover(const Fvector &position_to_retreat_from);
	const CCoverPoint			*find_detour_cover(const Fvector &position_to_detour, const Fvector &direction);
	const CCoverPoint			*find_escape_cover(const Fvector &position_to_escape_from);
	const CCoverPoint			*find_approach_cover(const Fvector &enemy_position, float max_enemy_distance);
	const CCoverPoint			*find_dark_cover(const Fvector &enemy_position, float min_step, float max_step);
	CCoverPoint					find_escape_place(const Fvector &position_to_escape_from);
	CCoverPoint					find_stray_place(const Fvector &position_to_escape_from) const;

private:
	bool						thinks_of_covers() const;
	bool						thinks_of_jumps() const;
	bool						can_roll() const;
	bool						can_use_smart_covers() const;
	float						open_back(const CCoverPoint &cover, const Fvector &enemy_position, const xr_vector<const CAI_Stalker*> &comrades) const;
	float						sniper_value(const Fvector &position, const Fvector &enemy_position) const;
	bool						can_lie_down() const;
	smart_cover::loophole		find_loophole(const Fvector &position, const Fvector &position_to_cover_from) const;
	const CCoverPoint			*find_best_smart_cover(const Fvector &position_to_cover_from);
	bool						can_use_monster_covers(const Fvector &position_to_cover_from) const;
	const CCoverPoint			*find_best_monster_cover(const Fvector &position_to_cover_from);
	const CCoverPoint			*find_best_level_cover(const Fvector &position_to_cover_from);
	float						best_cover_value(const Fvector &position_to_cover_from);
	void						compute_enemy_distances(float &minimum_enemy_distance, float &maximum_enemy_distance);
	void						update_best_cover_actuality(const Fvector &position_to_cover_from);
	void						on_best_cover_changed(const CCoverPoint *new_cover, const CCoverPoint *old_cover);

public:
	void						best_cover_invalidate();
	void						best_cover_can_try_advance();
	bool						can_come_closer() const;
	bool						best_cover_exposed() const;
	const CCoverPoint			*best_cover(const Fvector &position_to_cover_from);
	const smart_cover::loophole	*best_loophole(const CCoverPoint &cover, const Fvector &position_to_cover_from);
	CCoverPoint					target_cover() const;
	float						open_part(const Fvector &position) const;
	float						visible_part(const Fvector &position, const Fvector &enemy_position) const;
	xr_vector<const CAI_Stalker*>	comrades() const;
	float						comrades_value(const Fvector &position, const xr_vector<const CAI_Stalker*> &comrades, const xr_vector<CAI_Stalker*> &partners) const;
	bool						find_hurdle();
	bool						find_roll();
	bool						find_cover_hurdle(const CStalkerCombatActionSmartCover &action);
	float						jump_speed() const;
	IC		const smart_cover::hurdle	&hurdle() const;
	void						on_jump_completed();
	IC		CCoverPoint const* const&	current_best_cover() const;

public:
	void						subscribe_on_best_cover_changed(const on_best_cover_changed_delegate &delegate);
	void						unsubscribe_on_best_cover_changed(const on_best_cover_changed_delegate &delegate);

public:
	virtual void						on_enemy_change(const CEntityAlive *enemy);
	virtual	void						on_restrictions_change();
	void						on_cover_blocked(const CCoverPoint *cover);
	void						on_danger_location_add(const CDangerLocation &location);
	void						on_danger_location_remove(const CDangerLocation &location);

public:
	void						wounded(bool value);
	IC		bool						wounded() const;

	// the one who has fallen may fight on from the ground, for his enemies he is no wounded man then
private:
	bool								m_fights_on;
	bool								m_feigns;		// he can fight on, but lies as if he could not
	u32									m_sacrifice_count;	// so many enemies must be beside him before he blows himself up with them, one is enough when he lies wounded; 0 : he never does
	float								m_ground_height;
	Fvector								m_ground_normal;	// under the one who lies, up under the others
	u32									m_hip_fire_time;	// the last time when he had no time to aim

private:
	bool						can_fight_on() const;

public:
	IC		bool						fights_on() const;
	IC		bool						helpless() const;
	bool						helpless(const CRestrictedObject *object) const;

	// the stages of a wound
private:
	float								m_wound_light_health;
	float								m_wound_heavy_health;
	float								m_wound_heavy_bleeding;
	float								m_wound_leg_fall;		// the probability that he falls when his leg is badly wounded
	float								m_wound_light_speed;
	float								m_wound_heavy_speed;
	float								m_wound_light_delay;
	float								m_wound_heavy_delay;
	u32									m_wound_stagger_interval;
	u32									m_wound_recovery_time;
	float								m_wound_recovery_bleeding;
	float								m_wound_help_health;

	StalkerSpace::EWoundStage			m_wound_stage;
	u32									m_wound_stage_time;			// since when
	u32									m_wound_stagger_time;
	bool								m_wound_recovery_enabled;
	u32									m_medkit_time;				// when a comrade has left him one

	// the one who lies crawls away from his enemies, or turns to them and fires
private:
	enum ECrawlMotion {
		eCrawlMotionHeal = u32(0),	// as he lies, see healing_motion
		eCrawlMotionIn,				// he turns on his belly
		eCrawlMotionMove,
		eCrawlMotionTurn,			// to the enemy, on one place
		eCrawlMotionAimIn,			// he takes the weapon in both hands
		eCrawlMotionAim,
		eCrawlMotionFire,
		eCrawlMotionReload,
		eCrawlMotionAimOut,
		eCrawlMotionOut,			// he lies down as he lay
		eCrawlMotionDragIn,			// on his back, somebody drags him by the collar
		eCrawlMotionDrag,			// he holds his wound
		eCrawlMotionDragAim,		// over his feet
		eCrawlMotionDragFire,
		eCrawlMotionDragReload,
		eCrawlMotionDragOut,
		eCrawlMotionNone,
	};

	float								m_wound_crawl_speed;		// of the motion, the hands do not slide
	float								m_wound_crawl_distance;

	ECrawlMotion						m_crawl_motion;
	MotionID							m_crawl_animation;
	u32									m_crawl_pose;
	Fvector								m_crawl_direction;			// to his head, his own coordinates
	Fvector								m_crawl_target;
	float								m_crawl_distance;			// since he fell
	float								m_crawl_yaw;
	u32									m_crawl_time;				// when he goes on, or has to rest. Behind his weapon : the end of a burst or of a pause

private:
	u32							lying_pose() const;
	bool						can_crawl() const;
	bool						find_crawl_target(Fvector &result) const;
	bool						find_fight_target(Fvector &result, u32 max_time) const;
	ECrawlMotion				choose_crawl_motion();
	void						set_crawl_motion(ECrawlMotion motion);
	MotionID					select_crawl_animation(bool &animation_movement_controller);
	void						go_on_crawling();
	void						on_crawl_animation_end();
	Fvector						crawl_direction() const;
	float						turn_crawl(const Fvector &target, float angle);
	void						update_feigning();
	void						lie_along_ground();

	// who lies there may be helpless or only look so
public:
	bool						spares(const CAI_Stalker &wounded) const;				// he leaves him alone
	bool						distrusts(const CAI_Stalker &wounded) const;			// he fires at him as at any enemy and does not come near
	bool						takes_for_wounded(const CAI_Stalker &wounded) const;

private:
	bool						crawl_step(float step);
	bool						crawl(float time_delta);
	void						update_fight();
	void						update_crawl();
	Fvector						fight_direction(const Fvector &position) const;

private:
	void						load_wound_stages(LPCSTR section);
	bool						limb_wounded(u32 left, u32 right) const;
	bool						leg_wounded() const;
	bool						arm_wounded() const;
	StalkerSpace::EWoundStage	calc_wound_stage() const;
	void						update_wound_stage();
	void						update_wound_recovery(float time_delta);

public:
	IC		StalkerSpace::EWoundStage	wound_stage() const;
	IC		u32							wound_stage_time() const;
	bool						limps() const;
	bool						hardly_stands() const;
	float						wound_speed() const;
	float						wound_delay() const;
	IC		void						wound_recovery_enabled(bool value);
	IC		bool						wound_recovery_enabled() const;
	bool						needs_help() const;
	void						on_medkit_given();
	void						recover();
	IC		bool						crawls() const;

	// he heals himself with what he has, hidden behind a cover or as he lies
private:
	enum EHealing {
		eHealingNone = u32(0),		// he does not think of it
		eHealingVain,				// he spends the medicine and it does not help
		eHealingGood,
	};

	float								m_wound_bandage_bleeding;
	float								m_finishing;				// how often its people finish a helpless enemy
	float								m_healing_readiness;		// of his faction, how often its people think of it at all
	EHealing							m_healing;					// what he has decided about a wound
	StalkerSpace::EWoundStage			m_healing_stage;			// of that wound
	u32									m_healing_time;				// till then he does not decide again
	ref_sound							m_healing_sound;

private:
	void						update_healing();
	CInventoryItem				*medicine() const;

public:
	bool						should_heal();
	bool						healing_disturbed() const;
	bool						heals() const;
	MotionID					healing_motion() const;
	void						update_healing_motion(CBlend *blend);
	void						on_healing_started();
	void						on_healing_completed();
	void						on_healing_broken();

	// throwing grenades
private:
	// actuality parameters
	bool								m_throw_actual;
	Fvector								m_computed_object_position;
	Fvector								m_computed_object_direction;
	// target parameters
	Fvector								m_throw_target_position;
	CObject								*m_throw_ignore_object;
	// computed
	Fvector								m_throw_position;
	Fvector								m_throw_velocity;
	// collision prediction
	Fvector								m_throw_collide_position;
	bool								m_throw_enabled;

	u32									m_last_throw_time;
	u32									m_throw_time_interval;
	u32									m_throw_search_time;	// the next one

#ifdef DEBUG
	xr_vector<trajectory_pick>			m_throw_picks;
	xr_vector<Fvector>					m_throw_collide_tris;
#endif // DEBUG

public:
	IC		const bool					&throw_enabled();

private:
	bool								m_can_throw_grenades;

public:
	IC		const bool					&can_throw_grenades() const;
	IC		void						can_throw_grenades(const bool &value);

private:
	bool						throw_check_error(
		float low,
		float high,
		const Fvector &start,
		const Fvector &velocity,
		const Fvector &gravity
		);
	void						check_throw_trajectory(const float &throw_time);
	void						throw_target_impl(const Fvector &position, CObject *throw_ignore_object);
	void						compute_throw_miss(u32 const vertex_id);

public:
	virtual	bool						use_default_throw_force();
	virtual	float						missile_throw_force();
	virtual	bool						use_throw_randomness();
	void						throw_target(const Fvector &position, CObject *throw_ignore_object);
	void						throw_target(const Fvector &position, u32 const vertex_id, CObject *throw_ignore_object);
	IC		const Fvector				&throw_target() const;
	void						update_throw_params();
	bool						should_throw_grenade();
	bool						find_throw_target(const CGrenade &grenade, const Fvector &enemy_position, u32 enemy_vertex_id, CObject *enemy);
	void						on_throw_completed();
	IC		const u32					&last_throw_time() const;

#ifdef DEBUG
public:
	void						dbg_draw_vision();
	void						dbg_draw_visibility_rays();
#endif


	//////////////////////////////////////////////////////////////////////////
	// Critical Wounds
	//////////////////////////////////////////////////////////////////////////	
private:
	virtual void						load_critical_wound_bones();
	virtual bool						critical_wound_external_conditions_suitable();
	virtual void						critical_wounded_state_start();

	void						fill_bones_body_parts(LPCSTR bone_id, const ECriticalWoundType &wound_type);
public:
	typedef xr_vector<float>			CRITICAL_WOUND_WEIGHTS;

private:
	CRITICAL_WOUND_WEIGHTS				m_critical_wound_weights;

public:
	bool						critically_wounded();
	IC		const CRITICAL_WOUND_WEIGHTS&critical_wound_weights() const;

private:
	bool						can_cry_enemy_is_wounded() const;
	void						on_critical_wound_initiator(const CAI_Stalker *critically_wounded);
	void						on_enemy_wounded_or_killed(const CAI_Stalker *wounded_or_killed);
	void						notify_on_wounded_or_killed(CObject *object);
	void						notify_on_wounded_or_killed();
	void						notify_comrades();
	void	xr_stdcall			remove_critical_hit();
	//////////////////////////////////////////////////////////////////////////
private:
	bool	m_registered_in_combat_on_migration;
	int									m_own_squad;	// while he fights in the squad of his comrades, otherwise -1
	int									m_own_group;

public:
	virtual	void						on_before_change_team();
	virtual	void						on_after_change_team();
	void						join_comrades();
	void						tell_comrades();
	bool						has_radio() const;
	bool						hears(const CAI_Stalker &comrade) const;	// what the other one cries to him, by his voice or by radio

public:
	virtual	void						create_anim_mov_ctrl(CBlend *b, Fmatrix *start_pose, bool local_animation);
	virtual	void						destroy_anim_mov_ctrl();

private:
	bool	m_can_select_items;

public:
	IC		float						rank_visibility() const;
	IC		float						rank_hearing() const;
	IC		float						rank_speed() const;
	IC		float						rank_delay() const;
	IC		float						rank_cover() const;
	IC		float						rank_panic() const;
	IC		float						rank_fright() const;
	IC		float						rank_strength() const;
	static	float						rank_strength(u32 rank);	// of an ordinary man of this rank
	static	float						rank_value(float novice, float experienced, float k);	// k : 0 of a novice, 1 of a master
	IC		float						rank_suppression() const;
	IC		float						rank_recovery() const;
	IC		float						rank_last_stand() const;
	IC		float						rank_confusion() const;
	IC		float						rank_grenade() const;
	IC		float						rank_roll() const;
	IC		float						rank_healing() const;
	IC		float						rank_burst() const;
	IC		const u32					&throw_time_interval() const;
	IC		void						throw_time_interval(const u32 &value);

public:
	bool						too_far_to_kill_enemy(const Fvector &position) const;

public:
	virtual	float						shedule_Scale();

private:
	bool	m_sniper_update_rate;
	bool	m_sniper_fire_mode;

public:
	IC		void						sniper_update_rate(bool value);
	IC		bool						sniper_update_rate() const;
	IC		void						sniper_fire_mode(bool value);
	IC		bool						sniper_fire_mode() const;

private:
	shared_str	m_aim_bone_id;

public:
	void						aim_bone_id(shared_str const &bone_id);
	shared_str const			&aim_bone_id() const;
	void						aim_target(Fvector &result, const CGameObject *object);

private:
	HitCallback							m_hit_callback;

public:
	IC		void						hit_callback(HitCallback const &callback);
	void						use_smart_covers_only(bool value);
	bool						use_smart_covers_only() const;

public:
	typedef fastdelegate::FastDelegate<void(Fmatrix&)>							EyeMatrixCallback;

private:
	virtual BOOL						AlwaysTheCrow();

public:
	IC		void						take_items_enabled(bool value);
	IC		bool						take_items_enabled() const;

	IC		void						death_sound_enabled(bool value);
	IC		bool						death_sound_enabled() const;

private:
	bool								m_take_items_enabled;
	bool								m_death_sound_enabled;

public:
	smart_cover::cover const*			get_current_smart_cover();
	smart_cover::loophole const*		get_current_loophole();
	bool								can_fire_right_now();

public:
	typedef xr_vector<CObject*>			ignored_touched_objects_type;
	inline	ignored_touched_objects_type& ignored_touched_objects() { return m_ignored_touched_objects; }
	void						generate_take_event(CObject const* const object) const;

private:
	ignored_touched_objects_type		m_ignored_touched_objects;

public:
	DECLARE_SCRIPT_REGISTER_FUNCTION
};

// a man on his own feet or a beast, as fast as it moves now
Fvector	get_velocity						(const CEntityAlive &entity);

add_to_type_list(CAI_Stalker)
#undef script_type_list
#define script_type_list save_type_list(CAI_Stalker)

#include "ai_stalker_inline.h"