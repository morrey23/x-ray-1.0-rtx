#include "stdafx.h"
#include "ZoneCampfire.h"
#include "ParticlesObject.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrEngine/Wind.h"

#define OVL_TIME 3000

CZoneCampfire::CZoneCampfire()
:m_pEnablingParticles(NULL),m_pDisabledParticles(NULL),m_turn_time(0)
{
}

CZoneCampfire::~CZoneCampfire()
{
	m_disabled_sound.destroy	();
}

void CZoneCampfire::Load(LPCSTR section)
{
	inherited::Load(section);

	if(pSettings->line_exist(section,"disabled_sound"))
		m_disabled_sound.create	(pSettings->r_string(section,"disabled_sound"), st_Effect,sg_SourceType);
}

void CZoneCampfire::net_Destroy()
{
	m_turn_time					= 0;
	m_disabled_sound.stop		();
	CParticlesObject::Destroy	(m_pEnablingParticles);
	CParticlesObject::Destroy	(m_pDisabledParticles);

	inherited::net_Destroy		();
}

void CZoneCampfire::turn_on_script()
{
	if(!is_on())
		GoEnabledState			();
}

void CZoneCampfire::turn_off_script()
{
	if(is_on())
		GoDisabledState			();
}

bool CZoneCampfire::is_on()
{
	return IsEnabled			();
}

u32 CZoneCampfire::turn_time_left() const
{
	return m_turn_time>Device.dwTimeGlobal ? m_turn_time-Device.dwTimeGlobal : 0;
}

static CParticlesObject* play_particles(LPCSTR section, LPCSTR line, const Fmatrix& xform)
{
	if(!pSettings->line_exist(section,line))
		return NULL;

	CParticlesObject* particles	= CParticlesObject::Create(pSettings->r_string(section,line),FALSE);
	particles->UpdateParent		(xform,zero_vel);
	particles->Play				(false);
	return particles;
}

// Whoever puts it out or lights it, a script, enable_anomaly or the hours of the zone, comes here.
void CZoneCampfire::OnStateSwitch(EZoneState new_state)
{
	const bool will_burn		= new_state!=eZoneStateDisabled;
	if(will_burn!=IsEnabled())
	{
		// far from the camera a zone has no UpdateCL
		if(!m_turn_time)
			processing_activate	();
		m_turn_time				= Device.dwTimeGlobal+OVL_TIME;
		MakeMeCrow				();

		CParticlesObject::Destroy(m_pEnablingParticles);
		CParticlesObject::Destroy(m_pDisabledParticles);
		if(will_burn)
		{
			m_disabled_sound.stop		();
			m_pEnablingParticles		= play_particles(*cNameSect(),"enabling_particles",XFORM());
		}else
		{
			m_disabled_sound.play_at_pos(0, Position());
			m_pDisabledParticles		= play_particles(*cNameSect(),"disabled_particles",XFORM());
			// it fades only in a zone that is enabled
			if(m_pLight)
				StopBlowoutLight		();
		}
	}
	inherited::OnStateSwitch	(new_state);
}

void CZoneCampfire::UpdateCL()
{
	inherited::UpdateCL			();
	if(!m_turn_time)
		return;

	const u32 left				= turn_time_left();
	if(IsEnabled())
	{
		if(left<=OVL_TIME-2000)
		{
			CParticlesObject::Destroy(m_pEnablingParticles);
			if(!m_pIdleParticles && ZoneState()==eZoneStateIdle)
				inherited::PlayIdleParticles();
		}
	}else
	{
		if(left<=OVL_TIME-500 && m_pIdleParticles)
			inherited::StopIdleParticles(false);
		// a zone that is disabled does not do it
		UpdateIdleLight			();
	}

	if(!left)
	{
		m_turn_time				= 0;
		processing_deactivate	();
		if(!IsEnabled())
			StopIdleLight		();
	}
}

// What rises from the flames stays in the air for a while, and they light it from below.
void CZoneCampfire::shedule_Update(u32 dt)
{
	static const float			smokes	= 1.2f;	// as much in a second as from so many shots of a rifle
	static const float			seen	= 45.f;	// farther away nobody sees it

	inherited::shedule_Update	(dt);
	if(IsEnabled() && !m_turn_time && Position().distance_to(Device.vCameraPosition)<seen)
		g_pGamePersistent->Environment().eff_Wind->AddSmoke(Fvector().set(Position()).add(Fvector().set(0.f,1.3f,0.f)),smokes*float(dt)/1000.f);
}

// While it turns, UpdateCL decides when the flames come and go.
void CZoneCampfire::PlayIdleParticles(bool bIdleLight)
{
	if(!m_turn_time)
		inherited::PlayIdleParticles(bIdleLight);
	else if(bIdleLight)
		StartIdleLight			();
}

void CZoneCampfire::StopIdleParticles(bool bIdleLight)
{
	if(!m_turn_time)
		inherited::StopIdleParticles(bIdleLight);
}

void CZoneCampfire::UpdateIdleLight(float power)
{
	if(m_turn_time)
	{
		const float left		= float(turn_time_left())/float(OVL_TIME);
		power					*= _max(IsEnabled() ? 1.f-left : left, .01f);
	}
	inherited::UpdateIdleLight	(power);
}

BOOL CZoneCampfire::AlwaysTheCrow()
{
	if(m_turn_time)
		return TRUE;
	else
		return inherited::AlwaysTheCrow();
}
