////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_action_base.h
//	Created 	: 25.03.2004
//  Modified 	: 12.01.2007
//	Author		: Dmitriy Iassenev
//	Description : Stalker base combat action 
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "stalker_base_action.h"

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

public:
						CStalkerActionCombatBase	(CAI_Stalker *object, LPCSTR action_name = "");
	virtual void		initialize					();
	virtual void		finalize					();
			void		select_queue_params			(const float &enemy_distance, u32 &min_queue_size, u32 &max_queue_size, u32 &min_queue_interval, u32 &max_queue_interval) const;
			bool		fire_make_sense				() const;
			bool		enemy_see_me				() const;
			void		fire						();
			void		aim_ready					();
			void		aim_ready_force_full		();
			void		look_around					(const Fvector &enemy_position);
			EWay		go_from_enemy				(const Fvector &destination);
			bool		detour						(const Fvector &enemy_position);
			void		play_panic_sound			(u32 max_start_time = 0, u32 min_start_time = 0, u32 max_stop_time = 0, u32 min_stop_time = 0, u32 id = u32(-1));
			void		play_attack_sound			(u32 max_start_time = 0, u32 min_start_time = 0, u32 max_stop_time = 0, u32 min_stop_time = 0, u32 id = u32(-1));
			void		play_start_search_sound		(u32 max_start_time = 0, u32 min_start_time = 0, u32 max_stop_time = 0, u32 min_stop_time = 0, u32 id = u32(-1));
};
