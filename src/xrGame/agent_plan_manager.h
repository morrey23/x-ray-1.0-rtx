////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_plan_manager.h
//	Created 	: 25.12.2026
//  Modified 	: 25.12.2026
//	Description : Agent plan manager, what a squad does with its enemy
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "agent_member_manager.h"

class CObject;
class CMemberEnemy;

class CAgentPlanManager {
public:
	enum EPlan {
		ePlanNone				= u32(0),	// everybody thinks for himself
		ePlanPress,							// they fire from their covers
		ePlanPincer,						// one or two go round the enemy, the others keep his head down until they are in place
		ePlanSearch,						// the enemy is lost, they come to the place from two sides
		ePlanAttack,						// all at once
	};

	typedef CAgentMemberManager::MEMBER_STORAGE		MEMBER_STORAGE;
	typedef CAgentMemberManager::squad_mask_type	squad_mask_type;

private:
	CAgentManager			*m_object;
	EPlan					m_plan;
	u32						m_start_time;
	const CEntityAlive		*m_enemy;
	Fvector					m_direction;		// from the enemy to the squad when the plan began
	squad_mask_type			m_detour_masks[2];	// who goes round the enemy by the left and by the right side

protected:
	IC		CAgentManager	&object				() const;
			MEMBER_STORAGE	fighters			() const;
			float			quality				() const;	// of their work together, by the ranks : .25 of novices, 1.7 of masters
			const CMemberEnemy	*find_enemy		(const MEMBER_STORAGE &fighters) const;
			Fvector			enemy_position		() const;
			bool			enemy_lost			() const;
			void			set_plan			(EPlan plan);
			bool			choose_detour		(const MEMBER_STORAGE &fighters);
			void			choose_sides		(const MEMBER_STORAGE &fighters);
			void			update_detour		(const MEMBER_STORAGE &fighters);
			float			detour_angle		(const Fvector &position) const;
			Fvector			side_direction		(u32 side) const;
			bool			goes_round			(const CAI_Stalker *stalker) const;

public:
	IC						CAgentPlanManager	(CAgentManager *object);
			void			choose_plan			();
			void			clear				();
			void			update_masks		(const squad_mask_type &mask);
			void			remove_links		(CObject *object);
	IC		EPlan			plan				() const;

			bool			can_detour			(const CAI_Stalker *stalker) const;
			Fvector			detour_direction	(const CAI_Stalker *stalker) const;	// from the enemy to the place where he goes
			bool			in_place			(const CAI_Stalker *stalker) const;	// he has gone round and waits
			bool			can_attack			() const;
			bool			need_covering_fire	() const;
};

#include "agent_plan_manager_inline.h"
