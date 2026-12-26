#pragma once

#include "../state.h"
#include "../../../ai_debug.h"

// From a cover : he hides, ducks there for a while, steps out, strikes and hides again
template<typename _Object>
class	CStateControllerAttack : public CState<_Object> {
protected:
	typedef CState<_Object>		inherited;
	typedef CState<_Object>*	state_ptr;

	Fvector				m_cover_position;
	u32					m_cover_vertex;			// u32(-1) : there is none, he attacks in another way
	u32					m_time_next_search;

public:
						CStateControllerAttack	(_Object *obj);
	virtual				~CStateControllerAttack	() {}

	virtual void		reinit					();
	virtual void		execute					();
	virtual void		finalize				();
	virtual void		critical_finalize		();
	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();
	virtual void		setup_substates			();

private:
			EMonsterState	get_next_state		();
			bool		select_cover			();
			void		leave_cover				();
};

#include "controller_state_attack_inline.h"
