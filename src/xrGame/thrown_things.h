#pragma once

class CPhysicsShellHolder;
class CEntityAlive;

// What somebody has thrown, kicked or run against and what flies now. Till it lies it hurts and stuns whoever it meets, everybody once, but neither the one who has sent it nor his friends
class CThrownThings
{
public:
	void					Throw				(CPhysicsShellHolder& thing, const Fvector& velocity, const CEntityAlive& thrower);
	// a loose thing has met him in a step of the physics, the blow is dealt in the next frame
	void					Fall				(CPhysicsShellHolder& thing, CEntityAlive& victim, const Fvector& velocity);
	void					Update				();		// in every frame

private:
	struct SThing {
		u16					m_id;
		u16					m_thrower_id;
		float				m_speed;		// in the last frame, the blow itself slows it down
		u32					m_end_time;
		xr_vector<u16>		m_struck;
	};

	struct SFall {
		u16					m_id;
		u16					m_victim_id;
		Fvector				m_velocity;
	};

	bool					Update				(SThing& thing);	// false : it lies, or it is no more
	void					Update				(const SFall& fall);
	// by the distance : small things and people do not collide in the engine
	void					Strike				(SThing& thing, CPhysicsShellHolder& object, CEntityAlive& thrower, const Fvector& velocity);
	void					Strike				(CPhysicsShellHolder& object, CEntityAlive& victim, CEntityAlive& thrower, const Fvector& velocity, float power);

	xr_vector<SThing>		m_things;
	xr_vector<SFall>		m_falls;
};
