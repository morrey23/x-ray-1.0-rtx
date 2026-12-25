////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_data.cpp
//	Created 	: 13.10.2005
//  Modified 	: 13.10.2005
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation data
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_data.h" 
#include "ai_monster_space.h"

CStalkerAnimationData::CStalkerAnimationData	(IKinematicsAnimated *skeleton_animated)
{
	m_part_animations.Load		(skeleton_animated,"");
	// a damaged man has not all the motions, he takes the usual ones instead
	m_part_animations.A[MonsterSpace::eBodyStateStandDamaged].Load	(skeleton_animated,state_names[MonsterSpace::eBodyStateStand],state_names[MonsterSpace::eBodyStateStandDamaged]);
	m_head_animations.Load		(skeleton_animated,"");
	m_global_animations.Load	(skeleton_animated,"item_");
}
