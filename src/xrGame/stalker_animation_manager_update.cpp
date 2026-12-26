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
#include "stalker_planner.h" // PROBE
#include "sight_manager.h" // PROBE
#include "agent_manager.h" // PROBE
#include "agent_plan_manager.h" // PROBE
#include "../xrEngine/SkeletonMotions.h" // PROBE

static LPCSTR PROBE_name(IKinematicsAnimated& animated, MotionID motion) { if (!motion.valid()) return "-"; accel_map* names = const_cast<shared_motions&>(animated.LL_MotionsSlot(motion.slot)).cycle(); for (auto const& i : *names) if (i.second == motion.idx) return *i.first; names = const_cast<shared_motions&>(animated.LL_MotionsSlot(motion.slot)).fx(); for (auto const& i : *names) if (i.second == motion.idx) return *i.first; return "?"; }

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

		{ CBlend* PROBE_b = play.first->blend(); Msg("PROBE_INTERRUPTED %d %s of part %d : state %d, time %.2f of %.2f, stops %d", object().ID(), PROBE_name(*m_skeleton_animated, play.first->animation()), int(play.first - &m_script), PROBE_b->blend_state(), PROBE_b->timeCurrent, PROBE_b->timeTotal, PROBE_b->stop_at_end); }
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
	torso().animation		(assign_torso_animation());
	torso().play			(m_skeleton_animated,torso_play_callback,false,false);

	// some of the motions come in a tenth of a second, the upper body would jump
	static const float		max_accrue = 4.f;
	if (torso().blend())
		torso().blend()->blendAccrue	= _min(torso().blend()->blendAccrue,max_accrue);

	CBlend* const			blend = torso().blend();
	if (!blend)
		return;

	// The arm is drawn back as long as the grenade needs, by itself it jerks back five times as fast and then again, till the grenade is ready.
	// It has not come to the very end when the swing begins, otherwise it would begin anew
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

// PROBE : who steps not where he goes, once in a quarter of a second
static void PROBE_feet(CAI_Stalker& object, CStalkerAnimationManager& manager, IKinematicsAnimated& animated, int direction, int wished)
{
	struct record { Fvector position; u32 time; };
	static xr_map<u16,record> records;
	record& last = records[object.ID()];
	if (Device.dwTimeGlobal < last.time + 250) return;
	Fvector way = Fvector().sub(object.Position(), last.position); float const seconds = float(Device.dwTimeGlobal - last.time)/1000.f; bool const fresh = seconds < .5f;
	last.position = object.Position(); last.time = Device.dwTimeGlobal; way.y = 0.f;
	if (!fresh || (way.magnitude() < .4f*seconds) || !manager.legs().animation().valid()) return;
	static float const angles[] = { 0.f, PI, PI_DIV_2, -PI_DIV_2 };
	float yaw = 0.f, pitch, real_yaw = way.getH(); bool const known = object.sight().GetDirectionAngles(yaw, pitch);
	float const body = object.movement().body_orientation().current.yaw, slip = rad2deg(angle_difference(body + real_yaw, angles[direction]));
	if (slip > 40.f) Msg("PROBE_FEET %d %s slip %.0f : goes %.0f, path %.0f (%d), body %.0f, head %.0f, steps %d, wants %d, mental %d move %d speed %.1f of %.1f, turn %.2f", object.ID(), PROBE_name(animated, manager.legs().animation()), slip, rad2deg(-real_yaw), rad2deg(-yaw), known, rad2deg(body), rad2deg(object.movement().head_orientation().current.yaw), direction, wished, object.movement().mental_state(), object.movement().movement_type(), way.magnitude()/seconds, object.movement().speed(), object.movement().turn_factor());
}

// PROBE : how fast the standing foot moves over the ground, in windows of a third of a second, with everything that may be the reason
static void PROBE_slide(CAI_Stalker& object, CStalkerAnimationManager& manager, IKinematicsAnimated& animated)
{
	struct record { Fvector start, l, r; u32 time, last, frames; float slide; MotionID motion; float blend, turn, wished; };
	static xr_map<u16,record> records;
	CBlend* legs = manager.legs().blend();
	if (!legs || (Device.dwFrame > object.Visual()->getVisData().hom_frame + 3)) { records.erase(object.ID()); return; }
	IKinematics& bones = *object.Visual()->dcast_PKinematics();
	Fvector l, r; object.XFORM().transform_tiny(l, bones.LL_GetTransform(bones.LL_BoneID("bip01_l_foot")).c); object.XFORM().transform_tiny(r, bones.LL_GetTransform(bones.LL_BoneID("bip01_r_foot")).c); l.y = r.y = 0.f;
	Fvector here = object.Position(); here.y = 0.f;
	auto i = records.find(object.ID());
	if ((i == records.end()) || !(i->second.motion == manager.legs().animation()) || (Device.dwTimeGlobal > i->second.last + 100)) {
		record now; now.start = here; now.l = l; now.r = r; now.time = now.last = Device.dwTimeGlobal; now.frames = 0; now.slide = 0.f; now.motion = manager.legs().animation(); now.blend = legs->blendAmount; now.turn = object.movement().turn_factor(); now.wished = object.movement().speed();
		records[object.ID()] = now; return;
	}
	record& w = i->second; if (w.last == Device.dwTimeGlobal) return;
	float const step = float(Device.dwTimeGlobal - w.last)/1000.f; w.slide += _min(l.distance_to(w.l), r.distance_to(w.r)); w.l = l; w.r = r; w.last = Device.dwTimeGlobal; ++w.frames; (void)step;
	if (Device.dwTimeGlobal < w.time + 330) return;
	float const time = float(Device.dwTimeGlobal - w.time)/1000.f, speed = here.distance_to(w.start)/time;
	Fvector way = Fvector().sub(here, w.start); float side = way.magnitude() > EPS_L ? rad2deg(angle_normalize_signed(object.movement().body_orientation().current.yaw + way.getH())) : 0.f;
	if (speed > .3f) Msg("PROBE_SLIDE %d %s slide %.2f body %.2f told %.2f legs x%.2f def %.2f mixed %.2f turn %.2f side %.0f frames %d state %d mental %d wound %.2f factor %.2f far %.0f", object.ID(), PROBE_name(animated, w.motion), w.slide/time, speed, w.wished, legs->speed, animated.LL_GetMotionDef(w.motion)->Speed(), w.blend, w.turn, side, w.frames, object.movement().body_state(), object.movement().mental_state(), object.wound_speed(), object.movement().speed_factor(), object.Position().distance_to(Device.vCameraPosition));
	records.erase(object.ID());
}

// PROBE : who is carried while his legs do not walk, in windows of a second
static void PROBE_carried(CAI_Stalker& object, CStalkerAnimationManager& manager, IKinematicsAnimated& animated)
{
	struct record { Fvector start; u32 time, frames, idle, changes, stops; MotionID motion; float way, max_step; Fvector last; bool stood; };
	static xr_map<u16,record> records;
	record& w = records[object.ID()]; MotionID const motion = manager.legs().animation(); LPCSTR const name = PROBE_name(animated, motion); bool const walks = strstr(name, "walk") || strstr(name, "run") || strstr(name, "escape");
	bool const stands = manager.standing(); u32 const time = Device.dwTimeGlobal;
	if (!motion.valid() || (time > w.time + 1500)) { w.start = w.last = object.Position(); w.time = time; w.frames = w.idle = w.changes = w.stops = 0; w.way = w.max_step = 0.f; w.motion = motion; w.stood = stands; return; }
	float const step = object.Position().distance_to(w.last); w.last = object.Position(); w.way += step; w.max_step = _max(w.max_step, step); ++w.frames; if (!walks && (step > .003f)) ++w.idle; if (!(motion == w.motion)) ++w.changes; w.motion = motion; if (stands != w.stood) ++w.stops; w.stood = stands;
	if (time < w.time + 1000) return;
	if ((w.way > .2f) && ((w.idle*4 > w.frames) || (w.stops > 3)))
		Msg("PROBE_CARRIED %d act %d %s, %s : went %.2f m, %d of %d frames with legs that stand, %d motions, %d stops and starts, the longest step %.2f, type %d wants %d, state %d wants %d, speed %.2f, path done %d, blocked %d, suppressed %d, covers %d", object.ID(), object.combat_action_id(), object.movement().body_state() ? "stands" : "crouches", name, w.way, w.idle, w.frames, w.changes, w.stops, w.max_step, object.movement().movement_type(), object.movement().target_movement_type(), object.movement().body_state(), object.movement().target_body_state(), object.movement().speed(), object.movement().path_completed(), object.fire_blocked(), object.suppressed(), object.agent_manager().plan().covers(&object));
	w.time = 0;
}

// PROBE : who changes his pose or the motion of his hands more often than a man does, with what he was busy
static void PROBE_twitch(CAI_Stalker& object, CStalkerAnimationManager& manager, IKinematicsAnimated& animated)
{
	struct change { u32 time; string64 what; };
	struct record { xr_vector<change> changes; int body; MotionID torso; u32 told; };
	static xr_map<u16,record> records;
	record& last = records[object.ID()];
	int const body = object.movement().body_state(); MotionID const torso = manager.global().animation().valid() ? manager.global().animation() : manager.torso().animation(); u32 const act = object.combat_action_id();
	if ((body == last.body) && (torso == last.torso)) return;
	{ static xr_map<u16,u32> PROBE_hands; CMissile* missile = smart_cast<CMissile*>(object.inventory().ActiveItem()); if (missile) PROBE_hands[object.ID()] = Device.dwTimeGlobal; u32 const seen = PROBE_hands[object.ID()]; if (seen && (Device.dwTimeGlobal < seen + 2500)) Msg("PROBE_HANDS %d at %d : %s, grenade in the hand %d state %d, act %d, whole body %d", object.ID(), Device.dwTimeGlobal, PROBE_name(animated, torso), missile ? missile->ID() : 0, missile ? int(missile->GetState()) : -1, act, manager.global().animation().valid()); } // PROBE
	change now; now.time = Device.dwTimeGlobal; if (body != last.body) sprintf_s(now.what, "%s", body ? "UP" : "DOWN"); else sprintf_s(now.what, "%s", PROBE_name(animated, torso)); last.body = body; last.torso = torso;
	string64 whole; sprintf_s(whole, "%.46s/%d", now.what, act); strcpy_s(now.what, whole);
	last.changes.push_back(now); while (last.changes.front().time + 2000 < now.time) last.changes.erase(last.changes.begin());
	if ((last.changes.size() < 6) || (now.time < last.told + 4000)) return;
	last.told = now.time; string2048 text = ""; for (change const& i : last.changes) { string128 one; sprintf_s(one, " %d:%s", now.time - i.time, i.what); strcat_s(text, one); }
	Msg("PROBE_TWITCH %d rank %d :%s", object.ID(), object.Rank(), text);
}

// PROBE : who does not move at all for longer than two seconds
static void PROBE_frozen(CAI_Stalker& object, CStalkerAnimationManager& manager, IKinematicsAnimated& animated)
{
	struct record { Fvector l, r, h; u32 since; bool told; };
	static xr_map<u16,record> records;
	if (!object.g_Alive()) return;
	IKinematics& bones = *object.Visual()->dcast_PKinematics();
	record now; now.l = bones.LL_GetTransform(bones.LL_BoneID("bip01_l_foot")).c; now.r = bones.LL_GetTransform(bones.LL_BoneID("bip01_r_foot")).c; now.h = bones.LL_GetTransform(bones.LL_BoneID("bip01_r_hand")).c;
	record& last = records[object.ID()];
	if (now.l.distance_to(last.l) + now.r.distance_to(last.r) + now.h.distance_to(last.h) > .002f) { now.since = Device.dwTimeGlobal; now.told = false; last = now; return; }
	if (last.told || (Device.dwTimeGlobal < last.since + 2000)) return;
	last.told = true;
	auto name = [&](CStalkerAnimationPair const& pair) { return PROBE_name(animated, pair.animation()); };
	auto time = [&](CStalkerAnimationPair const& pair) { return pair.blend() ? pair.blend()->timeCurrent : -1.f; };
	auto speed = [&](CStalkerAnimationPair const& pair) { return pair.blend() ? pair.blend()->speed : -1.f; };
	Msg("PROBE_FROZEN %d at %.1f %.1f %.1f, seen %d ago : script %s global %s %.2f x%.2f legs %s %.2f x%.2f torso %s %.2f x%.2f, speed %.2f, controller %d, act %d", object.ID(), VPUSH(object.Position()), Device.dwFrame - object.Visual()->getVisData().hom_frame,
		name(manager.script()), name(manager.global()), time(manager.global()), speed(manager.global()), name(manager.legs()), time(manager.legs()), speed(manager.legs()), name(manager.torso()), time(manager.torso()), speed(manager.torso()),
		object.movement().speed(), object.animation_movement_controlled(), object.brain().initialized() ? int(object.brain().current_action_id()) : -1);
}

void CStalkerAnimationManager::update						()
{
	START_PROFILE("stalker/client_update/animations")
	// it was caught here and thrown again, so nobody could see where it had happened
	update_impl			();
	PROBE_frozen(object(), *this, *m_skeleton_animated); // PROBE
	if (object().g_Alive()) PROBE_twitch(object(), *this, *m_skeleton_animated); // PROBE
	if (object().g_Alive()) PROBE_carried(object(), *this, *m_skeleton_animated); // PROBE
	if (object().g_Alive()) PROBE_slide(object(), *this, *m_skeleton_animated); // PROBE
	if (object().g_Alive()) PROBE_feet(object(), *this, *m_skeleton_animated, m_previous_speed_direction, m_current_direction); // PROBE
	STOP_PROFILE
}
