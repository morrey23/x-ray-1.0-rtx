#pragma once
#include "../BaseMonster/base_monster.h"
#include "../../../script_export_space.h"

class CChimera : public CBaseMonster {
	typedef		CBaseMonster	inherited;

public:
	struct SAttackParams {
		float	attack_radius;			// she goes round the enemy and comes down beside him within it
		u32		num_attack_jumps;		// so many leaps at him, then so many past him
		u32		num_prepare_jumps;
		u32		attack_jump_timeout;	// after a leap at him
		u32		prepare_jump_timeout;	// after a leap past him
		u32		stealth_timeout;		// she waits so long behind him if he does not see her
	};

private:
	bool		b_upper_state;

	SAttackParams		m_attack_params;

	
	SVelocityParam		m_fsVelocityWalkUpper;
	SVelocityParam		m_fsVelocityJumpGround;
	SVelocityParam		m_fsVelocityRunAttack;

public:
					CChimera			();
	virtual			~CChimera			();	

	virtual void	Load				(LPCSTR section);
	virtual void	reinit				();
	virtual	void	UpdateCL			();

	virtual	void	SetTurnAnimation			(bool turn_left);
	virtual void	CheckSpecParams				(u32 spec_params);
	virtual	EAction	CustomVelocityIndex2Action	(u32 velocity_index);
	virtual	void	TranslateActionToPathParams ();
	virtual void	HitEntityInJump				(const CEntity *pEntity);
	virtual bool	check_start_conditions		(ControlCom::EControlType type);

	IC		void	SetUpperState				(bool state = true) {b_upper_state = state;}

	const SAttackParams	&get_attack_params		() const {return m_attack_params;}
	
	DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CChimera)
#undef script_type_list
#define script_type_list save_type_list(CChimera)
