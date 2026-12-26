////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_combat_actions_drag.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stalker combat action classes : a wounded comrade is dragged out of the fire
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stalker_combat_actions.h"
#include "ai/stalker/ai_stalker.h"
#include "script_game_object.h"
#include "stalker_decision_space.h"
#include "movement_manager_space.h"
#include "detail_path_manager_space.h"
#include "stalker_movement_manager.h"
#include "restricted_object.h"
#include "stalker_planner.h"
#include "stalker_animation_manager.h"
#include "sight_manager.h"
#include "memory_manager.h"
#include "enemy_manager.h"
#include "visual_memory_manager.h"
#include "ai_object_location.h"
#include "level_graph.h"
#include "cover_point.h"
#include "agent_manager.h"
#include "agent_plan_manager.h"
#include "inventory.h"
#include "weapon.h"
#include "motion_room.h"
#include "dragged_body.h"
#include "bone_turn.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"

using namespace StalkerSpace;
using namespace StalkerDecisionSpace;

static const float	s_collar_distance	= .64f;		// before him, where his motions hold the collar, see probe/anims/drag.js
static const float	s_collar_height		= .47f;
static const float	s_reached_distance	= .35f;		// the spring at the collar brings the wounded nearer by so much
static const float	s_max_start_angle	= PI_DIV_8;	// he turns to the wounded first
static const float	s_prepare_distance	= 4.f;		// he takes the weapon away on the last steps
static const u32	s_max_weapon_time	= 2500;		// then he holds with one hand
static const u32	s_max_wait_time		= 6000;		// the wounded has to lie down on his back
static const u32	s_max_stand_time	= 3000;		// something is in the way
static const float	s_swing_angle		= deg2rad(100.f);	// from the head of the wounded to the way, he would step over him
static const float	s_swing_distance	= 1.2f;		// from the wounded to one side
static const float	s_arrived_distance	= .7f;
static const float	s_min_speed			= .8f;
static const float	s_max_speed			= 1.2f;
static const float	s_acceleration		= .9f;
static const float	s_grip_time			= .35f;		// the hands come to the collar and let it go
static const float	s_max_lean			= deg2rad(25.f);
static const float	s_lean_factor		= 10.f;		// radians a second for every metre that the hands do not reach
static const float	s_max_lean_speed	= 1.2f;
static const float	s_rise_speed		= .15f;		// he stands up again as far as his hands let him
static const float	s_pistol_rank		= .5f;		// of those who fire on the way
static const float	s_pistol_time		= .35f;		// he raises it and lowers it
static const float	s_pistol_speed		= 8.f;		// so quickly it comes to another enemy, the part of the way in a second
static const float	s_max_pistol_yaw	= PI_DIV_4;
static const float	s_max_pistol_pitch	= PI_DIV_6;

CStalkerCombatActionDragWounded::CStalkerCombatActionDragWounded	(CAI_Stalker *object, LPCSTR action_name) :
	inherited							(object,action_name),
	m_state								(eStateApproach),
	m_state_time						(0),
	m_hold								(eHoldWeapon)
{
}

void CStalkerCombatActionDragWounded::initialize		()
{
	inherited::initialize				();

	object().movement().set_desired_direction	(0);
	object().movement().set_path_type			(MovementManager::ePathTypeLevelPath);
	object().movement().set_detail_path_type	(DetailPathManager::eDetailPathTypeSmooth);
	object().movement().set_mental_state		(eMentalStateDanger);
	object().brain().affect_cover		(false);

	m_storage->set_property				(eWorldPropertyInCover,			false);
	m_storage->set_property				(eWorldPropertyLookedOut,		false);
	m_storage->set_property				(eWorldPropertyPositionHolded,	false);
	m_storage->set_property				(eWorldPropertyEnemyDetoured,	false);

	m_hold								= choose_hold();
	m_speed								= 0.f;
	m_lean								= 0.f;
	m_grip_weight						= 0.f;
	m_aim_weight						= 0.f;
	select_state						(eStateApproach);
}

void CStalkerCombatActionDragWounded::finalize		()
{
	inherited::finalize					();

	if (m_state != eStateLay) Msg("PROBE_DRAG %s lets go in the state %d after %.1f s, speed %.2f",*object().cName(),m_state,float(Device.dwTimeGlobal - m_state_time)/1000.f,m_speed); // PROBE
	unbind_global_selector				();
	if (object().g_Alive())
		object().movement().set_nearest_accessible_position	();
}

void CStalkerCombatActionDragWounded::select_state	(EState state)
{
	m_state								= state;
	m_state_time						= Device.dwTimeGlobal;
}

// what is left is done where the wounded lies now
void CStalkerCombatActionDragWounded::complete		(LPCSTR reason)
{
	Msg("PROBE_DRAG %s ends : %s, state %d, hold %d",*object().cName(),reason,m_state,m_hold); // PROBE
	object().agent_manager().plan().on_drag_completed	();
}

void CStalkerCombatActionDragWounded::execute		()
{
	inherited::execute					();

	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (!object().memory().enemy().selected() || (plan.helper() != &object()) || !plan.drag_cover())
		return;

	const CAI_Stalker					&wounded = *plan.helped();
	switch (m_state) {
		case eStateApproach : {
			approach					(wounded);
			break;
		}
		case eStateTake :
		case eStateLay : {
			stand						(wounded);
			break;
		}
		case eStateSwing :
		case eStateDrag : {
			const CDraggedBody			*body = wounded.dragged_body();
			if (!body || !body->taken()) {
				stand					(wounded);
				if (Device.dwTimeGlobal > m_state_time + s_max_stand_time)
					complete			("he can not be taken");
				break;
			}

			if (m_state == eStateSwing)
				go						(wounded,m_swing_position,m_swing_vertex_id);
			else
				go						(wounded,plan.drag_cover()->position(),plan.drag_cover()->level_vertex_id());
			break;
		}
	}
}

MotionID CStalkerCombatActionDragWounded::select_animation	(bool &animation_movement_controller)
{
	animation_movement_controller		= false;

	string64							name;
	sprintf_s							(name,m_state == eStateTake ? "norm_drag_in_%d" : (m_state == eStateLay ? "norm_drag_out_%d" : "norm_drag_%d"),m_hold);
	return								(smart_cast<IKinematicsAnimated*>(object().Visual())->ID_Cycle_Safe(name));
}

void CStalkerCombatActionDragWounded::on_animation_end	()
{
	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (plan.helper() != &object())
		return;

	if (m_state == eStateTake)
		select_state					(choose_way(*plan.helped()));
	else if (m_state == eStateLay)
		complete						("he lies in the cover");
}

//////////////////////////////////////////////////////////////////////////
// the way to him
//////////////////////////////////////////////////////////////////////////

// both hands are better, but not every weapon has a strap. The experienced can fire a pistol with one hand
CStalkerCombatActionDragWounded::EHold CStalkerCombatActionDragWounded::choose_hold	() const
{
	CWeapon								*pistol = smart_cast<CWeapon*>(object().inventory().ItemFromSlot(PISTOL_SLOT));
	if (pistol && pistol->can_kill() && (object().rank_cover() >= s_pistol_rank))
		return							(eHoldPistol);

	const CWeapon						*weapon = smart_cast<const CWeapon*>(object().best_weapon());
	return								(!weapon || weapon->can_be_strapped() ? eHoldBoth : eHoldWeapon);
}

void CStalkerCombatActionDragWounded::prepare_weapon	()
{
	if (m_hold == eHoldPistol)
		object().CObjectHandler::set_goal	(eObjectActionAimReady1,object().inventory().ItemFromSlot(PISTOL_SLOT));
	else
		object().CObjectHandler::set_goal	(m_hold == eHoldBoth ? eObjectActionStrapped : eObjectActionIdle,object().best_weapon());
}

bool CStalkerCombatActionDragWounded::weapon_ready	() const
{
	if (m_hold == eHoldPistol)
		return							(object().inventory().ActiveItem() && (object().inventory().ActiveItem() == object().inventory().ItemFromSlot(PISTOL_SLOT)));

	return								((m_hold != eHoldBoth) || !object().melee_slot());
}

// to the head of the wounded, face to face with him
void CStalkerCombatActionDragWounded::approach		(const CAI_Stalker &wounded)
{
	Fvector								collar, direction;
	wounded.find_collar					(collar,direction);
	Fvector								position = Fvector().mad(collar,direction,s_collar_distance);
	u32 const							level_vertex_id = ai().level_graph().check_position_in_direction(wounded.ai_location().level_vertex_id(),wounded.Position(),position);
	if (!ai().level_graph().valid_vertex_id(level_vertex_id) || !object().movement().restrictions().accessible(level_vertex_id)) {
		complete						("no place at his head");
		return;
	}
	position.y							= ai().level_graph().vertex_plane_y(level_vertex_id,position.x,position.z);

	float const							distance = object().Position().distance_to(position);
	object().movement().set_nearest_accessible_position	(position,level_vertex_id);
	object().movement().set_body_state	(eBodyStateStand);
	if (distance < s_prepare_distance)
		prepare_weapon					();
	else if (fire_make_sense())
		fire							();
	else
		aim_ready						();

	if (!object().movement().path_completed() || (distance > s_reached_distance)) {
		object().movement().set_movement_type	(distance < 2.f*s_reached_distance ? eMovementTypeWalk : eMovementTypeRun);
		object().sight().setup			(CSightAction(SightManager::eSightTypePathDirection));
		m_state_time					= Device.dwTimeGlobal;
		return;
	}

	stand								(wounded);
	u32 const							time = Device.dwTimeGlobal - m_state_time;
	if (!weapon_ready() && (time > s_max_weapon_time))
		m_hold							= eHoldWeapon;

	float const							angle = angle_difference(object().movement().m_body.current.yaw,-Fvector().invert(direction).getH());
	if (weapon_ready() && !wounded.crawls() && (angle <= s_max_start_angle))
		start_animation					();
	else if (time > s_max_wait_time)
		complete						("he does not lie on his back");
}

void CStalkerCombatActionDragWounded::stand			(const CAI_Stalker &wounded)
{
	object().movement().set_movement_type	(eMovementTypeStand);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,wounded.Position(),true));
	object().sight().turning_in_place	(true);
}

void CStalkerCombatActionDragWounded::start_animation	()
{
	select_state						(eStateTake);
	object().animation().remove_bone_callbacks	();
	bind_global_selector				(true);
	object().animation().global_modifier	(CStalkerAnimationManager::AnimationModifier(this,&CStalkerCombatActionDragWounded::update_animation));

	IKinematics							*skeleton = smart_cast<IKinematics*>(object().Visual());
	skeleton->LL_GetBoneInstance		(skeleton->LL_BoneID("bip01_spine")).set_callback(bctCustom,&callback_spine,this);
}

//////////////////////////////////////////////////////////////////////////
// the way back
//////////////////////////////////////////////////////////////////////////

// He does not step over the wounded : if his feet lie to the cover, he swings him round first
CStalkerCombatActionDragWounded::EState CStalkerCombatActionDragWounded::choose_way	(const CAI_Stalker &wounded)
{
	Fvector								collar, direction;
	wounded.find_collar					(collar,direction);
	Fvector								way = Fvector().sub(object().agent_manager().plan().drag_cover()->position(),wounded.Position());
	way.y								= 0.f;
	Msg("PROBE_DRAG %s drags %s : %.1f m, %.0f degrees from his head, hold %d, fights on %d, rank %d",*object().cName(),*wounded.cName(),way.magnitude(),rad2deg(acosf(clampr(Fvector(way).normalize_safe().dotproduct(direction),-1.f,1.f))),m_hold,wounded.fights_on(),object().Rank()); // PROBE
	if (way.normalize_safe().dotproduct(direction) > _cos(s_swing_angle))
		return							(eStateDrag);

	Fvector								side = Fvector().set(direction.z,0.f,-direction.x);
	if (side.dotproduct(way) < 0.f)
		side.invert						();
	for (float distance : { s_swing_distance, -s_swing_distance }) {
		m_swing_position.mad			(collar,side,distance);
		m_swing_vertex_id				= ai().level_graph().check_position_in_direction(wounded.ai_location().level_vertex_id(),wounded.Position(),m_swing_position);
		if (ai().level_graph().valid_vertex_id(m_swing_vertex_id) && object().movement().restrictions().accessible(m_swing_vertex_id))
			return						(eStateSwing);
	}
	return								(eStateDrag);
}

void CStalkerCombatActionDragWounded::go			(const CAI_Stalker &wounded, const Fvector &position, u32 level_vertex_id)
{
	object().movement().set_nearest_accessible_position	(position,level_vertex_id);
	object().movement().set_body_state		(eBodyStateStand);
	object().movement().set_movement_type	(eMovementTypeWalk);
	object().sight().setup				(CSightAction(SightManager::eSightTypePosition,wounded.Position(),true));
	if (m_hold == eHoldPistol)
		fire_pistol						();

	// he is a while on the spot before the path is ready
	if (m_speed > .5f*s_min_speed)
		m_state_time					= Device.dwTimeGlobal;

	bool const							arrived = object().movement().path_completed() && (object().Position().distance_to(position) <= s_arrived_distance);
	if (arrived || (Device.dwTimeGlobal > m_state_time + s_max_stand_time))
		select_state					(m_state == eStateSwing ? eStateDrag : eStateLay);
}

// He goes so fast as he can with such a load, the wounded comes along by the collar and the hands come to that very man
void CStalkerCombatActionDragWounded::update_animation	(CBlend *blend)
{
	const CAgentPlanManager				&plan = object().agent_manager().plan();
	if (!blend || (plan.helper() != &object()))
		return;

	CAI_Stalker							&wounded = *plan.helped();
	float const							time_delta = object().client_update_fdelta();
	bool const							walks = (m_state == eStateSwing) || (m_state == eStateDrag);
	Fvector								collar;
	object().XFORM().transform_tiny		(collar,Fvector().set(0.f,s_collar_height,s_collar_distance));
	bool const							leads = walks && wounded.drag(collar,time_delta);

	const CDraggedBody					*body = wounded.g_Alive() ? wounded.dragged_body() : 0;
	float const							shift = s_acceleration*time_delta;
	bool const							goes = leads && body->taken() && !object().movement().path_completed();
	m_speed								+= clampr((goes ? clampr(object().rank_speed()*object().wound_speed(),s_min_speed,s_max_speed) : 0.f) - m_speed,-shift,shift);
	if (walks) {
		object().movement().setup_speed_from_animation	(m_speed);
		tune_blends						(*blend,0.f,flt_max,blend->blendAccrue,m_speed/_max(motion_room::get_step(object(),blend->motionID).magnitude(),EPS_L));
	}

	m_grip_weight						= clampr(m_grip_weight + (leads ? time_delta : -time_delta)/s_grip_time,0.f,1.f);
	float const							missing = body && !fis_zero(m_grip_weight) ? reach(*body) : 0.f;
	float const							lean = leads && (missing > EPS_L) ? _min(missing*s_lean_factor,s_max_lean_speed) : -s_rise_speed;
	m_lean								= clampr(m_lean + lean*time_delta,0.f,s_max_lean);
	if (m_hold == eHoldPistol)
		update_pistol					(*blend,time_delta);

	static xr_map<u16,u32> PROBE_times; u32 &PROBE_time = PROBE_times[object().ID()]; if (leads && (Device.dwTimeGlobal > PROBE_time + 1000)) { PROBE_time = Device.dwTimeGlobal; // PROBE
		Msg("PROBE_DRAG %s %s : speed %.2f, grip %.2f, the hand is %.3f m from the collar, lean %.0f, collar %.2f m from where it should be, body %.2f m in the floor, %.1f m to go",*object().cName(),*wounded.cName(),m_speed,m_grip_weight,missing,rad2deg(m_lean),body->collar().distance_to(collar),body->PROBE_depth(),object().Position().distance_to(plan.drag_cover() ? plan.drag_cover()->position() : object().Position())); } // PROBE
}

// how far the hand that is the farthest does not reach
float CStalkerCombatActionDragWounded::reach		(const CDraggedBody &body)
{
	static LPCSTR const					arms[] = { "bip01_l_upperarm", "bip01_r_upperarm" };

	IKinematics							*skeleton = smart_cast<IKinematics*>(object().Visual());
	float								result = 0.f;
	for (u32 hand = eHandLeft; hand < u32(m_hold == eHoldBoth ? eHandCount : eHandRight); ++hand) {
		Fvector							shoulder;
		object().XFORM().transform_tiny	(shoulder,skeleton->LL_GetTransform(skeleton->LL_BoneID(arms[hand])).c);
		result							= _max(result,object().animation().reach(EHand(hand),body.grip(EHand(hand),shoulder),m_grip_weight));
	}
	return								(result);
}

// the enemy is before him and he sees him
bool CStalkerCombatActionDragWounded::find_pistol_target	(Fvector &direction) const
{
	const CEntityAlive					*enemy = object().memory().enemy().selected();
	if (((m_state != eStateSwing) && (m_state != eStateDrag)) || !enemy || !enemy->g_Alive() || !object().memory().visual().visible_now(enemy))
		return							(false);

	IKinematics							*skeleton = smart_cast<IKinematics*>(object().Visual());
	Fvector								target, shoulder;
	enemy->Center						(target);
	Fmatrix().invert(object().XFORM()).transform_tiny	(target);
	shoulder							= skeleton->LL_GetTransform(skeleton->LL_BoneID("bip01_r_upperarm")).c;
	direction.sub						(target,shoulder).normalize_safe();

	float								yaw, pitch;
	direction.getHP						(yaw,pitch);
	return								((_abs(angle_normalize_signed(yaw)) <= s_max_pistol_yaw) && (_abs(pitch) <= s_max_pistol_pitch));
}

// the right hand turns with the barrel as it holds the pistol in the motion
void CStalkerCombatActionDragWounded::update_pistol	(const CBlend &blend, float time_delta)
{
	Fvector								direction;
	bool const							aims = find_pistol_target(direction);
	if (aims)
		m_aim_direction.lerp			(fis_zero(m_aim_weight) ? direction : m_aim_direction,direction,_min(s_pistol_speed*time_delta,1.f)).normalize_safe();
	m_aim_weight						= clampr(m_aim_weight + (aims ? time_delta : -time_delta)/s_pistol_time,0.f,1.f);
	if (fis_zero(m_aim_weight))
		return;

	IKinematics							*skeleton = smart_cast<IKinematics*>(object().Visual());
	int									left, right, finger;		// the weapon lies from the second one to the third one, see CWeapon::UpdateXForm
	object().g_WeaponBones				(left,right,finger);
	u16 const							shoulder = skeleton->LL_BoneID("bip01_r_upperarm"), hand = skeleton->LL_BoneID("bip01_r_hand");
	xr_vector<Fmatrix>					bones;
	motion_room::get_bones				(object(),blend.motionID,bones);

	Fmatrix								turn, place = bones[hand];
	turn.identity						();
	bone_turn::turn						(turn,Fvector().sub(bones[finger].c,bones[right].c),m_aim_direction,1.f);
	place.c.sub							(bones[shoulder].c);
	place.mulA_43						(turn);
	place.c.add							(skeleton->LL_GetTransform(shoulder).c);
	place.mulA_43						(object().XFORM());
	object().animation().reach			(eHandRight,place,m_aim_weight);
}

// a shot now and then, over the one whom he drags
void CStalkerCombatActionDragWounded::fire_pistol	()
{
	CInventoryItem						*item = object().inventory().ActiveItem();
	const CWeapon						*pistol = smart_cast<const CWeapon*>(item);
	if (!pistol)
		return;

	// he has no hand to reload it
	Fvector								direction;
	bool const							loaded = !!pistol->GetAmmoElapsed();
	bool const							fires = loaded && (m_aim_weight >= 1.f) && find_pistol_target(direction) && !object().can_kill_member();
	object().CObjectHandler::set_goal	(fires ? eObjectActionFire1 : (loaded ? eObjectActionAimReady1 : eObjectActionIdle),item,1,2,1200,2500);
}

// he bends as far as his arms do not reach
void CStalkerCombatActionDragWounded::callback_spine	(CBoneInstance *bone)
{
	bone_turn::rotate					(bone->mTransform,Fvector().set(1.f,0.f,0.f),static_cast<const CStalkerCombatActionDragWounded*>(bone->callback_param())->m_lean);
}
