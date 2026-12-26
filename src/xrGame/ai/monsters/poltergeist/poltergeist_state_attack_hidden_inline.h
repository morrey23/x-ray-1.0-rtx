#pragma once

#include "../../../sound_player.h"
#include "../states/monster_state_home_point_attack.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStatePoltergeistAttackHiddenAbstract CStatePoltergeistAttackHidden<_Object>

TEMPLATE_SPECIALIZATION
CStatePoltergeistAttackHiddenAbstract::CStatePoltergeistAttackHidden(_Object *obj) : inherited(obj)
{
	add_state	(eStateAttack_MoveToHomePoint,	xr_new<CStateMonsterAttackMoveToHomePoint<_Object> >(obj));
}

TEMPLATE_SPECIALIZATION
void CStatePoltergeistAttackHiddenAbstract::initialize()
{
	inherited::initialize();
	m_time_select_side = 0;
	object->path().prepare_builder();
}

TEMPLATE_SPECIALIZATION
void CStatePoltergeistAttackHiddenAbstract::execute()
{
	if (check_home_point()) {
		select_state					(eStateAttack_MoveToHomePoint);
		get_state_current()->execute	();
		return;
	}
	if (current_substate != u32(-1)) {
		get_state_current()->critical_finalize	();
		current_substate				= u32(-1);
	}

	select_target_point					();
	object->path().set_target_point		(m_target.point, m_target.node);
	object->path().set_rebuild_time		(200);
	object->path().set_distance_to_end	(3.f);
	object->path().set_use_covers		(false);

	object->anim().m_tAction			= ACT_RUN;
	object->anim().accel_activate	(eAT_Aggressive);
	object->anim().accel_set_braking (false);
	object->sound().play				(MonsterSound::eMonsterSoundAggressive, 0,0,object->db().m_dwAttackSndDelay);
}

TEMPLATE_SPECIALIZATION
bool CStatePoltergeistAttackHiddenAbstract::check_home_point()
{
	if (current_substate == eStateAttack_MoveToHomePoint)
		return (!get_state_current()->check_completion());

	return (get_state(eStateAttack_MoveToHomePoint)->check_start_conditions());
}

// The next point of the circle, on the widest one that has a place for it : in a room he comes nearer
TEMPLATE_SPECIALIZATION
void CStatePoltergeistAttackHiddenAbstract::select_target_point()
{
	static const u32	points = 12;
	static const float	max_height = 3.f;		// the same floor

	if (m_time_select_side < time()) {
		m_left_side			= (Random.randI(2) == 0);
		m_time_select_side	= time() + iFloor(1000.f*object->get_fly_around_change_direction_time());
	}

	const CLevelGraph	&graph = ai().level_graph();
	const Fvector		center = object->EnemyMan.get_enemy_position();
	const float			heading = Fvector().sub(object->Position(), center).getH();

	for (float factor = 1.f; factor > .25f; factor -= .15f)
		for (u32 i = 1; i < points; ++i) {
			Fvector		point = Fvector().setHP(heading + (m_left_side ? -1.f : 1.f)*PI_MUL_2*float(i)/float(points), 0.f);
			point.mul	(factor*object->get_fly_around_distance()).add(center);
			point.y		+= .5f;		// the floor is looked for below it
			if (!graph.valid_vertex_position(point))	continue;

			const u32	node = graph.vertex_id(point);
			if (!graph.valid_vertex_id(node) || !object->control().path_builder().accessible(node))	continue;

			point.y		= graph.vertex_plane_y(node, point.x, point.z);
			if (_abs(point.y - center.y) > max_height)	continue;

			m_target.point	= point;
			m_target.node	= node;
			return;
		}

	m_target.node		= object->ai_location().level_vertex_id();
	m_target.point		= graph.vertex_position(m_target.node);
}

#undef TEMPLATE_SPECIALIZATION
#undef CStatePoltergeistAttackHiddenAbstract