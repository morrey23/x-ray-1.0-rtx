#include "stdafx.h"
#include "dog.h"
#include "dog_state_manager.h"
#include "../monster_velocity_space.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../monster_home.h"
#include "../../../date_time.h"
#include "../../../level.h"
#include "../../../actor.h"
#include "../../../sound_player.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"

#ifdef _DEBUG
#	include <dinput.h>
#endif

CAI_Dog::CAI_Dog()
{
	StateMan = xr_new<CStateManagerDog>(this);
	
	CControlled::init_external	(this);

	com_man().add_ability(ControlCom::eControlRotationJump);
	com_man().add_ability(ControlCom::eControlMeleeJump); 
}

CAI_Dog::~CAI_Dog()
{
	xr_delete(StateMan);
}

void CAI_Dog::Load(LPCSTR section)
{
	if (pSettings->line_exist(section, "jump_max_height"))
		com_man().add_ability(ControlCom::eControlJump);

	inherited::Load	(section);

	m_anim_factor			= READ_IF_EXISTS(pSettings, r_u32, section, "anim_factor", 50);
	m_corpse_use_timeout	= 1000*READ_IF_EXISTS(pSettings, r_u32, section, "corpse_use_timeout", 5);
	m_min_sleep_time		= 1000*READ_IF_EXISTS(pSettings, r_u32, section, "min_sleep_time", 5);
	m_min_life_time			= 1000*READ_IF_EXISTS(pSettings, r_u32, section, "min_life_time", 10);
	m_drive_out_time		= 1000*READ_IF_EXISTS(pSettings, r_u32, section, "drive_out_time", 10);
	min_move_dist			= READ_IF_EXISTS(pSettings, r_u32, section, "min_move_dist", 5);
	max_move_dist			= READ_IF_EXISTS(pSettings, r_u32, section, "max_move_dist", 7);

	anim().AddReplacedAnim(&m_bDamaged,			eAnimRun,		eAnimRunDamaged);
	anim().AddReplacedAnim(&m_bDamaged,			eAnimWalkFwd,	eAnimWalkDamaged);
	anim().AddReplacedAnim(&m_bRunTurnLeft,		eAnimRun,		eAnimRunTurnLeft);
	anim().AddReplacedAnim(&m_bRunTurnRight,	eAnimRun,		eAnimRunTurnRight);

	anim().accel_load			(section);
	anim().accel_chain_add		(eAnimWalkFwd,		eAnimRun);
	anim().accel_chain_add		(eAnimWalkFwd,		eAnimRunTurnLeft);
	anim().accel_chain_add		(eAnimWalkFwd,		eAnimRunTurnRight);
	anim().accel_chain_add		(eAnimWalkDamaged,	eAnimRunDamaged);


	SVelocityParam &velocity_none		= move().get_velocity(MonsterMovement::eVelocityParameterIdle);	
	SVelocityParam &velocity_turn		= move().get_velocity(MonsterMovement::eVelocityParameterStand);
	SVelocityParam &velocity_walk		= move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
	SVelocityParam &velocity_run		= move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
	SVelocityParam &velocity_walk_dmg	= move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
	SVelocityParam &velocity_run_dmg	= move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
	SVelocityParam &velocity_steal		= move().get_velocity(MonsterMovement::eVelocityParameterSteal);
	SVelocityParam &velocity_drag		= move().get_velocity(MonsterMovement::eVelocityParameterDrag);
	SVelocityParam &velocity_walk_smell	= move().get_velocity(MonsterMovement::eVelocityParameterWalkSmelling);
	SVelocityParam &velocity_walk_growl	= move().get_velocity(MonsterMovement::eVelocityParameterWalkGrowl);

	// define animation set
	anim().AddAnim(eAnimStandIdle,		"stand_idle_",			-1, &velocity_none,		PS_STAND);
	anim().AddAnim(eAnimStandTurnLeft,	"stand_turn_ls_",		-1, &velocity_turn,		PS_STAND);
	anim().AddAnim(eAnimStandTurnRight,	"stand_turn_rs_",		-1, &velocity_turn,		PS_STAND);
	anim().AddAnim(eAnimEat,			"stand_eat_",			-1, &velocity_none,		PS_STAND);
	anim().AddAnim(eAnimSleep,			"lie_sleep_",			-1, &velocity_none,		PS_LIE);
	anim().AddAnim(eAnimLieIdle,		"lie_idle_",			-1, &velocity_none,		PS_LIE);
	anim().AddAnim(eAnimSitIdle,		"sit_idle_",			-1, &velocity_none,		PS_SIT);
	anim().AddAnim(eAnimAttack,			"stand_attack_",		-1, &velocity_turn,		PS_STAND);
	anim().AddAnim(eAnimWalkFwd,		"stand_walk_fwd_",		-1, &velocity_walk,		PS_STAND);
	anim().AddAnim(eAnimWalkDamaged,	"stand_walk_dmg_",		-1, &velocity_walk_dmg,	PS_STAND);
	anim().AddAnim(eAnimRun,			"stand_run_",			-1,	&velocity_run,		PS_STAND);
	anim().AddAnim(eAnimRunDamaged,		"stand_run_dmg_",		-1, &velocity_run_dmg,	PS_STAND);

	anim().AddAnim(eAnimRunTurnLeft,	"stand_run_turn_left_",	-1, &velocity_run,		PS_STAND);
	anim().AddAnim(eAnimRunTurnRight,	"stand_run_turn_right_",-1, &velocity_run,		PS_STAND);

	anim().AddAnim(eAnimCheckCorpse,	"stand_check_corpse_",	-1,	&velocity_none,		PS_STAND);
	anim().AddAnim(eAnimDragCorpse,		"stand_drag_",			-1, &velocity_drag,		PS_STAND);
	//anim().AddAnim(eAnimSniff,		"stand_sniff_",			-1, &velocity_none,		PS_STAND);
	//anim().AddAnim(eAnimHowling,		"stand_howling_",		-1,	&velocity_none,		PS_STAND);
	//anim().AddAnim(eAnimJumpGlide,	"jump_glide_",			-1, &velocity_none,		PS_STAND);
	anim().AddAnim(eAnimSteal,			"stand_steal_",			-1, &velocity_steal,	PS_STAND);
	anim().AddAnim(eAnimThreaten,		"stand_threaten_",		-1, &velocity_none,		PS_STAND);

	anim().AddAnim(eAnimSitLieDown,		"sit_lie_down_",		-1, &velocity_none,		PS_SIT);
	anim().AddAnim(eAnimStandSitDown,	"stand_sit_down_",		-1, &velocity_none,		PS_STAND);	
	anim().AddAnim(eAnimSitStandUp,		"sit_stand_up_",		-1, &velocity_none,		PS_SIT);
	//anim().AddAnim(eAnimLieToSleep,	"lie_to_sleep_",		-1,	&velocity_none,		PS_LIE);
	anim().AddAnim(eAnimLieSitUp,		"lie_to_sit_",		-1, &velocity_none,		PS_LIE);

	anim().AddAnim(eAnimJumpLeft,		"stand_jump_left_",		-1, &velocity_none,		PS_STAND);
	anim().AddAnim(eAnimJumpRight,		"stand_jump_right_",	-1, &velocity_none,		PS_STAND);

	// the dogs of Clear Sky have stand_walk_smelling_ and stand_growl_walk_ for these
	anim().AddAnim(eAnimHomeWalkSmelling,	"stand_walk_fwd_",	-1, &velocity_walk_smell,	PS_STAND);
	anim().AddAnim(eAnimHomeWalkGrowl,		"stand_steal_",		-1, &velocity_walk_growl,	PS_STAND);

	// define transitions
	// order : 1. [anim -> anim]	2. [anim->state]	3. [state -> anim]		4. [state -> state]
	anim().AddTransition(PS_SIT,		PS_LIE,		eAnimSitLieDown,		false);
	anim().AddTransition(PS_STAND,		PS_SIT,		eAnimStandSitDown,		false);
	anim().AddTransition(PS_SIT,		PS_STAND,	eAnimSitStandUp,		false, SKIP_IF_AGGRESSIVE);
	anim().AddTransition(PS_LIE,		PS_SIT,		eAnimLieSitUp,			false, SKIP_IF_AGGRESSIVE);
	
	// todo: stand -> lie

	// define links from Action to animations
	anim().LinkAction(ACT_STAND_IDLE,	eAnimStandIdle);
	anim().LinkAction(ACT_SIT_IDLE,		eAnimSitIdle);
	anim().LinkAction(ACT_LIE_IDLE,		eAnimLieIdle);
	anim().LinkAction(ACT_WALK_FWD,		eAnimWalkFwd);
	anim().LinkAction(ACT_WALK_BKWD,	eAnimWalkFwd);
	anim().LinkAction(ACT_RUN,			eAnimRun); 
	anim().LinkAction(ACT_EAT,			eAnimEat);
	anim().LinkAction(ACT_SLEEP,		eAnimSleep);
	anim().LinkAction(ACT_REST,			eAnimSitIdle);
	anim().LinkAction(ACT_DRAG,			eAnimDragCorpse);
	anim().LinkAction(ACT_ATTACK,		eAnimAttack);
	anim().LinkAction(ACT_STEAL,		eAnimSteal);	
	anim().LinkAction(ACT_LOOK_AROUND,	eAnimStandIdle);
	anim().LinkAction(ACT_HOME_WALK_SMELLING,	eAnimHomeWalkSmelling);
	anim().LinkAction(ACT_HOME_WALK_GROWL,		eAnimHomeWalkGrowl);
	
#ifdef DEBUG	
	anim().accel_chain_test		();
#endif

}

void CAI_Dog::reinit()
{
	inherited::reinit();

	b_state_check		= false;
	b_state_end			= false;
	b_end_state_eat		= false;
	b_state_anim		= false;
	b_anim_end			= false;
	current_anim		= u32(-1);
	saved_state			= u32(-1);
	m_start_smelling	= u32(-1);
	m_smelling_count	= Random.randI(3);
	Home->set_move_dists	(min_move_dist, max_move_dist);

	if(CCustomMonster::use_simplified_visual())	return;

	com_man().add_rotation_jump_data("1","2","3","4", PI_DIV_2);
	com_man().add_rotation_jump_data("5","6","7","8", deg(179));
	com_man().add_melee_jump_data("5","jump_right_0");

	if (pSettings->line_exist(*cNameSect(), "jump_max_height") && smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe("jump_ataka_02").valid())
		com_man().load_jump_data(0,"jump_ataka_01","jump_ataka_02","jump_ataka_03", MonsterMovement::eVelocityParameterRunNormal, MonsterMovement::eVelocityParameterRunNormal, 0);
}


void CAI_Dog::UpdateCL()
{
	inherited::UpdateCL();

	// the next state begins at once, not at the next schedule update
	if (b_anim_end) {
		b_anim_end = false;
		StateMan->update();
	}
}

u32 CAI_Dog::get_attack_rebuild_time()
{
	return 100 + u32(25.f*EnemyMan.get_enemy()->Position().distance_to(Position()));
}

bool CAI_Dog::check_start_conditions(ControlCom::EControlType type)
{
	if (!inherited::check_start_conditions(type))	return false;

	if (type == ControlCom::eControlJump)
		return (is_state(StateMan->get_state_type(), eStateAttack) && EnemyMan.get_enemy() && can_use_agressive_jump(EnemyMan.get_enemy()));

	return true;
}

void CAI_Dog::on_activate_control(ControlCom::EControlType type)
{
	if (type == ControlCom::eControlJump) {
		sound().play	(MonsterSound::eMonsterSoundAggressive);
		if (EnemyMan.get_enemy()) Msg("PROBE_BEAST %s leaps at %s, %.1f m away and %.1f m higher", *cName(), *EnemyMan.get_enemy()->cName(), EnemyMan.get_enemy()->Position().distance_to_xz(Position()), EnemyMan.get_enemy()->Position().y - Position().y); // PROBE
	}
}

// he has climbed on a crate, not on a roof
bool CAI_Dog::can_use_agressive_jump(const CObject *enemy)
{
	static const float	min_height = .8f, max_height = 1.7f, jump_height = .8f;

	const float			height = enemy->Position().y - Position().y - (((enemy == g_actor) && g_actor->is_jump()) ? jump_height : 0.f);
	return				((height > min_height) && (height < max_height) && smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe("jump_ataka_02").valid());
}

void CAI_Dog::HitEntityInJump(const CEntity *pEntity)
{
	SAAParam			&params = anim().AA_GetParams("jump_ataka_02");
	HitEntity			(pEntity, params.hit_power, params.impulse, params.impulse_dir);
}

bool CAI_Dog::is_night()
{
	u32 year = 0, month = 0, day = 0, hours = 0, mins = 0, secs = 0, milisecs = 0;
	split_time(Level().GetGameTime(), year, month, day, hours, mins, secs, milisecs);
	return (hours <= 6) || (hours >= 21);
}

u32 CAI_Dog::random_anim()
{
	if (m_anim_factor > u32(Random.randI(100))) return is_night() ? 5 : 4;
	return Random.randI(4);
}

void CAI_Dog::set_current_animation(u32 curr_anim)
{
	b_state_check	= true;
	b_state_end		= false;
	current_anim	= curr_anim;
}

void CAI_Dog::start_animation()
{
	// a jump or a sequence is playing
	CControl_Com *capturer = control().get_capturer(ControlCom::eControlAnimation);
	if (capturer && capturer->ced()) return;

	b_state_anim	= true;
	com_man().script_capture(ControlCom::eControlAnimation);
	smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(get_current_animation(), TRUE, animation_end, this);
	b_state_end		= true;
}

void CAI_Dog::animation_end(CBlend* B)
{
	CAI_Dog *dog = (CAI_Dog*)B->CallbackParam;
	dog->anim_end_reinit();
	dog->b_state_end = false;
}

void CAI_Dog::anim_end_reinit()
{
	b_state_anim	= false;
	b_anim_end		= true;
	com_man().script_release(ControlCom::eControlAnimation);
}

LPCSTR CAI_Dog::get_current_animation()
{
	// the dogs of Shadow of Chernobyl do not know everything that the dogs of Clear Sky do : what they have instead
	static LPCSTR const animations[][2] = {
		{ "stand_idle_1",						"stand_idle_0" },
		{ "stand_idle_smelling_up_0",			"stand_check_corpse_0" },
		{ "stand_idle_smelling_down_0",			"stand_check_corpse_0" },
		{ "stand_idle_smelling_look_around_0",	"stand_check_corpse_0" },
		{ "stand_idle_dig_ground_0",			"stand_check_corpse_0" },
		{ "stand_idle_howl_0",					"stand_idle_1" },
		{ "stand_growl_idle_0",					"stand_threaten_0" },
		{ "stand_idle_shake_0",					"stand_idle_0" },
		{ "stand_sit_down_0",					"stand_idle_0" },
		{ "sit_idle_0",							"stand_idle_0" },
		{ "sit_idle_1",							"sit_idle_0" },
		{ "sit_idle_2",							"sit_idle_0" },
		{ "sit_stand_up_0",						"stand_idle_0" },
		{ "sit_lie_down_0",						"stand_idle_0" },
		{ "lie_to_sit_0",						"stand_idle_0" },
		{ "stand_eat_0",						"stand_idle_0" },
		{ "stand_threaten_0",					"stand_idle_0" },
	};

	LPCSTR const *animation = animations[current_anim < sizeof(animations)/sizeof(animations[0]) ? current_anim : 0];
	return smart_cast<IKinematicsAnimated*>(Visual())->ID_Cycle_Safe(animation[0]).valid() ? animation[0] : animation[1];
}

void CAI_Dog::CheckSpecParams(u32 spec_params)
{
	if ((spec_params & ASP_CHECK_CORPSE) == ASP_CHECK_CORPSE) {
		com_man().seq_run(anim().get_motion_id(eAnimCheckCorpse));
	}
	
	if ((spec_params & ASP_THREATEN) == ASP_THREATEN) {
		anim().SetCurAnim(eAnimThreaten);
	}
}



#ifdef _DEBUG
void CAI_Dog::debug_on_key(int key)
{
	IKinematicsAnimated *skel = smart_cast<IKinematicsAnimated *>(Visual());

	switch (key){
	case DIK_1:
		Msg("Ohhhhhhhhhhhhhhh! Here it is!");
		// strafe left
		//com_man().seq_run(skel->ID_Cycle_Safe("stand_turn_ls_0"));
		break;
	case DIK_2:
		// strafe right
		com_man().seq_run(skel->ID_Cycle_Safe("stand_turn_ls_0"));
		break;
	case DIK_3:
		// threaten
		com_man().seq_run(skel->ID_Cycle_Safe("stand_threaten_0"));
		break;
	case DIK_0:
		Msg("Ohhhhhhhhhhhhhhh! Here it is!");
		break;
	}
}
#endif

