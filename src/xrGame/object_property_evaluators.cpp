////////////////////////////////////////////////////////////////////////////
//	Module 		: object_property_evaluators.cpp
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Object property evaluators
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "object_property_evaluators.h"
#include "weapon.h"
#include "ai/stalker/ai_stalker.h"
#include "inventory.h"
#include "missile.h"
#include "fooditem.h"
#include "weaponmagazinedwgrenade.h"

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorState
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorState::CObjectPropertyEvaluatorState	(CWeapon *item, CAI_Stalker *owner, u32 state, bool equality) :
	inherited		(item,owner),
	m_state			(state),
	m_equality		(equality)
{
}

CObjectPropertyEvaluatorState::_value_type CObjectPropertyEvaluatorState::evaluate	()
{
	VERIFY			(m_item);
	return			(_value_type((m_item->GetState() == m_state) == m_equality));
}

CObjectPropertyEvaluatorWeaponHidden::CObjectPropertyEvaluatorWeaponHidden(CWeapon *item, CAI_Stalker *owner):
	inherited		(item,owner)
{
}

CObjectPropertyEvaluatorWeaponHidden::_value_type CObjectPropertyEvaluatorWeaponHidden::evaluate()
{
	VERIFY			(m_item);

	return			((m_item !=  m_item->m_pCurrentInventory->ActiveItem()) || (m_item->GetState() == CWeapon::eShowing));
}
//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorWeaponAmmo
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorWeaponAmmo::CObjectPropertyEvaluatorWeaponAmmo	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type) :
	inherited		(item,owner),
	m_ammo_type		(ammo_type)
{
	m_launcher		= smart_cast<CWeaponMagazinedWGrenade*>(item);
}

bool CObjectPropertyEvaluatorWeaponAmmo::exists	() const
{
	return			(!m_ammo_type || (m_launcher && m_launcher->IsGrenadeLauncherAttached()));
}

int CObjectPropertyEvaluatorWeaponAmmo::elapsed	() const
{
	if (!m_launcher)
		return		(m_item->GetAmmoElapsed());

	return			(m_ammo_type ? m_launcher->GetGrenadeElapsed() : m_launcher->GetRifleAmmoElapsed());
}

int CObjectPropertyEvaluatorWeaponAmmo::total	() const
{
	if (!m_launcher)
		return		(m_item->GetSuitableAmmoTotal());

	return			(m_ammo_type ? m_launcher->GetGrenadeTotal() : m_launcher->GetRifleAmmoTotal());
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorSwitch
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorSwitch::CObjectPropertyEvaluatorSwitch	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type) :
	inherited		(item,owner,ammo_type)
{
}

CObjectPropertyEvaluatorSwitch::_value_type CObjectPropertyEvaluatorSwitch::evaluate	()
{
	return			(_value_type((m_launcher && m_launcher->grenade_mode()) == !!m_ammo_type));
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorAmmo
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorAmmo::CObjectPropertyEvaluatorAmmo	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type) :
	inherited		(item,owner,ammo_type)
{
}

CObjectPropertyEvaluatorAmmo::_value_type CObjectPropertyEvaluatorAmmo::evaluate	()
{
	// he does not load the next grenade while he fires
	return			(_value_type(exists() && total() && (!m_ammo_type || !object().launches())));
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorEmpty
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorEmpty::CObjectPropertyEvaluatorEmpty(CWeapon *item, CAI_Stalker *owner, u32 ammo_type) :
	inherited		(item,owner,ammo_type)
{
}

CObjectPropertyEvaluatorEmpty::_value_type CObjectPropertyEvaluatorEmpty::evaluate	()
{
	return			(_value_type(exists() && !elapsed()));
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorFull
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorFull::CObjectPropertyEvaluatorFull	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type) :
	inherited		(item,owner,ammo_type)
{
}

CObjectPropertyEvaluatorFull::_value_type CObjectPropertyEvaluatorFull::evaluate	()
{
	return			(_value_type(exists() && (elapsed() == (m_ammo_type ? 1 : (m_launcher ? m_launcher->iMagazineSize2 : m_item->GetAmmoMagSize())))));
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorReady
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorReady::CObjectPropertyEvaluatorReady(CWeapon *item, CAI_Stalker *owner, u32 ammo_type) :
	inherited		(item,owner,ammo_type)
{
}

CObjectPropertyEvaluatorReady::_value_type CObjectPropertyEvaluatorReady::evaluate	()
{
//	return			(_value_type(!m_item->IsMisfire() && m_item->GetAmmoElapsed()));
	return			(_value_type(exists() && !m_item->IsMisfire() && elapsed() && (m_item->GetState() != CWeapon::eReload)));
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorQueue
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorQueue::CObjectPropertyEvaluatorQueue(CWeapon *item, CAI_Stalker *owner, u32 type) :
	inherited		(item,owner),
	m_type			(type)
{
	m_magazined		= smart_cast<CWeaponMagazined*>(item);
}

CObjectPropertyEvaluatorQueue::_value_type CObjectPropertyEvaluatorQueue::evaluate	()
{
	return			(!m_magazined ? true : !m_magazined->StopedAfterQueueFired());
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorNoItems
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorNoItems::CObjectPropertyEvaluatorNoItems(CAI_Stalker *owner)
{
	m_object = owner;
}

CObjectPropertyEvaluatorNoItems::_value_type CObjectPropertyEvaluatorNoItems::evaluate()
{
	PIItem I = object().inventory().ActiveItem();
	if (!I)
		return		(true);

	if (!I->cast_hud_item() || I->cast_hud_item()->IsHidden())
		return		(true);

	if (I->cast_hud_item() && I->cast_hud_item()->IsShowing())
		return		(true);

	return			(false);
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorMissile
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorMissile::CObjectPropertyEvaluatorMissile	(CMissile *item, CAI_Stalker *owner, u32 state, bool equality) :
	inherited		(item,owner),
	m_state			(state),
	m_equality		(equality)
{
}

CObjectPropertyEvaluatorMissile::_value_type CObjectPropertyEvaluatorMissile::evaluate	()
{
	VERIFY			(m_item);
	return			(_value_type((m_item->GetState() == m_state) == m_equality));
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorMissileStarted
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorMissileStarted::CObjectPropertyEvaluatorMissileStarted(CMissile *item, CAI_Stalker *owner) :
inherited(item, owner)
{
}

CObjectPropertyEvaluatorMissileStarted::_value_type CObjectPropertyEvaluatorMissileStarted::evaluate()
{
	VERIFY(m_item);
	if (m_item->GetState() != CMissile::eThrow)
		return		(false);

	return			(true);
}

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorMissileHidden
//////////////////////////////////////////////////////////////////////////

CObjectPropertyEvaluatorMissileHidden::CObjectPropertyEvaluatorMissileHidden(CMissile *item, CAI_Stalker *owner) :
inherited(item, owner)
{
}

CObjectPropertyEvaluatorMissileHidden::_value_type CObjectPropertyEvaluatorMissileHidden::evaluate()
{
	VERIFY(m_item);

	if (!object().inventory().ActiveItem())
		return		(true);

	if (object().inventory().ActiveItem() != m_item)
		return		(true);

	if (m_item->GetState() == CMissile::eHidden)
		return		(true);

	if (m_item->GetState() == CMissile::eShowing)
		return		(true);

	return			(false);
}