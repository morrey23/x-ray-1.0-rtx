#include "stdafx.h"

#include "Entity.h"
#include "WeaponCustomPistol.h"

CWeaponCustomPistol::CWeaponCustomPistol() : CWeaponMagazined(SOUND_TYPE_WEAPON_PISTOL)
{
}

CWeaponCustomPistol::~CWeaponCustomPistol()
{
}

// The actor fires one shot at a time, the others may be told to fire several
void CWeaponCustomPistol::switch2_Fire	()
{
	const bool		is_queue	= !ParentIsActor() && IsWorking() && (m_iQueueSize > 1);
	if (is_queue && (m_iShotNum > 0) && (m_iShotNum < m_iQueueSize))
		return;

	m_bFireSingleShot			= true;
	bWorking					= is_queue;
	m_iShotNum					= 0;
	m_bStopedAfterQueueFired	= false;
}



void CWeaponCustomPistol::FireEnd() 
{
	// he who has changed his mind does not fire the rest
	if (!ParentIsActor())
		bWorking				= false;

	if(fShotTimeCounter<=0) 
	{
		SetPending			(FALSE);
		inherited::FireEnd	();
	}
}