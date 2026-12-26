#pragma once
#include "../state.h"

// they bite as they run past the enemy, run out and come back from the other side. After Call of Pripyat
template<typename _Object>
class CStateMonsterAttackOnRun : public CState<_Object> {
	typedef CState<_Object>		inherited;

	enum EPhase {
		ePhaseClose,			// to the enemy, a little to the side of him
		ePhasePass,				// past him with the bite
		ePhaseAway				// round him, as far as another run needs
	};

	EPhase				m_phase;
	u32					m_time_phase_started;
	Fvector				m_phase_start_position;

	bool				m_enemy_on_right;		// when he runs past him or round him
	u32					m_time_side_chosen;

	bool				m_can_do_rotation_jump;
	u32					m_time_attack_end;		// 0 if he does not bite

	Fvector				m_target;
	u32					m_target_vertex;

public:
						CStateMonsterAttackOnRun	(_Object *obj);

	virtual	void		initialize				();
	virtual	void		execute					();
	virtual void 		finalize				();
	virtual void 		critical_finalize		();

	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();
	virtual bool		check_control_start_conditions	(ControlCom::EControlType type);

private:
			bool		is_enemy_on_ground		();
			Fvector		get_enemy_predicted_position	();

			void		set_phase				(EPhase phase);
			void		update_phase			();
			void		update_attack			(const Fvector &enemy_position);

			void		select_close_target		(const Fvector &enemy_position);
			void		select_away_target		(const Fvector &enemy_position);
			bool		set_target				(const Fvector &from, u32 from_vertex, const Fvector &target);
			void		stop_attack				();
};

#include "monster_state_attack_on_run_inline.h"
