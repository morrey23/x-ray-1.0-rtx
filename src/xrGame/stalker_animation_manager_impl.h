////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_manager_impl.h
//	Created 	: 16.11.2003
//  Modified 	: 16.11.2005
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation manager inline functions
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "CharacterPhysicsSupport.h" 

IC	CStalkerAnimationManager::EBodyState CStalkerAnimationManager::body_state	() const
{
	CStalkerMovementManager	&movement = object().movement();
	if ((eBodyStateStand == movement.body_state()) && (eMentalStatePanic != movement.mental_state()) && object().limps())
		return				(eBodyStateStandDamaged);

	return					(movement.body_state());
}

IC	bool CStalkerAnimationManager::standing										() const
{
	CAI_Stalker				&obj = object();
	CStalkerMovementManager	&movement = obj.movement();
	
	if (eMovementTypeStand == movement.movement_type())
		return				(true);

	if (movement.speed() < EPS_L)
		return				(true);

	// something holds him : while he only turns or slows down he still goes
	static u32 const		s_hold_time = 400;
	return					(Device.dwTimeGlobal > m_move_time + s_hold_time);
}

IC	void CStalkerAnimationManager::fill_object_info								()
{
	CInventoryItem			*item = object().inventory().ActiveItem();
	VERIFY					(item);
	m_weapon				= smart_cast<CWeapon*>	(item);
	m_missile				= smart_cast<CMissile*>	(item);
}

IC	bool CStalkerAnimationManager::strapped										() const
{
	VERIFY					(m_weapon);
	return					(object().CObjectHandler::weapon_strapped(m_weapon));
}

IC	bool CStalkerAnimationManager::free_hands									()
{
	if (!object().inventory().ActiveItem())
		return				(true);

	fill_object_info		();
	return					(m_weapon && strapped());
}

IC	u32 CStalkerAnimationManager::object_slot									() const
{
	if (m_weapon)
		return				(m_weapon->animation_slot());

	if (m_missile)
		return				(m_missile->animation_slot());

    return					(0);
}
