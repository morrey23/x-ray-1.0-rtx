#pragma once

IC	CEntityCondition &CEntityAlive::conditions	() const
{
	VERIFY		(m_entity_condition);
	return		(*m_entity_condition);
}
 
IC	bool const &CEntityAlive::is_agresive		() const
{
	return		(m_is_agresive);
}

IC	void CEntityAlive::is_agresive				(bool const &value)
{
	m_is_agresive = value;
}

IC	bool const &CEntityAlive::is_start_attack	() const
{
	return		(m_is_start_attack);
}

IC	void CEntityAlive::is_start_attack			(bool const &value)
{
	m_is_start_attack = value;
}

IC	bool CEntityAlive::stunned					(u32 time) const
{
	return		(Device.dwTimeGlobal + time < m_stun_end_time);
}

IC	float CEntityAlive::blindness				() const
{
	return		(GetBlindness(Fvector().set(Position().x,Position().y + .85f*BoundingBox().max.y,Position().z)));
}

IC	bool CEntityAlive::blinded					() const
{
	return		(blindness() > .75f);
}

IC	float CEntityAlive::awareness				() const
{
	if (!m_stun_end_time || (Device.dwTimeGlobal >= m_stun_end_time + m_stun_recovery_time))
		return	(1.f);

	return		(stunned() ? 0.f : float(Device.dwTimeGlobal - m_stun_end_time)/float(m_stun_recovery_time));
}
