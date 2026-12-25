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
	float				m_health;				// of his own when he seized the man

	u16					m_victim;				// ID, the man may be deleted at any moment
	Fvector				m_place;				// where he was seized

	u32					m_time_search;			// not before it
	u32					m_time_last_abduct;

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
			bool		is_suitable				(CAI_Stalker &man) const;
			bool		is_alone				(CAI_Stalker &man) const;
			void		get_fellows				(CAI_Stalker &man, float radius, xr_vector<CEntityAlive*> &fellows) const;
			void		alarm_fellows			(CAI_Stalker &man) const;

			// the beast
			bool		can_seize				(CAI_Stalker &man) const;
			bool		hold					(CAI_Stalker &man, LPCSTR motion);
			LPCSTR		get_hindrance			(CAI_Stalker *man) const;
			bool		is_hurt					() const;
			void		take					(CAI_Stalker &man);
			bool		leap					(CAI_Stalker &man);
			bool		find_landing			(CAI_Stalker &man, Fvector &position) const;
			void		run_away				();
};

#include "bloodsucker_abduct_inline.h"
