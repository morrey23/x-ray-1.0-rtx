#pragma once
#include "../state.h"

// no bullet gets at him till he is tired or the enemy changes the magazine
template<typename _Object>
class CStateBurerAttackShield : public CState<_Object> {
	typedef CState<_Object> inherited;

	u32					m_time_next_shield;
	u32					m_time_anim_end;		// of the motion that raises it
	u32					m_time_next_particle;

public:
						CStateBurerAttackShield	(_Object *obj);

	virtual	void		reinit					();
	virtual	void		initialize				();
	virtual	void		execute					();
	virtual void		finalize				();
	virtual void		critical_finalize		();

	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();

private:
			void		put_down				();
};

#include "burer_state_attack_shield_inline.h"
