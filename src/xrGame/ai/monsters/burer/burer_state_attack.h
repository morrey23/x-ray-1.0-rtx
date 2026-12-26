#pragma once
#include "../state.h"

template<typename _Object>
class	CStateBurerAttack : public CState<_Object> {
	typedef CState<_Object> inherited;
	typedef CState<_Object> *state_ptr;

	float				m_last_health;
	u32					m_time_lost_health;
	u32					m_time_next_run_away;

public:
						CStateBurerAttack		(_Object *obj);

	virtual	void		initialize				();
							
	virtual	void		reselect_state			();
	virtual void		setup_substates			();
	virtual void		check_force_state		();

private:
			bool		select_ability			();
			void		select_movement			();
			bool		is_moving_state			();
			bool		is_wounded				();
};

#include "burer_state_attack_inline.h"
