////////////////////////////////////////////////////////////////////////////
//	Module 		: object_property_evaluators.h
//	Created 	: 12.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Object property evaluators
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "property_evaluator_const.h"
#include "property_evaluator_member.h"

class CGameObject;
class CAI_Stalker;
class CWeapon;
class CMissile;
class CFoodItem;
class CWeaponMagazined;
class CWeaponMagazinedWGrenade;

typedef CPropertyEvaluatorMember<CAI_Stalker> CObjectPropertyEvaluatorMember;

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorBase
//////////////////////////////////////////////////////////////////////////

template <typename _item_type>
class CObjectPropertyEvaluatorBase : public CPropertyEvaluator<CAI_Stalker> {
protected:
	typedef CPropertyEvaluator<CAI_Stalker> inherited;
	_item_type		*m_item;

public:
	IC					CObjectPropertyEvaluatorBase	(_item_type *item, CAI_Stalker *owner);
	IC		CAI_Stalker &object							() const;	
};

typedef CObjectPropertyEvaluatorBase<CGameObject>	CSObjectPropertyEvaluatorBase;
typedef CPropertyEvaluatorConst<CAI_Stalker>		CObjectPropertyEvaluatorConst;

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorState
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorState : public CObjectPropertyEvaluatorBase<CWeapon> {
protected:
	typedef CObjectPropertyEvaluatorBase<CWeapon> inherited;
	u32						m_state;
	bool					m_equality;

public:
							CObjectPropertyEvaluatorState	(CWeapon *item, CAI_Stalker *owner, u32 state, bool equality = true);
	virtual _value_type		evaluate						();
};

class CObjectPropertyEvaluatorWeaponHidden : public CObjectPropertyEvaluatorBase<CWeapon> {
protected:
	typedef CObjectPropertyEvaluatorBase<CWeapon> inherited;
public:
							CObjectPropertyEvaluatorWeaponHidden	(CWeapon *item, CAI_Stalker *owner);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorWeaponAmmo
//////////////////////////////////////////////////////////////////////////

// the ammo type 0 is the rifle, 1 is the launcher under its barrel
class CObjectPropertyEvaluatorWeaponAmmo : public CObjectPropertyEvaluatorBase<CWeapon> {
protected:
	typedef CObjectPropertyEvaluatorBase<CWeapon> inherited;
	u32						m_ammo_type;
	CWeaponMagazinedWGrenade	*m_launcher;		// 0 if there can be none

public:
							CObjectPropertyEvaluatorWeaponAmmo	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type);

protected:
			bool			exists								() const;
			int				elapsed								() const;
			int				total								() const;
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorSwitch
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorSwitch : public CObjectPropertyEvaluatorWeaponAmmo {
protected:
	typedef CObjectPropertyEvaluatorWeaponAmmo inherited;

public:
							CObjectPropertyEvaluatorSwitch	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorAmmo
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorAmmo : public CObjectPropertyEvaluatorWeaponAmmo {
protected:
	typedef CObjectPropertyEvaluatorWeaponAmmo inherited;

public:
							CObjectPropertyEvaluatorAmmo	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorEmpty
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorEmpty : public CObjectPropertyEvaluatorWeaponAmmo {
protected:
	typedef CObjectPropertyEvaluatorWeaponAmmo inherited;

public:
							CObjectPropertyEvaluatorEmpty	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorFull
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorFull : public CObjectPropertyEvaluatorWeaponAmmo {
protected:
	typedef CObjectPropertyEvaluatorWeaponAmmo inherited;

public:
							CObjectPropertyEvaluatorFull	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorReady
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorReady : public CObjectPropertyEvaluatorWeaponAmmo {
protected:
	typedef CObjectPropertyEvaluatorWeaponAmmo inherited;

public:
							CObjectPropertyEvaluatorReady	(CWeapon *item, CAI_Stalker *owner, u32 ammo_type);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorQueue
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorQueue : public CObjectPropertyEvaluatorBase<CWeapon> {
protected:
	typedef CObjectPropertyEvaluatorBase<CWeapon> inherited;

protected:
	u32						m_type;
	CWeaponMagazined		*m_magazined;

public:
							CObjectPropertyEvaluatorQueue	(CWeapon *item, CAI_Stalker *owner, u32 type);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorNoItems
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorNoItems : public CPropertyEvaluator<CAI_Stalker> {
protected:
	typedef CPropertyEvaluator<CAI_Stalker> inherited;

public:
						CObjectPropertyEvaluatorNoItems	(CAI_Stalker *owner);
	virtual _value_type	evaluate						();
	IC		CAI_Stalker &object							() const;	
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorMissile
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorMissile : public CObjectPropertyEvaluatorBase<CMissile> {
protected:
	typedef CObjectPropertyEvaluatorBase<CMissile> inherited;
	u32						m_state;
	bool					m_equality;

public:
							CObjectPropertyEvaluatorMissile	(CMissile *item, CAI_Stalker *owner, u32 state, bool equality = true);
	virtual _value_type		evaluate						();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorMissileStarted
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorMissileStarted : public CObjectPropertyEvaluatorBase<CMissile> {
protected:
	typedef CObjectPropertyEvaluatorBase<CMissile> inherited;
	u32						m_state;
	bool					m_equality;

public:
	CObjectPropertyEvaluatorMissileStarted(CMissile *item, CAI_Stalker *owner);
	virtual _value_type		evaluate();
};

//////////////////////////////////////////////////////////////////////////
// CObjectPropertyEvaluatorMissileHidden
//////////////////////////////////////////////////////////////////////////

class CObjectPropertyEvaluatorMissileHidden : public CObjectPropertyEvaluatorBase<CMissile> {
protected:
	typedef CObjectPropertyEvaluatorBase<CMissile> inherited;
	u32						m_state;
	bool					m_equality;

public:
	CObjectPropertyEvaluatorMissileHidden(CMissile *item, CAI_Stalker *owner);
	virtual _value_type		evaluate();
};

#include "object_property_evaluators_inline.h"