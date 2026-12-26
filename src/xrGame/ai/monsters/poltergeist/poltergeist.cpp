#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_state_manager.h"
#include "../../../characterphysicssupport.h"
#include "../../../PHMovementControl.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../ai_debug.h"
#include "poltergeist_movement.h"
#include "../../../detail_path_manager.h"
#include "../monster_velocity_space.h"
#include "../../../level.h"
#include "../../../level_debug.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../control_path_builder_base.h"
#include "../../../PhysicsShell.h"
#include "../../../actor.h"
#include "../../../ActorEffector.h"
#include "../../../ActorCondition.h"

#define HEIGHT_CHANGE_VELOCITY	0.5f
#define HEIGHT_CHANGE_MIN_TIME	3000
#define HEIGHT_CHANGE_MAX_TIME	10000
#define HEIGHT_MIN				0.4f
#define HEIGHT_MAX				2.0f


CPoltergeist::CPoltergeist()
{
	StateMan					= xr_new<CStateManagerPoltergeist>(this);
	
	invisible_vel.set			(0.1f, 0.1f);
	
	m_flame						= 0;
	m_tele						= 0;
}

CPoltergeist::~CPoltergeist()
{
	xr_delete		(StateMan);
	xr_delete		(m_flame);
	xr_delete		(m_tele);
}

void CPoltergeist::Load(LPCSTR section)
{
	inherited::Load	(section);

	anim().accel_load			(section);
	anim().accel_chain_add		(eAnimWalkFwd,		eAnimRun);

	invisible_vel.set(pSettings->r_float(section,"Velocity_Invisible_Linear"),pSettings->r_float(section,"Velocity_Invisible_Angular"));
	movement().detail().add_velocity(MonsterMovement::eVelocityParameterInvisible,CDetailPathManager::STravelParams(invisible_vel.linear, invisible_vel.angular));

	anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
	anim().AddReplacedAnim(&m_bDamaged, eAnimRun,	 eAnimRunDamaged);
	
	SVelocityParam &velocity_none		= move().get_velocity(MonsterMovement::eVelocityParameterIdle);	
	SVelocityParam &velocity_turn		= move().get_velocity(MonsterMovement::eVelocityParameterStand);
	SVelocityParam &velocity_walk		= move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
	SVelocityParam &velocity_run		= move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
	SVelocityParam &velocity_walk_dmg	= move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
	SVelocityParam &velocity_run_dmg	= move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
	//SVelocityParam &velocity_steal		= move().get_velocity(MonsterMovement::eVelocityParameterSteal);
	//SVelocityParam &velocity_drag		= move().get_velocity(MonsterMovement::eVelocityParameterDrag);


	anim().AddAnim(eAnimStandIdle,		"stand_idle_",			-1, &velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimStandTurnLeft,	"stand_turn_ls_",		-1, &velocity_turn,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimStandTurnRight,	"stand_turn_rs_",		-1, &velocity_turn,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimWalkFwd,		"stand_walk_fwd_",		-1, &velocity_walk,	PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimRun,			"stand_run_fwd_",		-1,	&velocity_run,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimAttack,			"stand_attack_",		-1, &velocity_turn,		PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimDie,			"stand_idle_",			 0, &velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimMiscAction_00,	"fall_down_",			-1, &velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimMiscAction_01,	"fly_",					-1, &velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimCheckCorpse,	"stand_check_corpse_",	-1,	&velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimEat,			"stand_eat_",			-1, &velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
	anim().AddAnim(eAnimLookAround,		"stand_look_around_",	-1,	&velocity_none,				PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");	
	anim().AddAnim(eAnimWalkDamaged,	"stand_walk_dmg_",		-1, &velocity_walk_dmg,	PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");	
	anim().AddAnim(eAnimRunDamaged,		"stand_walk_dmg_",		-1, &velocity_run_dmg,	PS_STAND,	"fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");	

	anim().LinkAction(ACT_STAND_IDLE,	eAnimStandIdle);
	anim().LinkAction(ACT_SIT_IDLE,		eAnimStandIdle);
	anim().LinkAction(ACT_LIE_IDLE,		eAnimStandIdle);
	anim().LinkAction(ACT_WALK_FWD,		eAnimWalkFwd);
	anim().LinkAction(ACT_WALK_BKWD,	eAnimWalkFwd);
	anim().LinkAction(ACT_RUN,			eAnimRun);
	anim().LinkAction(ACT_EAT,			eAnimEat);
	anim().LinkAction(ACT_SLEEP,		eAnimStandIdle);
	anim().LinkAction(ACT_REST,			eAnimStandIdle);
	anim().LinkAction(ACT_DRAG,			eAnimStandIdle);
	anim().LinkAction(ACT_ATTACK,		eAnimAttack);
	anim().LinkAction(ACT_STEAL,		eAnimWalkFwd);
	anim().LinkAction(ACT_LOOK_AROUND,	eAnimLookAround);

#ifdef DEBUG	
	anim().accel_chain_test		();
#endif

	READ_IF_EXISTS(pSettings,r_u32,section,"PsyAura_Fake_Delay", 8000);
	READ_IF_EXISTS(pSettings,r_float,section,"PsyAura_Fake_MaxAddDist", 90.f);

	m_detection_pp_effector_name		= READ_IF_EXISTS(pSettings,r_string,section,"detection_pp_effector_name", (LPCSTR)0);
	m_detection_near_range_factor		= READ_IF_EXISTS(pSettings,r_float,section,"detection_near_range_factor", 2.f);
	m_detection_far_range_factor		= READ_IF_EXISTS(pSettings,r_float,section,"detection_far_range_factor", 1.f);
	m_detection_far_range				= READ_IF_EXISTS(pSettings,r_float,section,"detection_far_range", 30.f);
	m_detection_speed_factor			= READ_IF_EXISTS(pSettings,r_float,section,"detection_speed_factor", 4.f);
	m_detection_loose_speed				= READ_IF_EXISTS(pSettings,r_float,section,"detection_loose_speed", 2.f);
	m_detection_success_level			= READ_IF_EXISTS(pSettings,r_float,section,"detection_success_level", 10.f);
	m_detection_max_level				= READ_IF_EXISTS(pSettings,r_float,section,"detection_max_level", 15.f);

	m_fly_around_level					= READ_IF_EXISTS(pSettings,r_float,section,"detection_fly_around_level", 5.f);
	m_fly_around_distance				= READ_IF_EXISTS(pSettings,r_float,section,"detection_fly_around_distance", 10.f);
	m_fly_around_change_direction_time	= READ_IF_EXISTS(pSettings,r_float,section,"detection_fly_around_change_direction_time", 5.f);

	LPCSTR polter_type = pSettings->r_string(section,"type");
	
	if (xr_strcmp(polter_type,"flamer") == 0) {
		m_flame			= xr_new<CPolterFlame>(this);
		m_flame->load	(section);
	} else {
		m_tele			= xr_new<CPolterTele>(this);
		m_tele->load	(section);
	}
	
}

void CPoltergeist::reload(LPCSTR section)
{
	inherited::reload(section);
	Energy::reload(section,"Invisible_");
}

void CPoltergeist::reinit()
{
	inherited::reinit();
	Energy::reinit();

	m_current_position = Position();

	target_height		= 0.3f;
	time_height_updated = 0;

	Energy::set_auto_activate();
	Energy::set_auto_deactivate();
	Energy::enable();

	// start hidden
	state_invisible						= true;	
	setVisible							(false);
	
	m_current_position = Position		();
	character_physics_support()->movement()->DestroyCharacter();
	
	m_height							= 0.3f;
	time_height_updated					= 0;
	m_current_detection_level			= 0.f;
	
	EnableHide							();
}

void CPoltergeist::Hide()
{
	if (state_invisible) return;
	
	state_invisible		= true;	
	setVisible			(false);
	
	m_current_position	= Position		();
	character_physics_support()->movement()->DestroyCharacter();

	ability()->on_hide	();
}

void CPoltergeist::Show()
{
	if (!state_invisible) return;

	state_invisible = false;
	
	setVisible(TRUE);

	com_man().seq_run(anim().get_motion_id(eAnimMiscAction_00));

	Position() = m_current_position;
	character_physics_support()->movement()->SetPosition(Position());
	character_physics_support()->movement()->CreateCharacter();
	
	ability()->on_show	();
}

void CPoltergeist::UpdateCL()
{
	inherited::UpdateCL();
	def_lerp(m_height, target_height, HEIGHT_CHANGE_VELOCITY, client_update_fdelta());
	
	ability()->update_frame	();
}

void CPoltergeist::ForceFinalAnimation()
{
	if (state_invisible) 
		anim().SetCurAnim(eAnimMiscAction_01);
}


void CPoltergeist::shedule_Update(u32 dt)
{
	inherited::shedule_Update(dt);
	update_detection(dt);
	CTelekinesis::schedule_update();
	Energy::schedule_update();

	UpdateHeight();

	ability()->update_schedule();
}


BOOL CPoltergeist::net_Spawn (CSE_Abstract* DC) 
{
	if (!inherited::net_Spawn(DC)) return(FALSE);

	// спаунится нивидимым
	setVisible		(false);
	ability()->on_hide();
	

	return			(TRUE);
}

void CPoltergeist::net_Destroy()
{
	inherited::net_Destroy();
	Energy::disable();
	remove_pp_effector();

	ability()->on_destroy();
}

void CPoltergeist::Die(CObject* who)
{
	if (m_tele) {
		if (state_invisible) {
			setVisible(true);

			if (PPhysicsShell()) {
				Fmatrix M;
				M.set							(XFORM());
				M.translate_over				(m_current_position);
				PPhysicsShell()->SetTransform	(M);
			} else 
				Position() = m_current_position;
		}
	}

	inherited::Die				(who);
	Energy::disable				();

	ability()->on_die			();
}

void CPoltergeist::Hit(SHit* pHDS)
{
	ability()->on_hit(pHDS);

	// now he knows
	if (Actor() && (pHDS->who == Actor()))
		m_current_detection_level	= m_detection_max_level;

	inherited::Hit(pHDS);
}

//////////////////////////////////////////////////////////////////////////
// Detection
//////////////////////////////////////////////////////////////////////////

// Who runs is noticed at once, who creeps or stands is forgotten again
void CPoltergeist::update_detection(u32 dt)
{
	if (!g_Alive() || !Actor() || !Actor()->g_Alive() || !EnemyMan.is_enemy(Actor())) {
		m_current_detection_level	= 0.f;
		remove_pp_effector			();
		return;
	}

	const float	time_passed = float(dt)/1000.f;
	const float	relative_range = Actor()->Position().distance_to(Position())/m_detection_far_range;
	if (relative_range < 1.f) {
		const float	range_factor = relative_range*m_detection_far_range_factor + (1.f - relative_range)*m_detection_near_range_factor;
		const float	speed = powf(1.f + Actor()->character_physics_support()->movement()->GetVelocityActual(), m_detection_speed_factor) - 1.f;
		m_current_detection_level	+= time_passed*0.03f*Actor()->conditions().GetHitImmunity(ALife::eHitTypeTelepatic)*range_factor*speed;
	}

	m_current_detection_level		-= time_passed*m_detection_loose_speed;
	clamp							(m_current_detection_level, 0.f, m_detection_max_level);

	if (m_current_detection_level > m_fly_around_level)
		EnemyMan.add_enemy			(Actor());

	Actor()->SetActorVisibility		(ID(), get_post_process_factor());
	update_pp_effector				();
}

// the actor is felt, all others are seen as by any beast
bool CPoltergeist::detected_enemy()
{
	const CEntityAlive				*enemy = EnemyMan.get_enemy();
	return							(enemy && ((enemy != Actor()) || (m_current_detection_level > m_fly_around_level)));
}

float CPoltergeist::get_post_process_factor()
{
	return							(_min(m_current_detection_level/m_detection_success_level, 1.f));
}

// one for each of them, far from the types of all other effects
static EEffectorPPType get_pp_type(const CPoltergeist &object)
{
	return							(EEffectorPPType((effPoltergeistTeleDetectStartEffect << 16) + object.ID()));
}

void CPoltergeist::update_pp_effector()
{
	if (fis_zero(m_current_detection_level)) {
		remove_pp_effector			();
		return;
	}

	if (m_detection_pp_effector_name && !Actor()->Cameras().GetPPEffector(get_pp_type(*this)))
		AddEffector					(Actor(), get_pp_type(*this), m_detection_pp_effector_name, GET_KOEFF_FUNC(this, &CPoltergeist::get_post_process_factor));
}

void CPoltergeist::remove_pp_effector()
{
	if (Actor())
		Actor()->Cameras().RemovePPEffector	(get_pp_type(*this));
}


void CPoltergeist::UpdateHeight()
{
	if (!state_invisible) return;
	
	u32 cur_time = Device.dwTimeGlobal;
	
	if (time_height_updated < cur_time)	{
		time_height_updated = cur_time + Random.randI(HEIGHT_CHANGE_MIN_TIME,HEIGHT_CHANGE_MAX_TIME);
		target_height		= Random.randF(HEIGHT_MIN, HEIGHT_MAX);		
	}
}

void CPoltergeist::on_activate()
{
	if (m_disable_hide) return;

	Hide();
	
	m_height			= 0.3f;
	time_height_updated = 0;
}

void CPoltergeist::on_deactivate()
{
	if (m_disable_hide) return;

	Show();
}

CMovementManager *CPoltergeist::create_movement_manager	()
{
	m_movement_manager				= xr_new<CPoltergeisMovementManager>(this);

	control().add					(m_movement_manager, ControlCom::eControlPath);
	control().install_path_manager	(m_movement_manager);
	control().set_base_controller	(m_path_base, ControlCom::eControlPath);

	return							(m_movement_manager);
}


void CPoltergeist::net_Relcase(CObject *O)
{
	inherited::net_Relcase		(O);
	CTelekinesis::remove_links	(O);
}


#ifdef DEBUG
CBaseMonster::SDebugInfo CPoltergeist::show_debug_info()
{
	CBaseMonster::SDebugInfo info = inherited::show_debug_info();
	if (!info.active) return CBaseMonster::SDebugInfo();

	string128 text;
	sprintf_s(text, "Invisibility Value = [%f]", Energy::get_value());
	DBG().text(this).add_item(text, info.x, info.y+=info.delta_y, info.color);
	DBG().text(this).add_item("---------------------------------------", info.x, info.y+=info.delta_y, info.delimiter_color);

	return CBaseMonster::SDebugInfo();
}
#endif

