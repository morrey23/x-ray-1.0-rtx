#pragma once

#include "../state.h"
#include "../../../ai_debug.h"

// It runs after a bucket, a plank, a chair and kicks it before it. The state was in the game from the beginning, it kicked the dead there, but nobody ever chose it
template<typename _Object>
class CStateMonsterRestFun : public CState<_Object> {
	typedef CState<_Object> inherited;

	u16					m_toy_id;
	u32					m_next_check_time;
	u32					m_next_push_time;
	u32					m_end_time;

public:
						CStateMonsterRestFun	(_Object *obj);
	virtual	void		initialize				();
	virtual	void		execute					();
	virtual	bool		check_completion		();
	virtual	bool		check_start_conditions	();		// it looks round for a toy from time to time

private:
	CPhysicsShellHolder	*toy					() const;
};

#include "monster_state_rest_fun_inline.h"
