#pragma once
#include "../state.h"

// she rises and roars once before she attacks
template<typename _Object>
class	CStateChimeraThreaten : public CState<_Object> {
protected:
	typedef CState<_Object> inherited;
	typedef CState<_Object>* state_ptr;

	enum {
		eStateRoar			= u32(0),
	};

	u32					m_last_time_threaten;

public:
						CStateChimeraThreaten	(_Object *obj);
	virtual				~CStateChimeraThreaten	();

	virtual void		reinit					();

	virtual	void		initialize				();

	virtual	void		reselect_state			();
	virtual void 		finalize				();
	virtual void 		critical_finalize		();
	virtual bool 		check_start_conditions	();	
	virtual bool 		check_completion		();	

};

#include "chimera_state_threaten_inline.h"
