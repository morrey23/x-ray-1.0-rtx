#pragma once

#include "../xrEngine/PS_instance.h"
#include "../xrEngine/xr_collide_defs.h"

class IWallMarkArray;
class IRenderVisual;
class IKinematics;
class CEntityAlive;

// What is torn from a body : a lump of meat, a bone, a rag, a drop of blood. It flies, strikes the walls and the floor and leaves blood on them,
// rolls, lies and is gone after a time. It is no object of the game : nobody stumbles over it, he only kicks it away, and neither the server nor the saves know of it
class CBodyPiece : public CPS_Instance
{
	typedef CPS_Instance	inherited;

public:
	enum EKind
	{
		eSolid,			// rolls and stays for a while
		eDrop,			// flies with its head ahead and is gone when it strikes
	};

	// place : from the model to the world, but for the size. It owns the visual
							CBodyPiece			(IRenderVisual* visual, EKind kind, const Fmatrix& place, const Fvector& velocity, float size, IWallMarkArray* marks, float mark_size);

	virtual void			Play				(bool)						{}
	virtual bool			shedule_Needed		()							{return true;}
	virtual float			shedule_Scale		()							{return 0.f;}
	virtual shared_str		shedule_Name		() const					{return shared_str("body_piece");}
	virtual void			shedule_Update		(u32 dt);
	virtual void			renderable_Render	();

	static void				Load				(LPCSTR section);
	// a blast throws away what lies around
	static void				Blow				(const Fvector& place, float radius);
	// All that hangs on the bone comes off as it is now : the model of the body once more, with the rest of it hidden. place : from the body to the world, it has to live as long as the body
	static CBodyPiece*		TearLimb			(IKinematics& body, const Fmatrix& place, LPCSTR model, u16 bone, const Fvector& velocity, IWallMarkArray* marks, float mark_size);

	// a beast has it across its jaws, and it leaves blood on the way, as long as CEntityAlive::IsCarryingLimb
	void					Carry				(const CEntityAlive& beast);

protected:
	virtual					~CBodyPiece			();

private:
	static void				StainStump			(IKinematics& body, const Fmatrix& place, const Fvector& joint, IWallMarkArray* marks);

	void					Fly					(float time);
	void					Roll				(float time);
	bool					FollowBeast			();					// false : it has let it fall
	void					LeaveTrail			();
	void					LeaveBlood			(const collide::rq_result& surface, const Fvector& at);
	void					FindKick			();					// somebody walks into it
	void					Strike				(const Fvector& dir, const collide::rq_result& surface);
	void					Turn				(const Fvector& axis, float angle);
	bool					Settle				(float time);		// true : its flattest side is on the floor
	void					UpdatePlace			();
	void					UpdateTransform		(const Fmatrix& turn, const Fvector& position);
	float					GetExtent			(const Fvector& dir) const;
	Fvector					GetNormal			(const Fvector& dir, const collide::rq_result& surface) const;	// against dir

	enum EState {eFlies, eRolls, eLies, eCarried};

	EKind					m_kind;
	EState					m_state;
	Fmatrix					m_turn;				// only how it is turned
	Fvector					m_position;			// of its middle
	Fquaternion				m_turn_before;		// both at the step before : it is drawn on the way from there, in every frame
	Fvector					m_position_before;
	float					m_step_time;		// Device.fTimeGlobal of the last step
	float					m_step;				// seconds from the one before
	Fvector					m_middle;			// where that is in the model
	Fvector					m_half;				// its half size along its axes, in metres
	float					m_size;				// of the model
	Fvector					m_velocity;
	Fvector					m_spin;				// around this, radians in a second
	Fvector					m_normal;			// of the floor under it
	IWallMarkArray*			m_marks;
	float					m_mark_size;
	float					m_blood;			// what is still in it, 1 in a fresh one
	u32						m_kick_time;		// when it looks who comes
	u16						m_beast;			// its ID
	Fvector					m_mark_position;	// where it has left the last blood on the way

	static xr_vector<CBodyPiece*>	m_Pieces;	// that stay, the oldest are the first
	static u32				m_dwLimit;			// of them in the level
	static u32				m_dwLifeTime;
};
