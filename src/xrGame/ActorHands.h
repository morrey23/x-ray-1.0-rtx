#pragma once

#include "PHObject.h"

class CActor;
class CPhysicsShellHolder;

// What the player carries before his eyes. The hands have only so much strength : a heavy thing lags behind and is thrown not far, a wall stops any of them.
// What he has thrown hurts whoever it meets, see CThrownThings
class CActorHands : public CPHUpdateObject
{
public:
	explicit				CActorHands			(CActor* actor) : m_actor(*actor) {}
	virtual					~CActorHands		();

	bool					CanTake				(CObject* object) const;
	void					Take				(CObject* object);
	void					Drop				();
	void					Throw				();
	bool					IsHolding			() const	{ return m_thing != 0; }
	bool					IsHolding			(const CPhysicsShellHolder& thing) const;	// or it has not left them yet
	bool					IsBurdened			() const;	// he neither leaps nor runs fast with it

	void					Load				(LPCSTR section);
	void					Update				();		// in every frame
	void					remove_links		(CObject* object);

private:
	// it passes through him as long as it has not left his hands
	struct SReleased {
		CPhysicsShellHolder*	m_thing;
		u32					m_end_time;
	};

	virtual void			PhTune				(dReal step);
	virtual void			PhDataUpdate		(dReal)		{}

	Fvector					GetPlace			() const;
	void					Release				();
	bool					UpdateReleased		(SReleased& released);	// false : there is nothing more to wait for

	CActor&					m_actor;
	CPhysicsShellHolder*	m_thing				= 0;
	Fmatrix					m_turn;			// of the thing to him, it keeps the side that it had
	float					m_distance			= 0.f;
	u32						m_lag_time			= 0;		// it has been behind something since then
	xr_vector<SReleased>	m_released;

	float					m_max_mass			= 60.f;
	float					m_burden_mass		= 25.f;
	float					m_force				= 900.f;
	float					m_throw_energy		= 700.f;
	float					m_throw_max_speed	= 14.f;
};
