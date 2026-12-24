////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_cover.cpp
//	Created 	: 25.04.2006
//  Modified 	: 25.04.2006
//	Author		: Dmitriy Iassenev
//	Description : 
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "ai_stalker.h"
#include "../../cover_point.h"
#include "../../cover_evaluators.h"
#include "../../inventory_item.h"
#include "../../ai_space.h"
#include "../../cover_manager.h"
#include "../../stalker_movement_restriction.h"
#include "../../level_graph.h"
#include "../../stalker_movement_manager.h"
#include "../../memory_manager.h"
#include "../../enemy_manager.h"
#include "../../weapon.h"
#include "../../ai_debug.h"
#include "../../../Include/xrRender/KinematicsAnimated.h"

extern const float MIN_SUITABLE_ENEMY_DISTANCE = 3.f;

#ifdef _DEBUG
static int g_advance_search_count		= 0;
static int g_near_cover_search_count	= 0;
static int g_far_cover_search_count		= 0;
#endif

void CAI_Stalker::subscribe_on_best_cover_changed	(const on_best_cover_changed_delegate &delegate)
{
	VERIFY								(m_cover_delegates.end() == std::find(m_cover_delegates.begin(),m_cover_delegates.end(),delegate));
	m_cover_delegates.push_back			(delegate);
}

void CAI_Stalker::unsubscribe_on_best_cover_changed	(const on_best_cover_changed_delegate &delegate)
{
	cover_delegates::iterator			I = std::find(m_cover_delegates.begin(),m_cover_delegates.end(),delegate);
	VERIFY								(I != m_cover_delegates.end());
	m_cover_delegates.erase				(I);
}

void CAI_Stalker::on_best_cover_changed				(const CCoverPoint *new_cover, const CCoverPoint *old_cover)
{
	cover_delegates::const_iterator		I = m_cover_delegates.begin();
	cover_delegates::const_iterator		E = m_cover_delegates.end();
	for ( ; I != E; ++I)
		(*I)							(new_cover,old_cover);
}

void CAI_Stalker::compute_enemy_distances			(float &minimum_enemy_distance, float &maximum_enemy_distance)
{
	minimum_enemy_distance				= MIN_SUITABLE_ENEMY_DISTANCE;
	maximum_enemy_distance				= 170.f;

	if (!best_weapon())
		return;

	// a cover farther than the maximum is taken only if it is on the way to the enemy, nearer than the minimum - on the way from him
	switch (best_weapon()->object().ef_weapon_type()) {
		// pistols
		case 5 : {
			maximum_enemy_distance		= 20.f;
			break;
		}
		// shotguns
		case 9 : {
			maximum_enemy_distance		= 10.f;
			break;
		}
		// sniper rifles
		case 11 :
		case 12 : {
			minimum_enemy_distance		= 25.f;
			break;
		}
	}
}

const CCoverPoint *CAI_Stalker::find_best_cover		(const Fvector &position_to_cover_from)
{
	float								minimum_enemy_distance, maximum_enemy_distance;
	compute_enemy_distances				(minimum_enemy_distance,maximum_enemy_distance);

#ifdef _DEBUG
//	Msg									("* [%6d][%s] search for new cover performed",Device.dwTimeGlobal,*cName());
#endif
	if (const CCoverPoint *smart_cover = find_best_smart_cover(position_to_cover_from))
		return							(smart_cover);

#ifdef _DEBUG
	++g_near_cover_search_count;
#endif
	m_ce_best->setup					(position_to_cover_from,minimum_enemy_distance,maximum_enemy_distance,minimum_enemy_distance);
	const CCoverPoint					*point = ai().cover_manager().best_cover(Position(),10.f,*m_ce_best,CStalkerMovementRestrictor(this,true));
	if (point)
		return							(point);

#ifdef _DEBUG
	++g_far_cover_search_count;
#endif
	// a long run is worth a cover ten metres off, or half of what the weapon needs
	minimum_enemy_distance				= _min(_max(minimum_enemy_distance,10.f),.5f*maximum_enemy_distance);
	m_ce_best->setup					(position_to_cover_from,minimum_enemy_distance,maximum_enemy_distance,minimum_enemy_distance);
	point								= ai().cover_manager().best_cover(Position(),30.f,*m_ce_best,CStalkerMovementRestrictor(this,true));
	return								(point);
}

bool CAI_Stalker::can_use_smart_covers				() const
{
	if (!psAI_Flags.test(aiUseSmartCovers))
		return							(false);

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being())
		return							(false);

	// the poses are made for automatic rifles
	CWeapon								*weapon = smart_cast<CWeapon*>(best_weapon());
	return								(weapon && (weapon->animation_slot() == 2));
}

const CCoverPoint *CAI_Stalker::find_best_smart_cover	(const Fvector &position_to_cover_from)
{
	static const float					radius = 20.f, min_enemy_distance = 8.f, max_cover_value = .7f;
	static const int					max_count = 16;	// the search costs rays

	if (!can_use_smart_covers())
		return							(0);

	xr_vector<CCoverPoint*>				covers;
	ai().cover_manager().covers().nearest	(Position(),radius,covers);
	std::sort							(covers.begin(),covers.end(),[this](const CCoverPoint *left, const CCoverPoint *right) {
		return							(left->position().distance_to_sqr(Position()) < right->position().distance_to_sqr(Position()));
	});

	CStalkerMovementRestrictor			restrictor(this,true);
	int									count = 0;
	for (const CCoverPoint *cover : covers) {
		if (_abs(cover->position().y - Position().y) > 3.f)
			continue;

		if (cover->position().distance_to_sqr(position_to_cover_from) < _sqr(min_enemy_distance))
			continue;

		float							yaw, pitch;
		Fvector().sub					(position_to_cover_from,cover->position()).getHP(yaw,pitch);
		if (ai().level_graph().cover_in_direction(yaw,cover->level_vertex_id()) > max_cover_value)
			continue;

		if (!movement().restrictions().accessible(cover->position()) || !restrictor(cover))
			continue;

		if (best_loophole(*cover,position_to_cover_from)) {
			restrictor.finalize			(cover);
			return						(cover);
		}

		if (++count == max_count)
			break;
	}

	return								(0);
}

const smart_cover::loophole *CAI_Stalker::best_loophole	(const CCoverPoint &cover, const Fvector &position_to_cover_from)
{
	if (!can_use_smart_covers())
		return							(0);

	bool								actual = m_best_loophole_cover == &cover;
	if (actual && m_best_loophole.m_description)
		actual							= m_best_loophole.in_fov(position_to_cover_from);
	else
		actual							= actual && (m_best_loophole_enemy_position.distance_to_sqr(position_to_cover_from) < _sqr(2.f));

	if (!actual) {
		m_best_loophole					= smart_cover::best_loophole(cover.position(),position_to_cover_from,this);
		m_best_loophole_cover			= &cover;
		m_best_loophole_enemy_position	= position_to_cover_from;

		// there are visuals whose animations know nothing about covers
		if (m_best_loophole.m_description && !m_best_loophole.m_description->motion(*smart_cast<IKinematicsAnimated*>(Visual()),"attack_in"))
			m_best_loophole				= smart_cover::loophole();
	}

	return								(m_best_loophole.m_description ? &m_best_loophole : 0);
}

float CAI_Stalker::best_cover_value					(const Fvector &position_to_cover_from)
{
	m_ce_best->setup					(position_to_cover_from,MIN_SUITABLE_ENEMY_DISTANCE,170.f,MIN_SUITABLE_ENEMY_DISTANCE);
	m_ce_best->initialize				(Position(),true);
	m_ce_best->evaluate					(m_best_cover,CStalkerMovementRestrictor(this,true).weight(m_best_cover));
	return								(m_ce_best->best_value());
}

void CAI_Stalker::best_cover_can_try_advance		()
{
	if (!m_best_cover_actual)
		return;

	if (m_best_cover_advance_cover == m_best_cover)
		return;

	m_best_cover_can_try_advance		= true;
}

void CAI_Stalker::update_best_cover_actuality		(const Fvector &position_to_cover_from)
{
	if (!m_best_cover_actual)
		return;

	if (!m_best_cover)
		return;

	if (m_best_cover->position().distance_to_sqr(position_to_cover_from) < _sqr(MIN_SUITABLE_ENEMY_DISTANCE)) {
		m_best_cover_actual				= false;
		return;
	}

	float								cover_value = best_cover_value(position_to_cover_from);
	if (cover_value >= m_best_cover_value + 1.f) {
		m_best_cover_actual				= false;
		return;
	}

//	if (cover_value >= 1.5f*m_best_cover_value) {
//		m_best_cover_actual				= false;
//		Msg								("* [%6d][%s] cover became too bad2",Device.dwTimeGlobal,*cName());
//		return;
//	}

	if (!m_best_cover_can_try_advance)
		return;

	if (m_best_cover_advance_cover == m_best_cover)
		return;

	m_best_cover_advance_cover			= m_best_cover;
	m_best_cover_can_try_advance		= false;

#ifdef _DEBUG
//	Msg									("* [%6d][%s] advance search performed",Device.dwTimeGlobal,*cName());
#endif
#ifdef _DEBUG
	++g_advance_search_count;
#endif
	float								minimum_enemy_distance, maximum_enemy_distance;
	compute_enemy_distances				(minimum_enemy_distance,maximum_enemy_distance);
	m_ce_best->setup					(position_to_cover_from,minimum_enemy_distance,maximum_enemy_distance,minimum_enemy_distance);
	m_best_cover						= ai().cover_manager().best_cover(Position(),10.f,*m_ce_best,CStalkerMovementRestrictor(this,true));
}

const CCoverPoint *CAI_Stalker::best_cover			(const Fvector &position_to_cover_from)
{
	update_best_cover_actuality			(position_to_cover_from);

	if (m_best_cover_actual)
		return							(m_best_cover);

	m_best_cover_actual					= true;

	const CCoverPoint					*best_cover = find_best_cover(position_to_cover_from);
	if (best_cover != m_best_cover) {
		on_best_cover_changed			(best_cover,m_best_cover);
		m_best_cover					= best_cover;
		m_best_cover_advance_cover		= 0;
		m_best_cover_can_try_advance	= false;
	}
	m_best_cover_value					= m_best_cover ? best_cover_value(position_to_cover_from) : flt_max;

	return								(m_best_cover);
}

void CAI_Stalker::on_restrictions_change			()
{
	inherited::on_restrictions_change	();
	m_best_cover_actual					= false;
#ifdef _DEBUG
	Msg									("* [%6d][%s] on_restrictions_change",Device.dwTimeGlobal,*cName());
#endif
}

void CAI_Stalker::on_enemy_change					(const CEntityAlive *enemy)
{
	inherited::on_enemy_change			(enemy);
	m_item_actuality					= false;
	m_best_cover_actual					= false;
#ifdef _DEBUG
//	Msg									("* [%6d][%s] on_enemy_change",Device.dwTimeGlobal,*cName());
#endif
}

void CAI_Stalker::on_danger_location_add			(const CDangerLocation &location)
{
	if (!m_best_cover)
		return;

	if (m_best_cover->position().distance_to_sqr(location.position()) <= _sqr(location.m_radius)) {
#ifdef _DEBUG
//		Msg								("* [%6d][%s] on_danger_add",Device.dwTimeGlobal,*cName());
#endif
		m_best_cover_actual				= false;
	}
}

void CAI_Stalker::on_danger_location_remove			(const CDangerLocation &location)
{
	if (!m_best_cover) {
		if (Position().distance_to_sqr(location.position()) <= _sqr(location.m_radius)) {
#ifdef _DEBUG
//			Msg							("* [%6d][%s] on_danger_remove",Device.dwTimeGlobal,*cName());
#endif
			m_best_cover_actual			= false;
		}

		return;
	}

	if (m_best_cover->position().distance_to_sqr(location.position()) <= _sqr(location.m_radius)) {
#ifdef _DEBUG
//		Msg								("* [%6d][%s] on_danger_remove",Device.dwTimeGlobal,*cName());
#endif
		m_best_cover_actual				= false;
	}
}

void CAI_Stalker::on_cover_blocked					(const CCoverPoint *cover)
{
#ifdef _DEBUG
//	Msg									("* [%6d][%s] cover is blocked",Device.dwTimeGlobal,*cName());
#endif
	m_best_cover_actual					= false;
}
