#pragma once

#include "state_move_to_point.h"
#include "state_look_point.h"
#include "../../../cover_point.h"
#include "../monster_cover_manager.h"
#include "../monster_home.h"
#include "../ai_monster_squad.h"
#include "../ai_monster_squad_manager.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateMonsterAttackHideInCoverAbstract CStateMonsterAttackHideInCover<_Object>

#define HIDE_IN_COVER_MIN_DIST	12.f
#define HIDE_IN_COVER_MAX_DIST	40.f
#define HIDE_IN_COVER_TIME		10000	// he runs no longer than this
#define HIDE_IN_COVER_CAMP_TIME	4000	// and waits as long and up to twice as long

TEMPLATE_SPECIALIZATION
CStateMonsterAttackHideInCoverAbstract::CStateMonsterAttackHideInCover(_Object *obj) : inherited(obj)
{
	add_state	(eStateAttackCamp_Hide,	xr_new<CStateMonsterMoveToPointEx<_Object> >	(obj));
	add_state	(eStateAttackCamp_Camp,	xr_new<CStateMonsterLookToPoint<_Object> >		(obj));

	m_target_node			= u32(-1);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::initialize()
{
	inherited::initialize	();

	const CEntityAlive		*enemy = object->EnemyMan.get_enemy();
	Msg("PROBE_BEAST %s does not get at %s, %.1f m away and %.1f m higher, hides", *object->cName(), *enemy->cName(), enemy->Position().distance_to_xz(object->Position()), enemy->Position().y - object->Position().y); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::finalize()
{
	inherited::finalize			();
	lock_target_node			(u32(-1));
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::critical_finalize()
{
	inherited::critical_finalize();
	lock_target_node			(u32(-1));
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::lock_target_node(u32 node)
{
	CMonsterSquad			*squad = monster_squad().get_squad(object);
	if (m_target_node != u32(-1))	squad->unlock_cover	(m_target_node);
	if (node != u32(-1))			squad->lock_cover	(node);
	m_target_node			= node;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackHideInCoverAbstract::check_start_conditions()
{
	return (object->ability_hide_in_cover() && !object->enemy_accessible());
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackHideInCoverAbstract::check_completion()
{
	return (object->enemy_accessible());
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::reselect_state()
{
	select_state			((prev_substate == eStateAttackCamp_Hide) ? eStateAttackCamp_Camp : eStateAttackCamp_Hide);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::check_force_state()
{
	// the cover is a bad one
	if ((current_substate == eStateAttackCamp_Camp) && (object->HitMemory.get_last_hit_time() > get_state_current()->time_started()))
		select_state		(eStateAttackCamp_Hide);
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackHideInCoverAbstract::setup_substates()
{
	state_ptr				state = get_state_current();
	const Fvector			&enemy_pos = object->EnemyMan.get_enemy()->Position();

	if (current_substate == eStateAttackCamp_Hide) {
		// the one where he is now is locked, so it is another one
		const CCoverPoint	*point = object->CoverMan->find_cover(object->Home->get_home_point(), enemy_pos, HIDE_IN_COVER_MIN_DIST, HIDE_IN_COVER_MAX_DIST);
		lock_target_node	(point ? point->level_vertex_id() : object->Home->get_place_in_max_home_to_direction(Fvector().sub(object->Position(), enemy_pos)));

		SStateDataMoveToPointEx	data;
		data.vertex				= m_target_node;
		data.point				= ai().level_graph().vertex_position(data.vertex);
		data.action.action		= ACT_RUN;
		data.action.time_out	= HIDE_IN_COVER_TIME;
		data.completion_dist	= 1.f;
		data.time_to_rebuild	= 0;		// do not rebuild
		data.accelerated		= true;
		data.braking			= false;
		data.accel_type 		= eAT_Aggressive;
		data.action.sound_type	= MonsterSound::eMonsterSoundAggressive;
		data.action.sound_delay = object->db().m_dwAttackSndDelay;

		state->fill_data_with	(&data, sizeof(SStateDataMoveToPointEx));
		return;
	}

	if (current_substate == eStateAttackCamp_Camp) {
		SStateDataLookToPoint	data;
		data.point				= enemy_pos;
		data.action.action		= ACT_STAND_IDLE;
		data.action.time_out	= HIDE_IN_COVER_CAMP_TIME + Random.randI(HIDE_IN_COVER_CAMP_TIME);
		data.action.sound_type	= MonsterSound::eMonsterSoundThreaten;
		data.action.sound_delay = object->db().m_dwIdleSndDelay;

		state->fill_data_with	(&data, sizeof(SStateDataLookToPoint));
		return;
	}
}

#undef HIDE_IN_COVER_MIN_DIST
#undef HIDE_IN_COVER_MAX_DIST
#undef HIDE_IN_COVER_TIME
#undef HIDE_IN_COVER_CAMP_TIME
#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterAttackHideInCoverAbstract
