#pragma once
#include "../state.h"

class CAI_Stalker;

// He comes unseen to a man who is alone, holds him on his knees where everybody can see and shoot him, kills him and leaps away with the body
template<typename _Object>
class	CStateBloodsuckerAbduct : public CState<_Object> {
	typedef CState<_Object>		inherited;

	enum EAction {
		eActionApproach,
		eActionSeize,			// till the blow
		eActionHold,			// the man may still be saved
		eActionTake,			// the body falls into his hand
		eActionCarry,
		eActionRetreat,			// without anybody
		eActionCompleted
	};

	EAction				m_action;
	u32					m_time_action;			// when it began
	u32					m_leap_count;			// how often he has tried
	float				m_health;				// of his own when he began to come and when he seized the man

	u16					m_victim;				// ID, the man may be deleted at any moment
	Fvector				m_place;				// where he was seized
	Fvector				m_target;				// he drags the body there
	u32					m_target_vertex;

	u32					m_time_search;			// not before it

public:
						CStateBloodsuckerAbduct	(_Object *obj);

	virtual void		reinit					();

	virtual void		initialize				();
	virtual	void		execute					();
	virtual	void		finalize				();
	virtual	void		critical_finalize		();
	virtual bool		check_start_conditions	();
	virtual bool		check_completion		();

	virtual void		remove_links			(CObject *O);

private:
			void		execute_approach		(CAI_Stalker *man);
			void		execute_seize			(CAI_Stalker *man);
			void		execute_hold			(CAI_Stalker *man);
			void		execute_take			(CAI_Stalker *man);
			void		execute_carry			();
			void		execute_retreat			();

			void		select_action			(EAction action);
			void		complete				(LPCSTR reason);
			void		break_off				(LPCSTR reason);

			// the man
			CAI_Stalker	*find_victim			() const;
			LPCSTR		get_victim_hindrance	(CAI_Stalker *man) const;	// 0 : he may take him
			LPCSTR		get_fellows_hindrance	(CAI_Stalker &man) const;
			void		get_fellows				(CAI_Stalker &man, float radius, xr_vector<CEntityAlive*> &fellows) const;
			void		alarm_fellows			(CAI_Stalker &man) const;

			// the beast
			bool		can_seize				(CAI_Stalker &man) const;
			void		run_to					(CAI_Stalker &man);
			bool		hold					(CAI_Stalker &man, LPCSTR motion);
			LPCSTR		get_hold_hindrance		(CAI_Stalker *man) const;	// 0 : he may hold him on
			bool		is_hurt					(float health_loss) const;
			void		take					(CAI_Stalker &man);
			bool		leap					(CAI_Stalker &man);
			void		drag					(CAI_Stalker &man);
			void		run_away				();

			typedef bool (CStateBloodsuckerAbduct<_Object>::*check_place)(const Fvector &position) const;
			bool		can_leap_to				(const Fvector &position) const;
			bool		can_drag_to				(const Fvector &position) const;
			bool		find_place				(CAI_Stalker &man, float distance, check_place check, Fvector &position, u32 &vertex_id) const;
};

#include "bloodsucker_abduct_inline.h"
