////////////////////////////////////////////////////////////////////////////
//	Module 		: base_monster_misc.cpp
//	Created 	: 26.05.2003
//  Modified 	: 26.05.2003
//	Author		: Serge Zhem
//	Description : Miscellanious functions for all the biting monsters
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "base_monster.h"
#include "../../../entitycondition.h"
#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../ai_object_location.h"
#include "../../../restricted_object.h"
#include "../control_path_builder.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////
// Входные воздействия 
// Зрение, слух, вероятность победы, выгодность противника
void CBaseMonster::UpdateMemory()
{
	// Обновить память
	EnemyMemory.update			();
	SoundMemory.UpdateHearing	();	
	CorpseMemory.update			();
	HitMemory.update			();
	
	// обновить менеджеры врагов и трупов
	EnemyMan.update				();	
	CorpseMan.update			();

	if (!EnemyMan.get_enemy() || can_reach(*EnemyMan.get_enemy()))	m_time_enemy_accessible = time();
		
	// remove hit info from objects that are corpses
	

	hear_dangerous_sound = hear_interesting_sound = false;
	SoundElem se;
	
	if (SoundMemory.IsRememberSound()) {
		SoundMemory.GetSound(se,hear_dangerous_sound);
		hear_interesting_sound = !hear_dangerous_sound;
	}

	// Setup is own additional flags
	m_bDamaged		= ((conditions().GetHealth() < db().m_fDamagedThreshold) ? true : false);
	
	m_bAggressive	=	hear_dangerous_sound || (EnemyMan.get_enemies_count() > 0) || 
						HitMemory.is_hit();

}

// no path leads to one who has climbed on something, only teeth or a leap may get him there
bool CBaseMonster::can_reach(const CEntityAlive &enemy)
{
	static const float			max_distance = 1.2f;

	const Fvector				&position = enemy.Position();
	const u32					vertex_id = enemy.ai_location().level_vertex_id();
	if (ai().level_graph().valid_vertex_id(vertex_id) &&
		(ai().level_graph().vertex_position(vertex_id).distance_to_xz(position) < max_distance) &&
		(position.y - ai().level_graph().vertex_plane_y(vertex_id, position.x, position.z) < reach_height(eReachLeap)) &&
		movement().restrictions().accessible(position))
		return					(true);

	const bool					bites = !MeleeChecker.should_stop_melee(&enemy) && (position.y - Position().y < reach_height(eReachBite));
	return						(bites || can_use_agressive_jump(&enemy));
}

// he does not give up at once
bool CBaseMonster::enemy_accessible()
{
	static const u32			memory_time = 3000;
	return						(m_time_enemy_accessible + memory_time > time());
}


