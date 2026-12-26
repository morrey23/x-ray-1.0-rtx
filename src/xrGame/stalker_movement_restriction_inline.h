////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_movement_restriction_inline.h
//	Created 	: 25.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker movement restriction inline functions
////////////////////////////////////////////////////////////////////////////

#pragma once

IC	CStalkerMovementRestrictor::CStalkerMovementRestrictor	(CAI_Stalker *object, bool use_enemy_info, bool notify_agent_manager)
{
	m_object				= object;
	m_agent_manager			= &object->agent_manager();
	m_use_enemy_info		= use_enemy_info;
	m_notify_agent_manager	= notify_agent_manager;
	m_comrades				= object->comrades();
	m_partners				= m_agent_manager->plan().partners(object);
	if (use_enemy_info)
		m_flee_positions	= object->flee_positions();
}

IC	bool CStalkerMovementRestrictor::operator()				(const CCoverPoint *cover) const
{
	return					(!behind_enemy(cover) && m_agent_manager->location().suitable(m_object,cover,m_use_enemy_info));
}

// he does not run past the one from whom he runs
IC	bool CStalkerMovementRestrictor::behind_enemy			(const CCoverPoint *cover) const
{
	float const				distance_sqr = cover->position().distance_to_sqr(m_object->Position());
	return					(std::any_of(m_flee_positions.begin(),m_flee_positions.end(),[&](const Fvector &position) { return cover->position().distance_to_sqr(position) < distance_sqr; }));
}

IC	float CStalkerMovementRestrictor::comrades_value		(const CCoverPoint *cover) const
{
	return					(m_object->comrades_value(cover->position(),m_comrades,m_partners));
}

IC	float CStalkerMovementRestrictor::weight				(const CCoverPoint *cover) const
{
	static const float		half_value = 10.f;	// a place that is worse by so many metres is worth half as much
	return					(m_agent_manager->location().danger(cover,m_object)*m_agent_manager->plan().weight(cover,m_object)*half_value/(half_value + comrades_value(cover)));
}

IC	void CStalkerMovementRestrictor::finalize				(const CCoverPoint *cover) const
{
	if (m_notify_agent_manager)
		m_agent_manager->location().make_suitable	(m_object,cover);
}
