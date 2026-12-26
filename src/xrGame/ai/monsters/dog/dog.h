#pragma once

#include "../BaseMonster/base_monster.h"
#include "../controlled_entity.h"
#include "../../../script_export_space.h"

class CAI_Dog : public CBaseMonster, 
				public CControlledEntity<CAI_Dog> {
	
	typedef		CBaseMonster				inherited;
	typedef		CControlledEntity<CAI_Dog>	CControlled;

public:
					CAI_Dog				();
	virtual			~CAI_Dog			();	
	 
	virtual void	Load				(LPCSTR section);
	virtual void	reinit				();
	virtual void	UpdateCL			();

	virtual void	CheckSpecParams		(u32 spec_params);

	virtual bool	ability_can_drag		() {return true;}
	virtual u32		get_attack_rebuild_time	();

	virtual bool	check_start_conditions	(ControlCom::EControlType type);
	virtual void	on_activate_control		(ControlCom::EControlType type);
	virtual bool	can_use_agressive_jump	(const CObject *enemy);
	virtual void	HitEntityInJump			(const CEntity *pEntity);

public:
			// an animation that a state of the pack plays instead of the usual ones, see get_current_animation
			void	set_current_animation	(u32 curr_anim = u32(-1));
			u32		get_number_animation	() const {return current_anim;}
			void	start_animation			();
			void	anim_end_reinit			();
			bool	get_custom_anim_state	() const {return b_state_anim;}
			u32		random_anim				();

			bool	b_state_check;			// the animation is set and waits for its state
			bool	b_state_end;
			bool	b_end_state_eat;		// has eaten and has not lain down yet
			u32		saved_state;
			u32		m_start_smelling;
			u32		m_smelling_count;

			u32		m_anim_factor;
			u32		m_corpse_use_timeout;
			u32		m_min_life_time;
			u32		m_min_sleep_time;
			u32		m_drive_out_time;

private:
			bool	is_night				();
			LPCSTR	get_current_animation	();
	static	void	animation_end			(CBlend* B);

			bool	b_state_anim;
			bool	b_anim_end;
			u32		current_anim;
			u32		min_move_dist;
			u32		max_move_dist;
	

private:
#ifdef _DEBUG	
	virtual void	debug_on_key		(int key);
#endif



	DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CAI_Dog)
#undef script_type_list
#define script_type_list save_type_list(CAI_Dog)
