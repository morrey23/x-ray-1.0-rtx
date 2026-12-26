#pragma once
#include "../BaseMonster/base_monster.h"
#include "../telekinesis.h"
#include "../anim_triple.h"
#include "../scanning_ability.h"
#include "../../../script_export_space.h"

class CCharacterPhysicsSupport;
class CBurerFastGravi;

class CBurer :	public CBaseMonster,
				public CTelekinesis,
				public CScanningAbility<CBurer> {

	typedef		CBaseMonster				inherited;

private:
	xr_vector<CObject*>	m_nearest;

public:
	typedef		CScanningAbility<CBurer>	TScanner;


	static		bool	can_scan;

				u32		last_hit_frame;
				u32		time_last_scan;
	

	typedef		CTelekinesis				TTelekinesis;

	struct	GraviObject {
		bool		active;
		Fvector		cur_pos;
		Fvector		target_pos;
		Fvector		from_pos;

		u32			time_last_update;

		const CEntityAlive *enemy;
		
		GraviObject() {
			active = false;
			enemy = 0;
		}
		
		
		void		activate(const CEntityAlive *e, const Fvector &cp, const Fvector &tp) {
			active				= true;
			from_pos			= cp;
			cur_pos				= cp;
			target_pos			= tp;
			time_last_update	= Device.dwTimeGlobal;
			enemy				= e;
		}

		void		deactivate() {
			active = false;
		}

	} m_gravi_object;

	LPCSTR	 particle_gravi_wave;
	LPCSTR   particle_gravi_prepare;
	LPCSTR	 particle_tele_object;

	//////////////////////////////////////////////////////////////////////////
	// Sounds
	ref_sound	sound_gravi_wave;
	ref_sound	sound_scan;
	
	ref_sound	sound_tele_hold;
	ref_sound	sound_tele_throw;

	enum EBurerSounds {
		eAdditionalSounds			= MonsterSound::eMonsterSoundCustom,

		eMonsterSoundGraviAttack	= eAdditionalSounds | 0,
		eMonsterSoundTeleAttack		= eAdditionalSounds | 1,
	};	
	//////////////////////////////////////////////////////////////////////////



	u32		m_gravi_cooldown;
	float	m_gravi_min_dist;
	float	m_gravi_max_dist;
	u32		m_gravi_speed;
	u32		m_gravi_step;
	u32		m_gravi_time_to_hold;
	float	m_gravi_radius;
	float	m_gravi_impulse_to_objects;
	float	m_gravi_impulse_to_enemy;
	float	m_gravi_hit_power;
	

	u32		m_tele_max_handled_objects;
	u32		m_tele_max_time;
	u32		m_tele_time_to_hold;
	float	m_tele_min_distance;
	float	m_tele_max_distance;
	float	m_tele_raise_speed;
	float	m_tele_fly_velocity;
	float	m_tele_object_height;
	float	m_tele_object_min_mass;
	float	m_tele_object_max_mass;
	float	m_tele_find_radius;


	bool	m_shield_active;
	LPCSTR	particle_fire_shield;
	u32		m_shield_cooldown;
	u32		m_shield_time;
	LPCSTR	m_shield_keep_particle;
	u32		m_shield_keep_particle_period;

	// he keeps between them and runs away from one who is nearer
	float	m_runaway_distance;
	float	m_normal_distance;
	u32		m_max_runaway_time;

	CBurerFastGravi	*m_fast_gravi;

public:
					CBurer				();
	virtual			~CBurer				();	


	virtual void	reinit				();
	virtual void	reload				(LPCSTR section);

	virtual void	Load				(LPCSTR section);

	virtual void	net_Destroy			();
	virtual void	net_Relcase			(CObject *O);
	virtual	void	shedule_Update		(u32 dt);
	virtual void	UpdateCL			();
	virtual	void	Hit					(SHit* pHDS);
	virtual void	Die					(CObject* who);
			void	ProcessTurn			();
	virtual void	CheckSpecParams		(u32 spec_params);

			void	UpdateGraviObject	();

			void	StartGraviPrepare	();
			void	StopGraviPrepare	();

			CPhysicsShellHolder	*FindGrenade();		// near him and about to explode

			void	StartTeleObjectParticle(CGameObject *pO);
			void	StopTeleObjectParticle(CGameObject *pO);

			void	ActivateShield		() {m_shield_active = true;}
			void	DeactivateShield	() {m_shield_active = false;}

			bool	need_shotmark() const { return !m_shield_active; }

			bool	is_enemy_reloading	();

			// the weapon that aims at him is felt more and more, then he pulls it out of the hands
			bool	is_aimed_at			() const {return (m_anti_aim_level >= 1.f);}
			void	pull_weapon			();

	virtual bool	ability_distant_feel() {return true;}

	virtual void	on_scanning			();
	virtual void	on_scan_success		();

private:
			void	update_anti_aim		(u32 dt);

	float	m_anti_aim_level;
	u32		m_time_next_anti_aim;
	u32		m_anti_aim_timeout;
	float	m_anti_aim_max_angle;
	float	m_anti_aim_detection_gain_speed;
	float	m_anti_aim_detection_loose_speed;
	float	m_weapon_drop_velocity;
	float	m_weapon_drop_stamina_k;
	float	m_weight_to_stamina_hit;

public:
	SAnimationTripleData	anim_triple_gravi;
	SAnimationTripleData	anim_triple_tele;


#ifdef DEBUG
	virtual CBaseMonster::SDebugInfo show_debug_info();
#endif


	DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CBurer)
#undef script_type_list
#define script_type_list save_type_list(CBurer)
