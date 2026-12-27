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
		ePlanBreakAway,						// they have done enough and leave the fight by turns
		ePlanFallBack,						// they are losing and give ground by turns
		ePlanRest,							// they have broken away and sit in far covers until they come again
	};

	enum ESign {							// of the leader when the plan changes, those who have to go wait for the end of it
		eSignNone				= u32(0),
		eSignRound,							// a hand up, then to the left and to the right : they come by two sides
		eSignForward,
		eSignBack,
		eSignStop,
		eSignRadio,							// to those who have gone round and do not see him
	};

	enum ESector {							// what a man looks after while his partner is beside him and there is nobody to fire at
		eSectorAll				= u32(0),	// he is alone
		eSectorAhead,
		eSectorBack,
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
		float				m_courage;
		float				m_pairs;
	};

private:
	CAgentManager			*m_object;
	EPlan					m_plan;
	EPlan					m_last_manoeuvre;	// that one they have tried already
	u32						m_start_time;
	const CEntityAlive		*m_enemy;
	Fvector					m_direction;		// from the enemy to the squad when the plan began
	squad_mask_type			m_detour_masks[2];	// who goes round the enemy by the left and by the right side
	squad_mask_type			m_run_mask;			// whose turn to run is
	squad_mask_type			m_passed_mask;		// whose turn has been, if there are pairs
	u32						m_run_time;
	u32						m_smoke_time;		// when they have thrown a smoke grenade
	u32						m_thing_time;		// when one of them has made use of a thing of the level
	squad_mask_type			m_helper_mask;		// who gets a wounded comrade up
	squad_mask_type			m_helped_mask;		// and whom
	u32						m_help_time;		// when he has gone, or they have decided to leave the wounded where he is
	const CCoverPoint		*m_drag_cover;		// he drags him there first, 0 : he gets him up where he lies
	ESign					m_sign;				// from the beginning of the plan
	squad_mask_type			m_sign_mask;		// who gives it

	// a new plan or another enemy does not change these
	xr_vector<squad_mask_type>	m_pair_masks;	// two or three who keep together till one of them is killed
	squad_mask_type			m_avenger_mask;		// whose partner has been killed
	u16						m_avenged_id;		// by this enemy
	u32						m_avenge_time;		// then

protected:
	IC		CAgentManager	&object				() const;
			bool			holds_ground		(const CAI_Stalker &stalker) const;
			MEMBER_STORAGE	fighters			() const;	// the leader is the first
			float			quality				() const;	// of their work together, by the ranks : .25 of novices, 1.7 of masters
			const CMemberEnemy	*find_enemy		(const MEMBER_STORAGE &fighters) const;
			bool			can_change_enemy	() const;
			Fvector			enemy_position		() const;
			bool			enemy_lost			() const;
			bool			enemy_runs			(const MEMBER_STORAGE &fighters) const;	// away from them, with his back to them
			float			delay				(float time) const;	// of a squad of the quality 1, half of it is enough when the enemy is held down
			bool			in_contact			(const MEMBER_STORAGE &fighters) const;
			bool			losing				(const MEMBER_STORAGE &fighters) const;
			CPreference		preference			(const MEMBER_STORAGE &fighters) const;
			CPreference		preference			(const CAI_Stalker &stalker) const;
			float			danger				(const MEMBER_STORAGE &fighters) const;	// of the enemies for the squad, as its people see it
			EPlan			favourite_plan		(const MEMBER_STORAGE &fighters) const;	// by chance, a squad does not do the same every time
			ESign			choose_sign			(EPlan plan, const MEMBER_STORAGE &fighters) const;
			bool			waits_for_sign		() const;
			void			set_plan			(EPlan plan, const MEMBER_STORAGE &fighters);
			void			start_plan			(EPlan plan, const MEMBER_STORAGE &fighters);
			bool			choose_detour		(const MEMBER_STORAGE &fighters);
			void			choose_sides		(const MEMBER_STORAGE &fighters);
			squad_mask_type	detour_mask			(const MEMBER_STORAGE &fighters) const;	// those who can be sent round the enemy or to look for him
			void			update_detour		(const MEMBER_STORAGE &fighters);
			void			update_pairs		(const MEMBER_STORAGE &fighters);
			float			pair_distance		(const CAI_Stalker &stalker, squad_mask_type pair_mask) const;	// to the nearest of them
			squad_mask_type	partner_mask		(const CAI_Stalker *stalker) const;	// the others of his pair, 0 : he fights by himself
			bool			needs_cover			(const CAI_Stalker &stalker) const;	// he cannot fire now, his partner does it for him
			void			answer_partner		(const MEMBER_STORAGE &fighters);	// the one who has asked to cover him
			void			choose_runner		(const MEMBER_STORAGE &fighters);
			void			choose_helper		(const MEMBER_STORAGE &fighters);
			void			update_helper		();
			void			choose_withdrawal	(const MEMBER_STORAGE &fighters);
			bool			gone_far			(const MEMBER_STORAGE &fighters) const;
			float			detour_angle		(const Fvector &position) const;
			Fvector			side_direction		(u32 side) const;
			bool			needs_smoke			(const CMemberOrder &order) const;	// he crosses an open place, or cannot defend himself
			bool			waits_for_smoke		(const MEMBER_STORAGE &fighters) const;
			bool			waits_for_grenade	() const;	// the attack begins with it, nobody goes in before it has burst

public:
	IC						CAgentPlanManager	(CAgentManager *object);
			void			choose_plan			();
			void			clear				();
			void			update_masks		(const squad_mask_type &mask);
			void			remove_links		(CObject *object);
	IC		EPlan			current_plan		() const;
			ESign			sign				(const CAI_Stalker *stalker) const;	// that he gives at this moment

			xr_vector<CAI_Stalker*>	partners	(const CAI_Stalker *stalker) const;	// those of his pair who hold their ground

			ESector			sector				(const CAI_Stalker *stalker) const;
			bool			waits_for_partner	(const CAI_Stalker *stalker) const;	// at a corner on their way round the enemy
			float			partner_value		(const Fvector &position, const Fvector &partner_position) const;	// what is wrong with a place beside a partner, in the metres that he would run for another one
			bool			goes_round			(const CAI_Stalker *stalker) const;
			bool			can_detour			(const CAI_Stalker *stalker) const;
			bool			can_steal_up		(const CAI_Stalker *stalker) const;	// in a squad, the others do not give him away
			Fvector			detour_direction	(const CAI_Stalker *stalker) const;	// from the enemy to the place where he goes
			bool			in_place			(const CAI_Stalker *stalker) const;	// he has gone round and waits
			bool			can_attack			() const;
			bool			can_advance			() const;	// nobody leaves, nobody hides himself
			bool			need_covering_fire	() const;
			bool			enemy_held_down		() const;
			bool			suppresses			(const CAI_Stalker *stalker) const;	// he has a machine gun or avenges his partner, and fires without a break
			bool			holds_fire			(const CAI_Stalker *stalker) const;	// he has the enemy before him, but waits for the others

			bool			can_run				(const CAI_Stalker *stalker) const;	// to the next cover
			bool			withdraws			(const CAI_Stalker *stalker) const;	// and this cover is farther from the enemy
			bool			covered				(const CAI_Stalker *stalker) const;	// he runs and somebody can fire for him
			bool			covers				(const CAI_Stalker *stalker) const;	// he stays and fires while they go back or his partner needs it
			float			weight				(const CCoverPoint *cover, const CAI_Stalker *stalker) const;
			bool			watches_back		(const CAI_Stalker *stalker) const;
			bool			can_reload			(const CAI_Stalker *stalker) const;
			float			courage				(const CAI_Stalker *stalker) const;	// so many times stronger may be the enemies whom he is not afraid of

			void			on_member_killed	(const CAI_Stalker *member, const CEntityAlive *enemy);
			bool			avenges				(const CAI_Stalker *stalker, const CEntityAlive *enemy) const;	// for some seconds he presses the one who has killed his partner

			CAI_Stalker		*helper				() const;	// he goes to a wounded comrade, 0 : nobody does
			CAI_Stalker		*helped				() const;
			void			on_help_completed	();
	IC		const CCoverPoint	*drag_cover		() const;
			void			on_drag_completed	();

			bool			can_launch_grenade	() const;	// before the others go in, not when they are there
			bool			find_smoke_target	(Fvector &position) const;	// between the enemy and the one who needs it
	IC		void			on_smoke_thrown		();
			bool			can_use_thing		() const;	// nobody of them has thought of a barrel not long ago
	IC		void			on_thing_used		();
};

#include "agent_plan_manager_inline.h"
