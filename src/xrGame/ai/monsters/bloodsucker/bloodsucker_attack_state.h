#pragma once
#include "../states/monster_state_attack.h"
#include "../states/state_move_to_point.h"

// runs round the enemy and comes to him from behind
template<typename _Object>
class	CBloodsuckerStateAttackBackstab : public CStateMonsterMoveToPointEx<_Object> {
	typedef CStateMonsterMoveToPointEx<_Object> inherited;

public:
					CBloodsuckerStateAttackBackstab	(_Object *obj) : inherited(obj) {}

	virtual	void	execute						();
	virtual	void	finalize					();
	virtual	void	critical_finalize			();
};

template<typename _Object>
class	CBloodsuckerStateAttack : public CStateMonsterAttack<_Object> {
	typedef CStateMonsterAttack<_Object> inherited_attack;

	u32				m_time_stop_invis;
	float			m_melee_health;				// what he had when the melee began

public:
					CBloodsuckerStateAttack		(_Object *obj);
	virtual			~CBloodsuckerStateAttack	();

	virtual	void	initialize					();
	virtual	void	execute						();
	virtual	void	finalize					();
	virtual	void	critical_finalize			();
	
	virtual void	setup_substates				();
private:
			void	update_invisibility			();
			bool	check_retreat				();
			bool	check_hiding				();
};

#include "bloodsucker_attack_state_inline.h"
