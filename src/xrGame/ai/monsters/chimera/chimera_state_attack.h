#pragma once
#include "../states/monster_state_attack.h"

// she attacks with leaps, with her claws only where there is no room for them
template<typename _Object>
class	CStateChimeraAttack : public CStateMonsterAttack<_Object> {
	typedef CStateMonsterAttack<_Object>	inherited;

public:
						CStateChimeraAttack		(_Object *obj);

	virtual	void		execute					();
	virtual bool		check_control_start_conditions	(ControlCom::EControlType type);

private:
			bool		check_jump_state		();
};

#include "chimera_state_attack_inline.h"
