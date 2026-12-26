#pragma once

class CCustomRocket;
class CGameObject;

class CRocketLauncher
{
public:
	CRocketLauncher		();
	~CRocketLauncher	();

	virtual void Load	(LPCSTR section);

			void AttachRocket	(u16 rocket_id, CGameObject* parent_rocket_launcher);
			void DetachRocket	(u16 rocket_id, bool bLaunch);

			void SpawnRocket	(const shared_str& rocket_section, CGameObject* parent_rocket_launcher);
			void UpdateRockets	(u32 count, const shared_str& rocket_section, CGameObject* parent_rocket_launcher);	// there are as many as cartridges and of the same kind
			void ClearRockets	();
			CCustomRocket*	LaunchRocket	(const Fmatrix& xform,  const Fvector& vel, const Fvector& angular_vel);	// the current one, it is not here any more

	IC		float launch_speed	() const	{return m_fLaunchSpeed;}

protected:			   
	DEFINE_VECTOR(CCustomRocket*, ROCKET_VECTOR, ROCKETIT);
	ROCKET_VECTOR		m_rockets;
	ROCKET_VECTOR		m_launched_rockets;		// and those that are of no use, till the server parts them from the launcher
	u32					m_spawned_count;		// they are on the way from the server
	
	CCustomRocket*	getCurrentRocket	();
	u32				getRocketCount		();
	float			m_fLaunchSpeed;

};