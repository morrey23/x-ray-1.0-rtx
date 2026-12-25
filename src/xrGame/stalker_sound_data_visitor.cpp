////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_sound_data_visitor.cpp
//	Created 	: 02.02.2005
//  Modified 	: 02.02.2005
//	Author		: Dmitriy Iassenev
//	Description : Stalker sound data visitor
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_sound_data_visitor.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/stalker/ai_stalker_space.h"
#include "stalker_sound_data.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "memory_manager.h"
#include "hit_memory_manager.h" 
#include "visual_memory_manager.h"
#include "enemy_manager.h"
#include "danger_manager.h"
#include "sound_player.h"

const float GRENADE_ALARM_DISTANCE	= 15.f;		// by rank_hearing

CStalkerSoundDataVisitor::~CStalkerSoundDataVisitor	()
{
}

void CStalkerSoundDataVisitor::visit				(CStalkerSoundData *data)
{
	if (object().is_relation_enemy(&data->object()))
		return;

	const CDangerObject				*danger = data->object().memory().danger().selected();
	bool							grenade = danger && danger->dependent_object();
	if	(
			grenade &&
			object().g_Alive() &&
			data->object().sound().active_sound_type(u32(StalkerSpace::eStalkerSoundMaskGrenadeAlarm)) &&
			(object().Position().distance_to(data->object().Position()) < GRENADE_ALARM_DISTANCE*object().rank_hearing())
		)
		object().notice_grenade		(danger->object(),smart_cast<const CGameObject*>(danger->dependent_object()));

	if (object().memory().enemy().selected())
		return;

	if (!data->object().memory().enemy().selected()) {
		if (!object().memory().danger().selected() && danger && !grenade)
			object().memory().danger().add	(*danger);
		return;
	}

	if (data->object().memory().enemy().selected()->getDestroy())
		return;

	if (!object().is_relation_enemy(data->object().memory().enemy().selected()))
		return;

	if (!data->object().g_Alive())
		return;

	if (!object().g_Alive())
		return;
#ifdef DEBUG
	Msg								("%s : Adding fiction hit by sound info from stalker %s",*object().cName(),*data->object().cName());
#endif //#ifdef DEBUG
	object().memory().make_object_visible_somewhen	(data->object().memory().enemy().selected());

//	const MemorySpace::CHitObject	*m = data->object().memory().hit().hit(data->object().memory().enemy().selected());
//	if (!m)
//		return;
//	object().memory().hit().add		(*m);
}
