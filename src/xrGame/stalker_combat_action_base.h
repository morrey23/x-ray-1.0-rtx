////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_action_base.h
//	Created 	: 25.03.2004
//  Modified 	: 12.01.2007
//	Author		: Dmitriy Iassenev
//	Description : Stalker base combat action 
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "stalker_base_action.h"

class CCoverPoint;

class CStalkerActionCombatBase : public CStalkerActionBase {
protected: 
	typedef CStalkerActionBase inherited;

protected:
	// how he goes before the eyes of the enemy
	enum EWay {
		eWayFree		= u32(0),	// nobody watches him, he goes as he likes
		eWayGo,						// he only goes
		eWayFire,					// he goes and may fire
	};

private:
	Fvector				m_start_position;		// the way to a place is counted from here
	float				m_turn_value;			// from 0 to 1, the less, the sooner a novice turns his back
	u32					m_enemy_moved_time;		// the one whom he steals up to has made his last step
	u32					m_freeze_start_time;	// 0 : he goes
	u32					m_freeze_end_time;
	const CCoverPoint	*m_freeze_cover;		// at arm's length, 0 : he stays where he is

public:
						CStalkerActionCombatBase	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		finalize					();
			void		select_queue_params			(const float &enemy_distance, u32 &min_queue_size, u32 &max_queue_size, u32 &min_queue_interval, u32 &max_queue_interval) const;
			bool		fire_make_sense				() const;
			bool		enemy_see_me				() const;
			bool		hears_monster				() const;	// that he does not see
			void		fire						();
			bool		fire_at_thing				();			// a barrel near the enemy, false if there is none
			void		hit							(const CEntityAlive &enemy, const Fvector &direction, float power, float impulse, LPCSTR bone_name);	// with his hands or with a thing
			void		shake						(CEntityAlive &enemy, const Fvector &direction, float factor);	// the camera, if it is the actor
			float		enemy_distance				() const;
			void		aim_ready					();
			void		aim_ready_force_full		();
			void		look_around					(const Fvector &enemy_position);
			bool		closed						(float angle) const;
			EWay		go_from_enemy				(const Fvector &destination);
			bool		detour						(const Fvector &enemy_position);
			bool		freeze						(const CEntityAlive &enemy);	// true while he must not stir
			void		play_panic_sound			();
			void		play_attack_sound			();
			void		play_start_search_sound		();
};
