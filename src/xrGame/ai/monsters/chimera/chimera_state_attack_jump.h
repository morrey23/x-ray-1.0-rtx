#pragma once
#include "../state.h"

// she leaps at the enemy and hurts him on the way, runs out, goes round him, leaps past him, behind his back above all, and at him again. After Call of Pripyat
template<typename _Object>
class	CStateChimeraAttackJump : public CState<_Object> {
	typedef CState<_Object>		inherited;

	enum EPhase {
		ePhaseMove,				// round him
		ePhaseAimEnemy,			// turns to him, waits if he does not see her behind him
		ePhaseAimPoint,			// turns to the place beside him where she comes down
		ePhaseJump
	};

	EPhase				m_phase;
	u32					m_time_phase_started;

	Fvector				m_target;				// where she goes or comes down
	u32					m_target_vertex;

	bool				m_move_left;
	u32					m_time_side_chosen;

	u32					m_jumps_count;			// so many at him, so many past him
	u32					m_time_last_jump;
	u32					m_time_next_jump;
	u32					m_time_next_start;

public:
						CStateChimeraAttackJump	(_Object *obj);

	virtual	void		initialize				();
	virtual	void		execute					();
	virtual void 		finalize				();
	virtual void 		critical_finalize		();

	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();
	virtual bool		check_control_start_conditions	(ControlCom::EControlType type);

private:
			bool		is_unseen_behind		();
			bool		is_waiting				();

			void		set_phase				(EPhase phase);
			void		update_phase			();
			void		start_jump				(u32 delay);

			bool		select_jump_at_enemy	();
			bool		select_jump_past_enemy	();
			void		select_move_target		();
			bool		set_target				(float yaw, float radius);
};

#include "chimera_state_attack_jump_inline.h"
