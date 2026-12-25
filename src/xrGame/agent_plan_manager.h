////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_plan_manager.h
//	Created 	: 25.12.2026
//  Modified 	: 25.12.2026
//	Description : Agent plan manager, what a squad does with its enemy
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "agent_member_manager.h"

class CObject;
class CCoverPoint;
class CMemberEnemy;

class CAgentPlanManager {
public:
	enum EPlan {
		ePlanNone				= u32(0),	// everybody thinks for himself
		ePlanPress,							// they fire from their covers and move up one after another
		ePlanPincer,						// one or two go round the enemy, the others keep his head down until they are in place
		ePlanSearch,						// the enemy is lost, they come to the place from two sides
		ePlanAttack,						// all at once
		ePlanRaid,							// they come near by both sides, unseen
		ePlanStrike,						// all fire hard for a short time
		ePlanBreakAway,						// they go to far covers all together and rest there, the fight is over until they come again
		ePlanFallBack,						// they are losing and move back one after another
	};

	typedef CAgentMemberManager::MEMBER_STORAGE		MEMBER_STORAGE;
	typedef CAgentMemberManager::squad_mask_type	squad_mask_type;

private:
	struct CPreference {					// of a faction, from communities_plans
		float				m_press;
		float				m_pincer;
		float				m_raid;
		float				m_fall_back;
		float				m_distance;
		float				m_help;
	};

private:
	CAgentManager			*m_object;
	EPlan					m_plan;
	u32						m_start_time;
	const CEntityAlive		*m_enemy;
	Fvector					m_direction;		// from the enemy to the squad when the plan began
	squad_mask_type			m_detour_masks[2];	// who goes round the enemy by the left and by the right side
	squad_mask_type			m_run_mask;			// whose turn to run is
	u32						m_run_time;
	u32						m_smoke_time;		// when they have thrown a smoke grenade
	squad_mask_type			m_helper_mask;		// who gets a wounded comrade up
	squad_mask_type			m_helped_mask;		// and whom
	u32						m_help_time;		// when he has gone, or they have decided to leave the wounded where he is

protected:
	IC		CAgentManager	&object				() const;
			MEMBER_STORAGE	fighters			() const;
			float			quality				() const;	// of their work together, by the ranks : .25 of novices, 1.7 of masters
			const CMemberEnemy	*find_enemy		(const MEMBER_STORAGE &fighters) const;
			bool			can_change_enemy	() const;
			Fvector			enemy_position		() const;
			bool			enemy_lost			() const;
			float			delay				(float time) const;	// of a squad of the quality 1, half of it is enough when the enemy is held down
			bool			in_contact			(const MEMBER_STORAGE &fighters) const;
			bool			losing				(const MEMBER_STORAGE &fighters) const;
			CPreference		preference			(const MEMBER_STORAGE &fighters) const;
			EPlan			favourite_plan		(const MEMBER_STORAGE &fighters) const;	// by chance, a squad does not do the same every time
			void			set_plan			(EPlan plan, const MEMBER_STORAGE &fighters);
			void			start_plan			(EPlan plan, const MEMBER_STORAGE &fighters);
			bool			choose_detour		(const MEMBER_STORAGE &fighters);
			void			choose_sides		(const MEMBER_STORAGE &fighters);
			void			update_detour		(const MEMBER_STORAGE &fighters);
			void			choose_runner		(const MEMBER_STORAGE &fighters);
			void			choose_helper		(const MEMBER_STORAGE &fighters);
			void			update_helper		();
			float			detour_angle		(const Fvector &position) const;
			Fvector			side_direction		(u32 side) const;
			bool			goes_round			(const CAI_Stalker *stalker) const;
			bool			needs_smoke			(const CMemberOrder &order) const;	// he crosses an open place, or cannot defend himself

public:
	IC						CAgentPlanManager	(CAgentManager *object);
			void			choose_plan			();
			void			clear				();
			void			update_masks		(const squad_mask_type &mask);
			void			remove_links		(CObject *object);
	IC		EPlan			current_plan		() const;

			bool			can_detour			(const CAI_Stalker *stalker) const;
			Fvector			detour_direction	(const CAI_Stalker *stalker) const;	// from the enemy to the place where he goes
			bool			in_place			(const CAI_Stalker *stalker) const;	// he has gone round and waits
			bool			can_attack			() const;
			bool			need_covering_fire	() const;
			bool			enemy_held_down		() const;
			bool			suppresses			(const CAI_Stalker *stalker) const;	// he has a machine gun and fires without a break
			bool			holds_fire			(const CAI_Stalker *stalker) const;	// he has the enemy before him, but waits for the others

			bool			can_run				(const CAI_Stalker *stalker) const;	// to the next cover
			float			weight				(const CCoverPoint *cover, const CAI_Stalker *stalker) const;
			bool			watches_back		(const CAI_Stalker *stalker) const;
			bool			can_reload			(const CAI_Stalker *stalker) const;

			CAI_Stalker		*helper				() const;	// he goes to a wounded comrade, 0 : nobody does
			CAI_Stalker		*helped				() const;
			void			on_help_completed	();

			bool			find_smoke_target	(Fvector &position) const;	// between the enemy and the one who needs it
	IC		void			on_smoke_thrown		();
};

#include "agent_plan_manager_inline.h"
