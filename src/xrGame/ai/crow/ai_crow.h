////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_crow.h
//	Description : AI Behaviour for monster "Crow"
////////////////////////////////////////////////////////////////////////////

#ifndef __XRAY_AI_CROW__
#define __XRAY_AI_CROW__

#include "../../entity_alive.h"
#include "../../../xrEngine/feel_sound.h"
#include "../../../Include/xrRender/KinematicsAnimated.h"


class CMotionDef;
class CBlend;
class IKinematicsAnimated;

class CAI_Crow : public CEntity, public Feel::Sound
{
	typedef	CEntity inherited;
	enum ECrowStates 	{
		eUndef = -1,
		eDeathFall = 0,
		eDeathDead,
		eFlyIdle,
		eFlyUp,
		eFlyDown,		// to its place
		eSitIdle,		// there
		eFlyAway		// and from there
	};

	// constants and types
	enum			{ MAX_ANIM_COUNT = 8 };
	enum			{ MAX_SND_COUNT = 8 };

	// animations
	struct SAnim
	{
		typedef			svector<MotionID, MAX_ANIM_COUNT> MotionSVec;
		MotionSVec		m_Animations;
		const MotionID	&GetRandom(){ return m_Animations[Random.randI(0, m_Animations.size())]; }
		void			Load(IKinematicsAnimated* visual, LPCSTR prefix);
	};

	struct SSound
	{
		typedef			svector<ref_sound, MAX_SND_COUNT>		SoundSVec;
		SoundSVec		m_Sounds;
		ref_sound&		GetRandom()	{ return m_Sounds[Random.randI(0, m_Sounds.size())]; }
		void			Load(LPCSTR prefix);
		void			SetPosition(const Fvector& pos);
		void			Unload();
	};
public:
	void				OnHitEndPlaying(CBlend* B);
protected:

	struct SCrowAnimations
	{
		SAnim		m_idle;
		SAnim		m_fly;
		SAnim		m_death;
		SAnim		m_death_idle;
		SAnim		m_death_dead;
	};
	SCrowAnimations	m_Anims;
	struct SCrowSounds
	{
		SSound		m_idle;
		SSound		m_wings;
	};
	SCrowSounds		m_Sounds;

	Fvector			vOldPosition;
	ECrowStates		st_current, st_target;
	// parameters block
	Fvector			vGoalDir;
	Fvector			vCurrentDir;
	Fvector			vHPB;
	float			fDHeading;

	// constants
	float			fGoalChangeDelta;
	float			fSpeed;
	float			fASpeed;
	float			fMinHeight;
	Fvector			vVarGoal;
	float			fIdleSoundDelta;

	// variables
	float			fGoalChangeTime;
	float			fIdleSoundTime;

	// sitting
	Fvector			vPlace;				// where it sits or is going to
	float			fGoalHeading;		// how it is turned there
	float			fHeadTurn;			// of the head beside the body
	float			fGoalHeadTurn;
	float			fHeadTurnTime;		// until the next one
	float			fSit;				// how much the wings are folded: 0 flies, 1 sits

	// 
	bool			bPlayDeathIdle;

	void			switch2_FlyUp();
	void			switch2_FlyIdle();
	void			switch2_FlyDown();
	void			switch2_SitIdle();
	void			switch2_FlyAway();
	void			switch2_DeathFall();
	void			switch2_DeathDead();

	void			state_DeathFall();
	void			state_Flying(float dt);
	void			state_FlyStraight(float dt);
	void			state_SitIdle(float dt);
	void			TurnTo(float heading, float pitch, float step);

	bool			FindPlace();
	bool			CanSitAt(const Fvector& place) const;
	bool			HasPlace() const	{ return eFlyDown == st_target || eSitIdle == st_target; }
	void			FlyAway(const Fvector& from, float delay);
	const CEntityAlive*	FindAlive(const Fvector& place, float radius, float crouch_radius) const;	// somebody who is so near, who crouches may come nearer

	void			SetCallbacks();
	void			ResetCallbacks();

	void			CreateSkeleton();

	void			UpdateWorkload(float DT);

	static void		GetSitting(xr_vector<CAI_Crow*>& crows);	// all that have a place
	static void		SitCallback(CBoneInstance* B);

public:
	u32				o_workload_frame;
	u32				o_workload_rframe;
public:
	CAI_Crow();
	virtual			~CAI_Crow();
	virtual void	Load(LPCSTR section);
	void	init();
	virtual BOOL	net_Spawn(CSE_Abstract* DC);
	virtual void	net_Destroy();
	virtual BOOL	renderable_ShadowGenerate()			{ return FALSE; }
	virtual BOOL	renderable_ShadowReceive()			{ return FALSE; }
	virtual void	renderable_Render();
	virtual void	shedule_Update(u32 DT);
	virtual void	UpdateCL();

	virtual CEntity*cast_entity()			{ return this; }

	virtual Feel::Sound*	dcast_FeelSound()	{ return this; }
	virtual void	feel_sound_new(CObject* who, int type, CSound_UserDataPtr user_data, const Fvector& Position, float power);

	virtual void	net_Export(NET_Packet& P);
	virtual void	net_Import(NET_Packet& P);

	virtual void	g_fireParams(const CHudItem* /**pHudItem/**/, Fvector& /**P/**/, Fvector& /**D/**/)	{};
	virtual void	g_WeaponBones(int &/**L/**/, int &/**R1/**/, int &/**R2/**/)	{};

	virtual void	HitSignal(float	HitAmount, Fvector& local_dir, CObject* who, s16 element);
	virtual void	HitImpulse(float	amount, Fvector& vWorldDir, Fvector& vLocalDir);
	virtual	void	Hit(SHit* pHDS);
	virtual void	Die(CObject* who);
	virtual	float	ffGetFov() const { return 150.f; }
	virtual	float	ffGetRange() const { return 30.f; }

	virtual BOOL	IsVisibleForHUD()			{ return FALSE; }
	virtual bool	IsVisibleForZones()			{ return false; }
	virtual BOOL	UsedAI_Locations();
	virtual void	create_physic_shell();

public:
	DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CAI_Crow)
#undef script_type_list
#define script_type_list save_type_list(CAI_Crow)

#endif