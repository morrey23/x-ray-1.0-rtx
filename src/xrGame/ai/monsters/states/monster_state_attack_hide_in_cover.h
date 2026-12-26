#pragma once
#include "../state.h"

// the enemy stands where nobody gets him : they go from one cover to another and wait till he comes down
template<typename _Object>
class CStateMonsterAttackHideInCover : public CState<_Object> {
	typedef CState<_Object>		inherited;
	typedef CState<_Object>*	state_ptr;

	u32					m_target_node;

public:
						CStateMonsterAttackHideInCover	(_Object *obj);

	virtual	void		initialize				();
	virtual void 		finalize				();
	virtual void 		critical_finalize		();

	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();

	virtual	void		reselect_state			();
	virtual	void		check_force_state		();
	virtual	void		setup_substates			();

private:
			void		lock_target_node		(u32 node);
};

#include "monster_state_attack_hide_in_cover_inline.h"
