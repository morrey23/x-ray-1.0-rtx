#pragma once
#include "../state.h"

// who aims at him too long loses the weapon, see CBurer::update_anti_aim
template<typename _Object>
class CStateBurerAttackAntiAim : public CState<_Object> {
	typedef CState<_Object> inherited;

	u32					m_time_pull;			// 0 when he has pulled
	u32					m_time_anim_end;

public:
						CStateBurerAttackAntiAim(_Object *obj) : inherited(obj) {}

	virtual	void		initialize				();
	virtual	void		execute					();
	virtual void		finalize				();
	virtual void		critical_finalize		();

	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();
};

#include "burer_state_attack_antiaim_inline.h"
