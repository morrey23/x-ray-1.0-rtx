#pragma once
#include "MosquitoBald.h"

// A fire that a script may put out and light again. The wind bends its flames in CParticleEffect.
class CZoneCampfire :public CMosquitoBald
{
	typedef CMosquitoBald	inherited;
protected:
	CParticlesObject*		m_pEnablingParticles;
	CParticlesObject*		m_pDisabledParticles;
	ref_sound				m_disabled_sound;
	u32						m_turn_time;		// until then it flares up or dies away, zero is neither

	virtual	void			OnStateSwitch				(EZoneState new_state);
	virtual	void			PlayIdleParticles			(bool bIdleLight=true);
	virtual	void			StopIdleParticles			(bool bIdleLight=true);
	virtual	void			UpdateIdleLight				(float power=1.f);
	virtual BOOL			AlwaysTheCrow				();

			u32				turn_time_left				() const;

public:
							CZoneCampfire				();
	virtual					~CZoneCampfire				();
	virtual		void		Load						(LPCSTR section);
	virtual		void		net_Destroy					();
	virtual		void		UpdateCL					();
	virtual		void		shedule_Update				(u32 dt);

				void		turn_on_script				();
				void		turn_off_script				();
				bool		is_on						();
};
