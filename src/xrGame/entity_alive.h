#pragma once

#include "entity.h"


// Igor DEFINE_VECTOR(ref_shader, SHADER_VECTOR, SHADER_VECTOR_IT);
DEFINE_VECTOR(shared_str, STR_VECTOR, STR_VECTOR_IT);


class MONSTER_COMMUNITY; 
class CEntityCondition;
class CWound;
class CBodyPiece;
class CCharacterPhysicsSupport;
class CMaterialManager;
class CVisualMemoryManager;
class CBlend;
class CEntityAlive : public CEntity {
private:
	typedef	CEntity			inherited;	
	u32						m_used_time;
public:
	virtual CEntityAlive*				cast_entity_alive		()						{return this;}
public:

	bool					m_bMobility;
	float					m_fAccuracy;
	float					m_fIntelligence;
	u32						m_use_timeout;
	u8						m_squad_index;

private:
	bool					m_is_agresive;
	bool					m_is_start_attack;
	//m_PhysicMovementControl
	//CPHMovementControl		*m_PhysicMovementControl;
public:
	// General
							CEntityAlive			();
	virtual					~CEntityAlive			();

	// Core events
	virtual DLL_Pure		*_construct				();
	virtual void			Load					(LPCSTR section);
	virtual void			reinit					();
	virtual void			reload					(LPCSTR section);

	//object serialization
	virtual void			save					(NET_Packet &output_packet);
	virtual void			load					(IReader &input_packet);


	virtual BOOL			net_Spawn				(CSE_Abstract* DC);
	virtual void			net_Destroy				();
	virtual	BOOL			net_SaveRelevant		();

	virtual void			shedule_Update			(u32 dt);
	virtual	void			create_anim_mov_ctrl	( CBlend *b, Fmatrix *start_pose, bool local_animation );
	virtual	void			destroy_anim_mov_ctrl	( );

	virtual void			HitImpulse				(float amount, Fvector& vWorldDir, Fvector& vLocalDir);
	virtual	void			Hit						(SHit* pHDS);
	virtual void			Die						(CObject* who);
	virtual void			g_WeaponBones			(int &L, int &R1, int &R2)										= 0;
			void			set_lock_corpse			(bool b_l_corpse);
			bool			is_locked_corpse		();
//	virtual float			GetfHealth				() const;
//	virtual float			SetfHealth				(float value);

//	virtual float			g_Health				()	const;
//	virtual float			g_MaxHealth				()	const;

	virtual float			g_Radiation				()	const;
	virtual	float			SetfRadiation			(float value);

	virtual float			CalcCondition			(float hit);

	// Visibility related
	virtual	float			ffGetFov				()	const			= 0;	
	virtual	float			ffGetRange				()	const			= 0;	
	
	virtual bool			human_being				() const			{return	(false);}
	virtual Fvector			get_new_local_point_on_mesh	(u16& bone_id) const;
	virtual Fvector			get_point_on_mesh		(u16 bone_id, const Fvector& local_point) const;
public:
	//IC	CPHMovementControl*					PMovement					()						{return m_PhysicMovementControl;}

	virtual u16								PHGetSyncItemsNumber		()						;
	virtual CPHSynchronize*					PHGetSyncItem				(u16 item)				;
	virtual void							PHUnFreeze					()						;
	virtual void							PHFreeze					()						;

	virtual void							PHGetLinearVell				(Fvector& velocity)		;
	virtual CPHSoundPlayer*					ph_sound_player				()						;
	virtual	CIKLimbsController				*character_ik_controller	()						;
	virtual SCollisionHitCallback			*get_collision_hit_callback	()						;
	virtual bool							set_collision_hit_callback	(SCollisionHitCallback *cc);
	virtual float							EffectiveGravity			()						;	// of the dead body
protected:
	DEFINE_VECTOR				(CWound*, WOUND_VECTOR, WOUND_VECTOR_IT);
	WOUND_VECTOR				m_ParticleWounds;


	virtual void				StartFireParticles(CWound* pWound);
	virtual void				UpdateFireParticles();
	virtual void				LoadFireParticles(LPCSTR section);
public:	
	static  void				UnloadFireParticles	();
protected:
	static STR_VECTOR*			m_pFireParticlesVector;
	static u32					m_dwMinBurnTime;
	static float				m_fStartBurnWoundSize;
	static float				m_fStopBurnWoundSize;


	virtual void				BloodyWallmarks			(const SHit& hit);
	static  void				LoadBloodyWallmarks		(LPCSTR section);
public:	
	static  void				UnloadBloodyWallmarks	();
	// on a triangle of the level that is met there, if blood stays on such a one
	static  void				PlaceBloodWallmark		(const collide::rq_result& surface, const Fvector& pos, float wallmark_size, IWallMarkArray *pwallmarks_vector);

	void						ClearBloodWounds		() {m_BloodWounds.clear();};
	// a blast or a shot tears him just now
	bool						IsTorn					() const;
	// one bite of a beast that eats : it tears lumps off, now and then a limb, and its muzzle is in blood
	void						EatFrom					(CEntityAlive& body);
	void						StainMuzzle				();
	// a beast takes what it has bitten off away in its teeth, till it lets it fall or the time is over
	void						TakeLimb				(CEntityAlive& body);
	void						DropLimb				()			{m_dwCarryLimbTime = 0;}
	bool						IsCarryingLimb			() const	{return g_Alive() && (Device.dwTimeGlobal < m_dwCarryLimbTime);}
protected:
	// false : the blood has met nothing within trace_dist and flies on. level : the least cosine between dir and the way into the surface
	virtual bool				PlaceBloodWallmark		(const Fvector& dir, const Fvector& start_pos, 
														float trace_dist, float wallmark_size,
														IWallMarkArray *pwallmarks_vector,
														float level = -1.f, collide::rq_target target = collide::rqtBoth);
	void						BloodySplash			(const SHit& hit, const Fvector& start_pos);
	void						ThrowBodyPieces			(const SHit& hit, const Fvector& start_pos, u32 count);
	bool						CanBeTorn				() const;
	bool						CanBeTorn				(const SHit& hit) const;		// by this blast
	void						AddLimbHit				(const SHit& hit);
	u16							FindLimb				(const Fvector& pos) const;		// the nearest one that still can come off, not the head
	CBodyPiece*					TearLimb				(u16 bone, const Fvector& velocity);
	void						UpdateTornLimbs			();
	void						UpdateStumps			();
	bool						SpendBlood				(const Fvector& pos);
	float						GetBloodScale			() const;	// 1 for a man

	// how much blood there is : 1 - as in the original game, 0 - as little as possible, above 1 the splashes come too
	static float				m_fBloodAmount;
	// so many rays with a mark and bursts of particles in a second, from one and from everybody together
	static u32					m_dwBloodLimit;
	static u32					m_dwBloodLimitAll;
	u32							m_dwBloodTime;			// what he has spent is paid for until then

	//информация о кровавых отметках на стенах, общая для всех CEntityAlive
	static FactoryPtr<IWallMarkArray>	*m_pBloodMarksVector;
	static float						m_fBloodMarkSizeMax;
	static float						m_fBloodMarkSizeMin;
	static float						m_fBloodMarkDistance;
	static float						m_fNominalHit;

	// what a hit of m_fNominalHit throws around him for each unit of m_fBloodAmount above 1
	struct SBloodSplash
	{
		float			marks;
		float			bursts;		// of particles
		float			angle;		// of the cone along the shot
		float			pieces;		// of the body
		LPCSTR			particles;

		void			load		(LPCSTR section, LPCSTR line, LPCSTR particles_line);
	};
	enum EBloodSplash {eSplashBody, eSplashHead, eSplashBlast, eSplashCount};
	static SBloodSplash					m_BloodSplashes[eSplashCount];
	static FactoryPtr<IWallMarkArray>	*m_pBloodSplashVector;
	static u32							m_dwBloodSplashMarksMax;	// of one hit
	static u32							m_dwBloodSplashBurstsMax;
	static float						m_fBloodSplashDistance;
	static Fvector2						m_BloodSplashNear;			// a shot from nearer than x is stronger y times
	static float						m_fMaxHit;					// a stronger one splashes no more than this

	// CBodyPiece
	static LPCSTR						m_szBodyPieces;				// models, a name for each
	static LPCSTR						m_szBodyPieceDrop;
	static u32							m_dwBodyPiecesMax;			// of one hit
	static float						m_fBodyPieceDrops;			// for each piece
	static float						m_fTearHit;					// a blast that is weaker leaves the body whole
	static LPCSTR						m_szTearBones;				// what hangs on one of them can come off
	static u32							m_dwTearLimbsMax;			// of one blast
	u32									m_dwTornLimbs;				// that shall come off when his body falls freely : a ragdoll begins with all of its bones
	Fvector								m_vTornVelocity;

	// what shots and bites do to a limb adds up, till it comes off
	struct SLimbHit
	{
		u16				bone;		// one of m_szTearBones
		float			left;		// of the damage that it bears
		Fvector			velocity;	// that the last of them gives it
	};
	static Fvector2						m_TearShots;				// the damage that a limb of a man bears, x - the head, y - the others
	xr_vector<SLimbHit>					m_LimbHits;

	// blood spurts from where a limb was
	struct SStump
	{
		u16				bone;		// that came off
		float			end_time;
		float			next_time;	// of a spurt
	};
	static float						m_fStumpTime;
	xr_vector<SStump>					m_Stumps;
	u32									m_dwCarryLimbTime;			// so long the beast has one in its teeth

	//текстурки капель крови
	static FactoryPtr<IWallMarkArray>	*m_pBloodDropsVector;
	//список ран с которых капает кровь
	
	DEFINE_VECTOR				(CWound*, WOUND_VECTOR, WOUND_VECTOR_IT);
	WOUND_VECTOR				m_BloodWounds;
	//размер раны, чтоб начала капать кровь
	static float				m_fStartBloodWoundSize;
	//размер раны, чтоб остановить кровь
	static float				m_fStopBloodWoundSize;
	static float				m_fBloodDropSize;

	//обновление ран, и рисование отметок от капающей крови
	virtual void				StartBloodDrops			(CWound* pWound);
	virtual void				UpdateBloodDrops		();
	void						UpdateBloodTrail		();
	void						PlaceBloodTrail			(const Fvector& to, float blood_size, u32 count_max);

	// drops and smears on the way of a wounded one
	static FactoryPtr<IWallMarkArray>	*m_pBloodSmearsVector;			// their strokes lie along x = z
	static FactoryPtr<IWallMarkArray>	*m_pBloodSmearsAcrossVector;	// along x = -z
	static float				m_fBloodSmearSize;
	static float				m_fBloodSmearShare;		// of the marks of the way, for a wound of 1
	static float				m_fBloodTrailStep;		// from mark to mark, for a wound of 1 and each unit of m_fBloodAmount above 1
	Fvector						m_vBloodPos;			// where the last of them is, of the dead - where his wound lies

	// under the wound of one who lies still, dead or alive
	void						StartBloodPool			();
	void						StopBloodPool			();
	void						UpdateBloodPool			();

	static FactoryPtr<IWallMarkArray>	*m_pBloodPoolVector;
	static float				m_fBloodPoolSizeMax;	// for one unit of m_fBloodAmount above 1
	static float				m_fBloodPoolGrowTime;
	u16							m_BloodPoolBone;		// of the wound, BI_NONE - nothing flows
	float						m_fBloodPoolSize;
	float						m_fBloodPoolTime;		// of its next step

	// they gather over one who has been dead for a while, and leave him when somebody comes near, when he is moved, in the rain, in a wind and at night
	void						UpdateFlies				();
	void						ScareFlies				();

	static LPCSTR				m_szFlies;
	static LPCSTR				m_szFliesSounds;
	static float				m_fFliesTime;			// seconds after his death
	CParticlesObject*			m_pFlies;
	ref_sound					m_FliesSound;
	Fvector						m_vFliesPos;
	float						m_fFliesComeTime;
	float						m_fFliesLookTime;		// when they look at him again


	//отношения между существами и персонажами в зоне
public:
	virtual	ALife::ERelationType tfGetRelationType	(const CEntityAlive *tpEntityAlive) const;
	virtual	bool				 is_relation_enemy	(const CEntityAlive *tpEntityAlive) const;	
public:	
	MONSTER_COMMUNITY*			monster_community;

private:
	CEntityCondition			*m_entity_condition;
	CMaterialManager			*m_material_manager;
	bool						b_eating;

protected:
	virtual	CEntityConditionSimple	*create_entity_condition	(CEntityConditionSimple* ec);

public:
	IC		CEntityCondition	&conditions					() const;
	IC		CMaterialManager	&material					() const {VERIFY(m_material_manager); return(*m_material_manager);}


protected:
	u32							m_ef_creature_type;
	u32							m_ef_weapon_type;
	u32							m_ef_detector_type;

public:
	virtual u32					ef_creature_type			() const;
	virtual u32					ef_weapon_type				() const;
	virtual u32					ef_detector_type			() const;

public:
	virtual	void				OnHitHealthLoss				(float NewHealth) {};	//вызывается если entity теряет здоровье
	virtual	void				OnCriticalHitHealthLoss		() {};	//вызывается если entity умрет от хита 
	virtual	void				OnCriticalWoundHealthLoss	() {};	//вызывается если entity умрет от потери крови 
	virtual void				OnCriticalRadiationHealthLoss() {};	//вызывается если entity умрет от радиации 

	virtual	CVisualMemoryManager*visual_memory				() const {return(0);}
	virtual	void				net_Relcase					(CObject *O);

public:
	virtual	Fvector				predict_position			(const float &time_to_check) const;
	virtual	Fvector				target_position				() const;
	IC		bool const			&is_agresive				() const;
	IC		void				is_agresive					(bool const &value);
	IC		bool const			&is_start_attack			() const;
	IC		void				is_start_attack				(bool const &value);

protected:
	u32							m_stun_time;				// of an explosion at his feet, in milliseconds
	u32							m_stun_recovery_time;		// then he comes to himself
	u32							m_stun_end_time;

public:
	virtual	void				stun						(float power, const Fvector &position);
	IC		bool				stunned						(u32 time = 0) const;	// for so long at least
	IC		float				awareness					() const;	// what he sees and hears : nothing while he is stunned, and more and more after it

public:
	static	float				GetBlindness				(const Fvector &eyes);	// so much of the sight smoke takes away within the next steps on all sides
	IC		float				blindness					() const;
	IC		bool				blinded						() const;	// he does not see his own hand
};

#include "entity_alive_inline.h"