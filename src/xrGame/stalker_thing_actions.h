////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_thing_actions.h
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stalker actions with the things of the level
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "stalker_combat_actions.h"
#include "stalker_property_evaluators.h"
#include "ai/stalker/ai_stalker.h"

class CPhysicsShellHolder;

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionKickThing
//////////////////////////////////////////////////////////////////////////

class CStalkerCombatActionKickThing : public CStalkerCombatActionGlobalAnimation {
protected:
	typedef CStalkerCombatActionGlobalAnimation inherited;

private:
	CAI_Stalker::CKick	m_kick;
	u32					m_slot;				// the weapon in his hands may change before the end
	bool				m_thing_kicked;
	bool				m_enemy_hit;
	float				m_thing_speed;		// a moment ago, it loses it at the enemy
	ref_sound			m_kick_sound;

public:
						CStalkerCombatActionKickThing	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize						();
	virtual void		execute							();
	virtual void		finalize						();

protected:
	virtual MotionID	select_animation				(bool &animation_movement_controller);
	virtual void		on_animation_end				();

private:
			void		approach						(const CPhysicsShellHolder &thing);
			void		start_animation					();
			void		update_animation				(CBlend *blend);
			void		kick							(CPhysicsShellHolder &thing);
			void		play_kick_sound					(const CPhysicsShellHolder &thing);
			void		update_hit						(CPhysicsShellHolder &thing);
			void		watch							();		// how it flies, to fire at it when it is there
			void		complete						();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerCombatActionClimb
//////////////////////////////////////////////////////////////////////////

// He fires at the beasts from a place that they do not reach, there is no AI map there. When they are dead or gone he jumps down to where he has begun
class CStalkerCombatActionClimb : public CStalkerCombatActionJumpOver {
protected:
	typedef CStalkerCombatActionJumpOver inherited;

private:
	enum EState {
		eStateRunUp,
		eStateClimb,
		eStateStay,
		eStateJumpDown,
		eStateDown,				// on the floor again
	};

private:
	EState				m_state;
	u32					m_motion_start_time;
	bool				m_can_jump_down;	// when he looked last

public:
						CStalkerCombatActionClimb	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		execute						();
	virtual void		finalize					();
			bool		up							() const;

protected:
	virtual void		complete					();

private:
			void		run_up						();
			void		stay						();
			void		start_motion				(EState state);
			void		stop_motion					(const Fvector &position);
			bool		turned						(const Fvector &direction) const;
			bool		should_come_down			() const;
			bool		can_jump_down				();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldKickThing
//////////////////////////////////////////////////////////////////////////

class CStalkerPropertyEvaluatorShouldKickThing : public CStalkerPropertyEvaluator {
protected:
	typedef CStalkerPropertyEvaluator inherited;

public:
						CStalkerPropertyEvaluatorShouldKickThing	(CAI_Stalker *object = 0, LPCSTR evaluator_name = "");
	virtual _value_type	evaluate									();
};

//////////////////////////////////////////////////////////////////////////
// CStalkerPropertyEvaluatorShouldClimb
//////////////////////////////////////////////////////////////////////////

class CStalkerPropertyEvaluatorShouldClimb : public CStalkerPropertyEvaluator {
protected:
	typedef CStalkerPropertyEvaluator inherited;

public:
						CStalkerPropertyEvaluatorShouldClimb	(CAI_Stalker *object = 0, LPCSTR evaluator_name = "");
	virtual _value_type	evaluate								();
};
