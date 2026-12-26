////////////////////////////////////////////////////////////////////////////
//	Module 		: agent_plan_manager_inline.h
//	Created 	: 25.12.2026
//  Modified 	: 25.12.2026
//	Description : Agent plan manager inline functions
////////////////////////////////////////////////////////////////////////////

#pragma once

IC	CAgentPlanManager::CAgentPlanManager		(CAgentManager *object)
{
	VERIFY				(object);
	m_object			= object;
	m_smoke_time		= 0;
	m_thing_time		= 0;
	m_avenger_mask		= 0;
	m_avenged_id		= u16(-1);
	m_avenge_time		= 0;
	clear				();
}

IC	CAgentManager &CAgentPlanManager::object	() const
{
	VERIFY				(m_object);
	return				(*m_object);
}

IC	void CAgentPlanManager::on_thing_used		()
{
	m_thing_time		= Device.dwTimeGlobal;
}

IC	void CAgentPlanManager::on_smoke_thrown		()
{
	m_smoke_time		= Device.dwTimeGlobal;
}

IC	CAgentPlanManager::EPlan CAgentPlanManager::current_plan	() const
{
	return				(m_plan);
}

IC	const CCoverPoint *CAgentPlanManager::drag_cover	() const
{
	return				(m_drag_cover);
}
