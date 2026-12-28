//////////////////////////////////////////////////////////////////////
// ExplosiveItem.cpp:	класс для вещи которая взрывается под 
//						действием различных хитов (канистры,
//						балоны с газом и т.д.)
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"

#include "ExplosiveItem.h"
#include "loose_things.h"
#include "PhysicsShell.h"
#include "thrown_things.h"
#include "entity_alive.h"
#include "Level.h"


CExplosiveItem::CExplosiveItem(void)
{
}
CExplosiveItem::~CExplosiveItem(void)
{
}

void CExplosiveItem::Load(LPCSTR section)
{
	inherited::Load							(section);
	CExplosive::Load						(section);
	m_flags.set								(FUsingCondition, TRUE);
	CDelayedActionFuse::Initialize			(pSettings->r_float(section,"time_to_explode"),pSettings->r_float(section,"condition_to_explode"));
	VERIFY(pSettings->line_exist			(section,"set_timer_particles"));
}

void CExplosiveItem::create_physic_shell()
{
	inherited::create_physic_shell			();
	if (PPhysicsShell())
		loose_things::setup_shell			(*PPhysicsShell(),*cNameVisual());
}

float CExplosiveItem::EffectiveGravity()
{
	return									(loose_things::gravity());
}

void CExplosiveItem::net_Destroy()
{
	inherited::net_Destroy();
	CExplosive::net_Destroy();
}

//void CExplosiveItem::Hit(float P, Fvector &dir,	CObject* who, s16 element,
//						Fvector position_in_object_space, float impulse, 
//						ALife::EHitType hit_type)
void	CExplosiveItem::Hit					(SHit* pHDS)
{
//	inherited::Hit(P,dir,who,element,position_in_object_space,impulse,hit_type);
	bool const blast=(pHDS->hit_type==ALife::eHitTypeExplosion)&&!IsExploding();
	float const power=pHDS->power;
	if(CDelayedActionFuse::isActive())pHDS->power=0.f;
	inherited::Hit(pHDS);
	if(!CDelayedActionFuse::isActive()&&CDelayedActionFuse::CheckCondition(GetCondition())&&CExplosive::Initiator()==u16(-1)&&pHDS->who)
	{
		//запомнить того, кто взорвал вещь
		SetInitiator( pHDS->who->ID());

	}

	if(blast&&CDelayedActionFuse::isActive()&&PPhysicsShell()&&PPhysicsShell()->isActive())
		fly									(pHDS->dir,power);
}

// Another one has gone off beside it : it flies burning and goes off on its way
void CExplosiveItem::fly						(const Fvector &direction, float power)
{
	static const float						min_time = .35f, max_time = 1.3f;
	static const float						min_speed = 4.f, max_speed = 12.f;
	static const float						max_power = 1.f;	// of the blast, right beside it
	static const float						lift = .5f;			// of the speed
	static const float						max_spin = 7.f;

	float const								speed = min_speed + (max_speed - min_speed)*clampr(power/max_power,0.f,1.f);
	Fvector									velocity = Fvector().mul(direction,speed);
	velocity.y								= _max(velocity.y,lift*speed);
	PPhysicsShell()->Enable					();
	PPhysicsShell()->set_AngularVel			(Fvector().random_dir().mul(max_spin));
	if (const CEntityAlive *initiator = smart_cast<const CEntityAlive*>(Level().Objects.net_Find(Initiator())))
		Level().thrown_things().Throw		(*this,velocity,*initiator);
	else
		PPhysicsShell()->set_LinearVel		(velocity);
	Shorten									(Random.randF(min_time,max_time));
}

void	CExplosiveItem::StartTimerEffects	()
{
	CParticlesPlayer::StartParticles(pSettings->r_string(*cNameSect(),"set_timer_particles"),Fvector().set(0,1,0),ID());

}
void  CExplosiveItem::OnEvent (NET_Packet& P, u16 type)
{
	CExplosive::OnEvent (P, type);
	inherited::OnEvent (P, type);

}
void CExplosiveItem::UpdateCL()
{
	CExplosive::UpdateCL();
	inherited::UpdateCL();
}
void CExplosiveItem::shedule_Update(u32 dt)
{
	inherited::shedule_Update(dt);
	if(CDelayedActionFuse::isActive()&&CDelayedActionFuse::Update(GetCondition()))
	{
		Fvector normal;
		FindNormal(normal);
		CExplosive::GenExplodeEvent(Position(), normal);
		CParticlesPlayer::StopParticles(ID(), BI_NONE, true);
	}
}

bool CExplosiveItem::shedule_Needed()
{
//.	return true;

	return ( inherited::shedule_Needed() || CDelayedActionFuse::isActive() );
}

void CExplosiveItem::renderable_Render()
{
	inherited::renderable_Render();
}
void CExplosiveItem::net_Relcase(CObject* O )
{
	CExplosive::net_Relcase(O);
	inherited::net_Relcase(O);
}
void	CExplosiveItem::ActivateExplosionBox	(const Fvector &size,Fvector &in_out_pos)
{
	//PKinematics(Visual())->CalculateBones();
}
void CExplosiveItem::GetRayExplosionSourcePos(Fvector &pos)
{
	random_point_in_object_box(pos,this);
}