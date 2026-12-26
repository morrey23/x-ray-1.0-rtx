#pragma once

#include "../state.h"

// circles round the enemy
template<typename _Object>
class	CStatePoltergeistAttackHidden : public CState<_Object> {
protected:
	typedef CState<_Object>		inherited;
	typedef CState<_Object>*	state_ptr;

	struct {
		Fvector point;
		u32		node;
	} m_target;

	bool			m_left_side;
	u32				m_time_select_side;		// the next time

public:
					CStatePoltergeistAttackHidden	(_Object *obj);
	virtual			~CStatePoltergeistAttackHidden	() {}


	virtual void	initialize				();
	virtual void	execute					();

private:
			bool	check_home_point		();
			void	select_target_point		();
};

#include "poltergeist_state_attack_hidden_inline.h"
