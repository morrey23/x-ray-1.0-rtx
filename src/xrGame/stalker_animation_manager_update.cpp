////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_manager_update.cpp
//	Created 	: 25.02.2003
//  Modified 	: 13.12.2006
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation manager update cycle
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "game_object_space.h"
#include "script_callback_ex.h"
#include "profiler.h"
#include "stalker_movement_manager.h"
#include "inventory.h"
#include "weapon.h"
#include "missile.h"
#include "stalker_animation_manager_impl.h"
#include "motion_room.h"

void CStalkerAnimationManager::play_delayed_callbacks	()
{
	if (m_call_script_callback) {
		m_call_script_callback	= false;
		object().callback		(GameObject::eScriptAnimation)	();
		return;
	}

	if (m_call_global_callback) {
		m_call_global_callback	= false;
		if (m_global_callback)
			m_global_callback	();
		return;
	}
}

IC	bool CStalkerAnimationManager::script_callback			() const
{
	if (script_animations().empty())
		return				(false);
	
	return					(object().callback(GameObject::eScriptAnimation));
}

IC	bool CStalkerAnimationManager::need_update				() const
{
	if (script_callback())
		return				(true);

	return					(non_script_need_update());
}

IC	void CStalkerAnimationManager::update_tracks			()
{
	if (!need_update())
		return;

	m_skeleton_animated->UpdateTracks	();
}

// nobody tells the end of a motion that another one has been played over, he would stand in its last pose for ever
void CStalkerAnimationManager::end_interrupted				()
{
	CBlend					blend;
	blend.CallbackParam		= &object();
	for (auto const& play : { std::make_pair(&m_script,&script_play_callback), std::make_pair(&m_global,&global_play_callback), std::make_pair(&m_head,&head_play_callback), std::make_pair(&m_torso,&torso_play_callback), std::make_pair(&m_legs,&legs_play_callback) }) {
		if (!play.first->interrupted())
			continue;

		// a motion that goes round has no end
		if (m_skeleton_animated->LL_GetMotionDef(play.first->animation())->StopAtEnd())
			play.second		(&blend);
		else
			play.first->make_inactual	();
	}
}

#ifdef USE_HEAD_BONE_PART_FAKE
IC	void CStalkerAnimationManager::play_script_impl			()
{
	global().reset			();
	torso().reset			();
	m_sign.reset			();
	legs().reset			();

	const CStalkerAnimationScript	&selected = assign_script_animation();
	script().animation		(selected.animation());
	if (selected.use_movement_controller()) {
		script().target_matrix	(selected.transform(object()));
		if ( m_start_new_script_animation ) {
			m_start_new_script_animation	= false;
			if ( selected.has_transform() && object().animation_movement( ) )
				object().destroy_anim_mov_ctrl	( );
		}
	}

	script().play			(
		m_skeleton_animated,
		script_play_callback,
		selected.use_movement_controller(),
		selected.local_animation(),
		false,
		m_script_bone_part_mask
	);

	head().animation		(assign_head_animation());
	head().play				(m_skeleton_animated,head_play_callback,false,false);
}
#else // USE_HEAD_BONE_PART_FAKE
IC	void CStalkerAnimationManager::play_script_impl			()
{
	global().reset			();
	head().reset			();
	torso().reset			();
	legs().reset			();

	const CStalkerAnimationScript	&selected = assign_script_animation();
	script().animation		(selected.animation());
	script().play			(
		m_skeleton_animated,
		script_play_callback,
		selected.use_movement_controller(),
		selected.local_animation(),
		false,
		m_script_bone_part_mask
	);
}
#endif // USE_HEAD_BONE_PART_FAKE

bool CStalkerAnimationManager::play_script					()
{
	if (script_animations().empty() || object().crawls()) {
		m_start_new_script_animation	= false;
		script().reset		();
		return				(false);
	}

	play_script_impl		();

	return					(true);
}

#ifdef USE_HEAD_BONE_PART_FAKE
IC	void CStalkerAnimationManager::play_global_impl			(const MotionID &animation, bool const &animation_movement_controller)
{
	torso().reset			();
	legs().reset			();

	// after a sign the pose takes the torso back
	bool const				signed_before = !!m_sign.animation();
	bool const				signs = play_sign();
	if (signed_before && !signs)
		global().make_inactual	();

	global().animation		(animation);
	global().play			(
		m_skeleton_animated,
		global_play_callback,
		animation_movement_controller,
		true,
		false,
		signs ? m_script_bone_part_mask & ~m_torso_bone_part_mask : m_script_bone_part_mask,
		true
	);

	if (m_global_modifier)
		m_global_modifier	(global().blend());

	head().animation		(assign_head_animation());
	head().play				(m_skeleton_animated,head_play_callback,false,false);
}
#else // USE_HEAD_BONE_PART_FAKE
IC	void CStalkerAnimationManager::play_global_impl			(const MotionID &animation, bool const &animation_movement_controller)
{
	head().reset			();
	torso().reset			();
	legs().reset			();

	global().animation		(animation);
	global().play			(m_skeleton_animated,global_play_callback,false,false,false);
}
#endif // USE_HEAD_BONE_PART_FAKE

bool CStalkerAnimationManager::play_global					()
{
	bool					animation_movement_controller = false;
	const MotionID			&global_animation = assign_global_animation(animation_movement_controller);
	if (!global_animation) {
		global().reset		();
		return				(false);
	}

	play_global_impl		(global_animation, animation_movement_controller);

	return					(true);
}

IC	void CStalkerAnimationManager::play_head				()
{
	head().animation		(assign_head_animation());
	head().play				(m_skeleton_animated,head_play_callback,false,false);
}

IC	void CStalkerAnimationManager::play_torso				()
{
	torso().animation		(steady_torso_animation(assign_torso_animation()));
	torso().play			(m_skeleton_animated,torso_play_callback,false,false);

	// some of the motions come in a tenth of a second, the upper body would jump
	static const float		max_accrue = 4.f;
	if (torso().blend())
		torso().blend()->blendAccrue	= _min(torso().blend()->blendAccrue,max_accrue);

	CBlend* const			blend = torso().blend();
	if (!blend)
		return;

	// The arm is drawn back as long as the grenade needs : CAI_Stalker::missile_delay. It has not come to the very end when the swing begins,
	// otherwise it would begin anew
	static const u32		margin = 100;
	CMissile const* const	missile = smart_cast<CMissile*>(object().inventory().ActiveItem());
	if (missile && (missile->GetState() == CMissile::eThrowStart))
		blend->speed		= 1000.f*(blend->timeTotal - blend->timeCurrent)/float(missile->MotionTimeLeft() + margin);

	// the hands keep up with the weapon : CWeapon::GetMotionDelay
	CWeapon const* const	weapon = smart_cast<CWeapon*>(object().inventory().ActiveItem());
	if (!weapon || (weapon->GetState() != CWeapon::eReload))
		return;

	blend->speed			= m_skeleton_animated->LL_GetMotionDef(torso().animation())->Speed()/weapon->GetMotionDelay(CWeapon::eReload);

	// a weapon that needs longer than the hands would make them begin anew at the end
	static const float		min_speed = .3f;
	if (blend->stop_at_end && weapon->MotionTimeLeft())
		blend->speed		= _min(blend->speed,_max(1000.f*(blend->timeTotal - blend->timeCurrent)/float(weapon->MotionTimeLeft()),min_speed));
}

bool CStalkerAnimationManager::play_sign					()
{
	const MotionID			&animation = assign_sign_animation();
	if (!animation) {
		m_sign.reset		();
		return				(false);
	}

	torso().reset			();
	m_sign.animation		(animation);
	m_sign.play				(m_skeleton_animated,0,false,true,false,m_torso_bone_part_mask,true);

	return					(true);
}

void CStalkerAnimationManager::play_legs					()
{
	float					speed = 0.f;
	bool					first_time = !legs().animation();
	bool					result = legs().animation(assign_legs_animation());
	
	if (!first_time && !result && legs().blend())
		m_previous_speed	= legs_mixed_speed();

	legs().play				(m_skeleton_animated,legs_play_callback,false,false,!fis_zero(m_target_speed));

	if (result)
		speed				= legs_mixed_speed();

	if (fis_zero(speed))
		return;
	
	if (!legs().blend())
		return;

	// the feet keep up with the body, but while he turns he steps on the spot rather than glides aside
	static const float		min_step = .2f, min_turn_step = .5f, min_speed = .3f, max_speed = 2.f;
	float const				step = motion_room::get_step(object(),legs().animation()).magnitude();
	if (step > min_step)
		legs().blend()->speed	= clampr(speed*_max(min_turn_step/object().movement().turn_factor(),1.f)/step,min_speed,max_speed);

	object().movement().setup_speed_from_animation	(speed);
}

void CStalkerAnimationManager::update_impl					()
{
	if (!object().g_Alive())
		return;

	if (object().movement().speed(object().character_physics_support()->movement()) >= EPS_L)
		m_move_time			= Device.dwTimeGlobal;

	update_tracks			();
	end_interrupted			();
	play_delayed_callbacks	();

	if (play_script())
		return;

	if (play_global()) 
		return;

	play_head				();
	if (!play_sign())
		play_torso			();
	play_legs				();

	torso().synchronize		(m_skeleton_animated,m_legs);
}

void CStalkerAnimationManager::update						()
{
	START_PROFILE("stalker/client_update/animations")
	// it was caught here and thrown again, so nobody could see where it had happened
	update_impl			();
	STOP_PROFILE
}
