#pragma once

#include "PHObject.h"

class CActor;
class CPhysicsShellHolder;

// What the player carries before his eyes. The hands have only so much strength : a heavy thing lags behind and is thrown not far, a wall stops any of them.
// What he has thrown hurts whoever it meets, see loose_things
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
	bool					IsBurdened			() const;	// he neither leaps nor runs fast with it

	void					Load				(LPCSTR section);
	void					Update				();		// in every frame
	void					remove_links		(CObject* object);

private:
	struct SReleased {
		CPhysicsShellHolder*	m_thing;
		float				m_speed;		// in the last frame, 0 if he has only put it down
		u32					m_end_time;
		bool				m_passes;		// through him, as long as it has not left his hands
		xr_vector<u16>		m_struck;		// everybody only once
	};

	virtual void			PhTune				(dReal step);
	virtual void			PhDataUpdate		(dReal)		{}

	Fvector					GetPlace			() const;
	void					Release				(const Fvector& velocity, float speed);
	bool					UpdateReleased		(SReleased& released);	// false : there is nothing more to wait for
	void					Strike				(SReleased& released, const Fvector& velocity);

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
