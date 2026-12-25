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
}

IC	bool CStalkerMovementRestrictor::operator()				(const CCoverPoint *cover) const
{
	return					(m_agent_manager->location().suitable(m_object,cover,m_use_enemy_info));
}

IC	float CStalkerMovementRestrictor::comrades_value		(const CCoverPoint *cover) const
{
	return					(m_object->comrades_value(cover->position(),m_comrades));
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
