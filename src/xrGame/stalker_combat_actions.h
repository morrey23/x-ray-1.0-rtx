////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_actions.h
//	Created 	: 25.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker combat action classes
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "stalker_combat_action_base.h"
#include "action_planner_action_script.h"
#include "random32.h"
#include "smart_cover.h"

class CCoverPoint;
class CGameObject;
class CDraggedBody;

namespace MonsterSpace {
	enum EBodyState; 
	enum EMovementType;
}

namespace StalkerSpace {
	enum EMeleeAnimation;
}

//////////////////////////////////////////////////////////////////////////
// CStalkerActionGetItemToKill
//////////////////////////////////////////////////////////////////////////

class CStalkerActionGetItemToKill : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionGetItemToKill	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionMakeItemKilling
//////////////////////////////////////////////////////////////////////////

class CStalkerActionMakeItemKilling : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionMakeItemKilling	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionRetreatFromEnemy
//////////////////////////////////////////////////////////////////////////

class CStalkerActionRetreatFromEnemy : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionRetreatFromEnemy	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();
	virtual _edge_value_type	weight					(const CSConditionState &condition0, const CSConditionState &condition1) const;

private:
	const CCoverPoint	*m_cover;		// of the one who hardly stands, he does not choose another one on the way

private:
			bool		in_order						() const;
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionGetReadyToKill
//////////////////////////////////////////////////////////////////////////

class CStalkerActionGetReadyToKill : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

private:
	MonsterSpace::EBodyState		m_body_state;
	MonsterSpace::EMovementType		m_movement_type;
	bool							m_affect_properties;
	bool							m_enable_enemy_change;
	const CCoverPoint				*m_reload_cover;		// farther off, when the enemy sees the place where he wanted to reload
	u32								m_reload_cover_time;

public:
						CStalkerActionGetReadyToKill(bool affect_properties, CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionKillEnemy
//////////////////////////////////////////////////////////////////////////

class CStalkerActionKillEnemy : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionKillEnemy		(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();

private:
			bool		approach					(const CEntityAlive &enemy);
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionTakeCover
//////////////////////////////////////////////////////////////////////////

class CStalkerActionTakeCover : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

private:
	MonsterSpace::EBodyState		m_body_state;
	float							m_min_run_value;	// of rank_cover, the one who has less walks

public:
						CStalkerActionTakeCover		(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionLookOut
//////////////////////////////////////////////////////////////////////////

class CStalkerActionLookOut : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

private:
	u32					m_last_change_time;
	CRandom32			m_crouch_look_out_random;
	const CCoverPoint	*m_place;					// from which he looks

public:
						CStalkerActionLookOut		(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionHoldPosition
//////////////////////////////////////////////////////////////////////////

class CStalkerActionHoldPosition : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionHoldPosition	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionGetDistance
//////////////////////////////////////////////////////////////////////////

class CStalkerActionGetDistance : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionGetDistance	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionDetourEnemy
//////////////////////////////////////////////////////////////////////////

class CStalkerActionDetourEnemy : public CStalkerActionCombatBase {
private:
	const CCoverPoint	*m_enemy_cover;
	MonsterSpace::EMovementType		m_movement_type;	// near a cover

protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionDetourEnemy	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionPostCombatWait
//////////////////////////////////////////////////////////////////////////

class CStalkerActionPostCombatWait : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionPostCombatWait(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionSuddenAttack
//////////////////////////////////////////////////////////////////////////

class CStalkerActionSuddenAttack : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

private:
	MonsterSpace::EMovementType		m_movement_type;	// near the enemy
	const CCoverPoint				*m_approach_cover;	// the end of the next metres to him, 0 : he goes straight
	float							m_approach_distance;	// from it to the enemy, the next one has to be nearer
	u32								m_approach_time;	// when it was looked for
	const CCoverPoint				*m_dark_cover;		// where he goes back to, 0 : he comes nearer
	u32								m_drop_back_time;
	u32								m_drop_back_count;

private:
			void		approach					(const Fvector &enemy_position, u32 enemy_level_vertex_id);
			bool		drop_back					(const CEntityAlive &enemy, const Fvector &enemy_position);
			float		sure_shot_distance				() const;

public:
						CStalkerActionSuddenAttack	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionKillEnemyIfPlayerOnThePath
//////////////////////////////////////////////////////////////////////////

class CStalkerActionKillEnemyIfPlayerOnThePath : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionKillEnemyIfPlayerOnThePath(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize								();
	virtual void		execute									();
	virtual void		finalize								();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionCriticalHit
//////////////////////////////////////////////////////////////////////////

class CStalkerActionCriticalHit : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerActionCriticalHit	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionThrowGrenade
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionThrowGrenade : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

	ALife::_OBJECT_ID	m_grenade_id;
	bool				m_smoke;
	Fvector				m_target;			// it stays there, wherever the enemy goes, till he shows himself. A smoke grenade always

public:
	CStalkerCombatActionThrowGrenade(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize();
	virtual void		execute();
	virtual void		finalize();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionLaunchGrenade
//////////////////////////////////////////////////////////////////////////

// one deliberate act from the choice of the place to the shot
class CStalkerCombatActionLaunchGrenade : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

private:
	enum EState {
		eStatePrepare,			// hides, takes the launcher or switches to it and loads
		eStateGo,				// a step or two to where the way is free
		eStateAim,
		eStateFire,
		eStateWait,				// a friend is in the way, or it is time to look for the next target
	};

private:
	EState				m_state;
	u32					m_state_start_time;
	u32					m_next_search_time;
	u32					m_count;			// of the grenades that he means to launch
	u32					m_launched_count;
	int					m_ammo_elapsed;		// before the shot

public:
						CStalkerCombatActionLaunchGrenade	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize							();
	virtual void		execute								();
	virtual void		finalize							();

private:
			void		set_state							(EState state);
			void		finish								();
			void		set_weapon_goal						();
			bool		loaded								() const;
			bool		can_go_on							() const;
			bool		aim									();		// true when the barrel looks where it has to
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionAttackClose
//////////////////////////////////////////////////////////////////////////

// with a shotgun he runs up to the enemy, fires from a few metres, steps aside after every shot and disappears
class CStalkerCombatActionAttackClose : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

private:
	Fvector				m_place;			// he fires from there
	Fvector				m_enemy_position;	// when he chose it
	u32					m_last_seen_time;	// of the enemy
	u32					m_shot_count;
	u32					m_left_shot_count;	// then he goes away
	bool				m_fired;

public:
						CStalkerCombatActionAttackClose	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

private:
			bool		arrived							() const;
			bool		can_go_on						() const;
			void		choose_place					(float min_step);
			void		finish							();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionGlobalAnimation
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionGlobalAnimation : public CStalkerActionCombatBase {
protected:
	typedef CStalkerActionCombatBase inherited;

public:
						CStalkerCombatActionGlobalAnimation	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		get_up							();		// for those who lie

	// Nobody changes his mind in the air, and the one who lies gets up first, whatever he wants to do. False : the planner goes on as usual
	static	bool		update_started					(CActionPlannerActionScript<CAI_Stalker> &planner);

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller) = 0;
	virtual void		on_animation_end				();		// looped animations have no end

protected:
			void		bind_global_selector			(bool hand_usage = false);	// true if the left hand leaves the weapon
			void		unbind_global_selector			();
			void		stop_fighting					();		// he stands where he is and forgets what he was doing
			void		tune_blends						(const CBlend &blend, float start_time, float finish_time, float accrue, float speed);
			void		drop_former_blends				(const CBlend &blend);
			void		go_beside						(const CGameObject &body, const Fvector &side, Fvector &position);	// of the one who lies, where his hands reach him
			bool		beside							(const CGameObject &body) const;
			MotionID	check_corps_animation			(u32 slot) const;	// on one knee, his left hand looks over the one who lies before him
};

//////////////////////////////////////////////////////////////////////////
// CStalkerActionHideFromGrenade
//////////////////////////////////////////////////////////////////////////

class CStalkerActionHideFromGrenade : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	enum EState {
		eStateRun,				// or sits behind a cover
		eStateReturn,			// thinks that it is over
		eStateFall,				// on his face, and lies so
		eStateGetUp,
	};

private:
	EState				m_state;
	Fvector				m_grenade_position;	// that he has chosen his place for
	u32					m_confusion_end_time;
	Fvector				m_start_position;	// where he was when it fell
	u32					m_start_vertex_id;
	Fvector				m_fall_start;
	Fvector				m_fall_direction;
	u32					m_lie_end_time;

public:
						CStalkerActionHideFromGrenade	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();
	virtual void		get_up							();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		hesitate						();
			void		hide							();
			void		come_back						();
			void		forget_grenade					();
			bool		fall							();
			void		update_animation				(CBlend *blend);
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionJumpOver
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionJumpOver : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

protected:
	smart_cover::hurdle	m_hurdle;
	u32					m_next_look_time;	// before himself, while he goes along the floor

public:
						CStalkerCombatActionJumpOver	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		complete						();

protected:
			Fvector		direction						() const;
			void		set_destination					(const Fvector &position);
			void		jump							();

private:
			bool		find_hurdle						();
			void		move							(CBlend *blend);
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionAttackMelee
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionAttackMelee : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	StalkerSpace::EMeleeAnimation	m_animation;
	u32					m_slot;				// the weapon in his hands may change before the end
	bool				m_enemy_hit;		// or missed, this time
	u32					m_blow_start_time;
	ref_sound			m_hit_sound;

public:
						CStalkerCombatActionAttackMelee	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		start_animation					();
			void		stop_animation					();
			void		update_animation				(CBlend *blend);

			void		approach						();
			void		hit_enemy						();
			void		shove							(CEntityAlive &enemy, const Fvector &direction);
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionStunned
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionStunned : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	enum EState {
		eStateFall,				// on his knees, his head to the ground
		eStateSway,				// sits so and holds his head
		eStateRise,
	};

private:
	EState				m_state;
	u32					m_slot;				// 1 when there is something in his right hand
	u32					m_sway;				// everybody has his own
	float				m_fall_start_time;

public:
						CStalkerCombatActionStunned		(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);

private:
			MotionID	motion							() const;
			void		update_animation				(CBlend *blend);
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionFrightened
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionBlinded : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	MotionID			m_motion;			// his left hand is before his eyes

public:
						CStalkerCombatActionBlinded		(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionFrightened
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionFrightened : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	enum EState {
		eStateCower,			// bends his knees, one arm over his head, the other before him
		eStateHold,
		eStateRise,
	};

private:
	EState				m_state;
	bool				m_squats;			// the most timid, and the one who was low already : both hands on his head

public:
						CStalkerCombatActionFrightened	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			MotionID	motion							() const;
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionHelpWounded
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionHelpWounded : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	u32					m_slot;				// the weapon in his hands may change before the end
	Fvector				m_position;			// beside the wounded, he does not change it when the enemy moves

public:
						CStalkerCombatActionHelpWounded	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		approach						(const CAI_Stalker &wounded);
			void		start_animation					();
			void		update_animation				(CBlend *blend);
			CInventoryItem	*medkit						() const;	// his own, or that of the wounded
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionDragWounded
//////////////////////////////////////////////////////////////////////////

// He stands at the head of the wounded, takes him by the collar and goes backwards to a place where nobody sees them
class CStalkerCombatActionDragWounded : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	enum EState {
		eStateApproach,
		eStateTake,
		eStateSwing,		// round him, if his feet lie to the cover
		eStateDrag,
		eStateLay,
	};

	enum EHold {			// of the motions
		eHoldBoth,			// his weapon is on his back
		eHoldPistol,		// in the right hand, the left one holds the collar
		eHoldWeapon,
	};

private:
	EState				m_state;
	u32					m_state_time;		// near the wounded : when he has come
	EHold				m_hold;
	Fvector				m_swing_position;
	u32					m_swing_vertex_id;
	float				m_speed;
	float				m_lean;				// so far he bends more than in the motion, radians
	float				m_grip_weight;		// the part of the way from the motion to the collar
	float				m_aim_weight;		// and of the pistol to the enemy
	Fvector				m_aim_direction;	// in the frame of the object

public:
						CStalkerCombatActionDragWounded	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		select_state					(EState state);
			void		complete						(LPCSTR reason);
			void		approach						(const CAI_Stalker &wounded);
			EHold		choose_hold						() const;
			void		prepare_weapon					();
			bool		weapon_ready					() const;
			void		start_animation					();
			EState		choose_way						(const CAI_Stalker &wounded);
			void		go								(const CAI_Stalker &wounded, const Fvector &position, u32 level_vertex_id);
			void		stand							(const CAI_Stalker &wounded);
			void		update_animation				(CBlend *blend);
			float		reach							(const CDraggedBody &body);
			bool		find_pistol_target				(Fvector &direction) const;
			void		update_pistol					(const CBlend &blend, float time_delta);
			void		fire_pistol						();
	static	void		callback_spine					(CBoneInstance *bone);
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionHeal
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionHeal : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	MotionID			m_motion;			// of the medicine that he has begun with

public:
						CStalkerCombatActionHeal		(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		start_animation					();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionSearchBody
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionSearchBody : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	u32					m_slot;				// the weapon in his hands may change before the end
	Fvector				m_position;			// beside the body

public:
						CStalkerCombatActionSearchBody	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionSmartCover
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionSmartCover : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	enum EState {
		eStateEnter,			// comes to the wall and turns as the pose needs
		eStateIdle,
		eStateReload,
		eStateIdle2Look,		// from here to the end of a throw he shows himself, the rest of a burst comes while he hides
		eStateLookout,
		eStateLook2Idle,
		eStateIdle2Fire,
		eStateFire,
		eStateFire2Idle,
		eStateIdle2Blind,		// only the weapon comes out, he does not look where he fires
		eStateBlind,
		eStateBlind2Idle,
		eStateThrowStart,		// the hand goes to the belt
		eStateThrow,			// the grenade flies at the end
		eStateThrowEnd,
		eStateDetour,			// leaves the cover to go round the enemy while the others fire
		eStateLieDown,			// after he has entered, if the pose needs no wall
		eStateGetUp,			// before he leaves it
	};

private:
	smart_cover::loophole	m_loophole;
	EState				m_state;
	u32					m_state_start_time;
	u32					m_state_end_time;	// of idle, look, both kinds of fire and reload, the others last as long as their animations or a step
	u32					m_last_shot_count;	// of a sniper, then he hides
	u32					m_blind_fire_time;	// when he who does not dare to lean out thinks of it

public:
						CStalkerCombatActionSmartCover	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();
			bool		stays							() const;	// whatever else he could do now
			bool		looked_out						() const;
			bool		fires_blindly					() const;
			bool		can_throw_grenade				() const;	// and does not leave the pose
			void		settle							() const;	// in every frame
			bool		can_give_sign					() const;
			Fvector		throw_position					() const;
			bool		destination						(Fvector &result) const;	// where he goes when he has given the pose up, false : he stays or nobody knows
			bool		find_hurdle						(smart_cover::hurdle &result) const;	// his own cover, if he can leave the pose by a jump
	virtual void		get_up							();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		set_state						(EState state);
			void		enter							();
			void		move							(CBlend *blend);
			void		update_animation				(CBlend *blend);
			void		throw_grenade					();
			bool		can_fire_blindly				() const;
			bool		try_to_fire_blindly				();
			void		setup_sight						();
			void		play_hide_sound					();

			void		update_state					();
			void		assign_bone_callbacks			();
			MotionID	motion							(LPCSTR action) const;	// of the pose, it may have none
};

#include "stalker_combat_actions_inline.h"