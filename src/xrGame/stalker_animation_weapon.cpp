////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_weapon.cpp
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Stalker animation manager : the weapon is moved out of the clothes, whatever animation is played, and the hands go with it
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "inventory.h"
#include "weapon.h"
#include "object_handler_space.h"
#include "object_handler_planner.h"
#include "weapon_room.h"
#include "probe_cost.h" // PROBE
#include "../Include/xrRender/Kinematics.h"

using namespace StalkerSpace;

static float const	s_palm				= .8f;		// of the way from the wrist to the forefinger, what is in the fist is there
static float const	s_forend_depth		= .02f;		// of the weapon in the fist
static float const	s_max_grip			= .08f;		// the left hand does not hold the weapon if it is farther from it
static float const	s_min_lift			= .01f;
static float const	s_forend_distance	= .1f;		// from the right hand along the barrel, there is a magazine or a grip before it
static float const	s_elbow_hang		= .1f;		// the elbows stay where the animation has them

static float approach				(float value, float target, float speed)
{
	float const						step = speed*Device.fTimeDelta;
	return							(value + clampr(target - value,-step,step));
}

// from the back, from the belt or to them
static bool brings_weapon			(CAI_Stalker const& object, CWeapon const& weapon)
{
	if ((weapon.GetState() == CWeapon::eShowing) || (weapon.GetState() == CWeapon::eHiding))
		return						(true);

	switch (object.CObjectHandler::planner().current_action_state_id()) {
	case ObjectHandlerSpace::eWorldOperatorStrapping:
	case ObjectHandlerSpace::eWorldOperatorUnstrapping:
	case ObjectHandlerSpace::eWorldOperatorUnstrapping2Idle:
		return						(true);
	default:
		return						(false);
	}
}

// Whether the left hand is on the weapon, and how far it is to go up or down to the forend of this very one : the animation has been made for another
bool CStalkerAnimationManager::find_forend			(Fmatrix const& weapon, weapon_room::surface const& surface, float& lift) const
{
	static LPCSTR const				fingers[] = { "bip01_l_finger1", "bip01_r_finger1" };

	IKinematics						&kinematics = *smart_cast<IKinematics*>(m_visual);
	Fmatrix							to_weapon;
	to_weapon.invert				(weapon);
	Fvector							palms[eHandCount];
	for (u32 i = 0; i < eHandCount; ++i) {
		palms[i].lerp				(kinematics.LL_GetTransform(m_arms[i].m_bones[2]).c,kinematics.LL_GetTransform(kinematics.LL_BoneID(fingers[i])).c,s_palm);
		palms[i].sub				(m_arms[i].m_offset);
		to_weapon.transform_tiny	(palms[i]);
	}

	Fvector const					&palm = palms[eHandLeft];
	Fvector2						heights;
	if ((_abs(palm.x) > s_max_grip) || !surface.get_heights(palm.z,heights))
		return						(false);

	float const						depth = _min(.5f*(heights.y - heights.x),s_forend_depth);
	float const						way = clampr(palm.y,heights.x + depth,heights.y - depth) - palm.y;
	lift							= (_abs(way) > s_min_lift) && (palm.z > palms[eHandRight].z + s_forend_distance) ? way : 0.f;
	return							(_abs(way) < s_max_grip);
}

// So far the hand would be out of reach with this shift, metres. An animation may stretch an arm itself
float CStalkerAnimationManager::out_of_reach		(EHand hand, Fvector const& shift) const
{
	static float const				s_max_stretch = .98f;

	arm const						&arm = m_arms[hand];
	IKinematics						&kinematics = *smart_cast<IKinematics*>(m_visual);
	Fvector	const					&shoulder = kinematics.LL_GetTransform(arm.m_bones[0]).c;
	Fvector const					place = Fvector().sub(kinematics.LL_GetTransform(arm.m_bones[2]).c,arm.m_offset);
	float const						length = _max(s_max_stretch*(arm.m_offsets[0].magnitude() + arm.m_offsets[1].magnitude()),shoulder.distance_to(place));
	return							(_max(shoulder.distance_to(Fvector().add(place,shift)) - length,0.f));
}

// The hand goes with the weapon, by so much from where the animation has it in whatever bones are laid out : what it was moved by before does not count, and
// it never goes farther than the weapon may. Who wants the hand for a motion of his own has it till it has come back from there
void CStalkerAnimationManager::follow				(EHand hand, Fvector const& shift)
{
	arm								&arm = m_arms[hand];
	if (!arm.m_follows && !fis_zero(arm.weight()))
		return;

	arm.m_shift.mul					(shift,_min(weapon_room::s_max_shift/_max(shift.magnitude(),EPS_L),1.f));
	arm.m_weight					= 1.f;
	arm.m_hang						= s_elbow_hang;
	arm.m_follows					= true;
	arm.m_time						= Device.dwTimeGlobal;
	smart_cast<IKinematics*>(m_visual)->CalculateBones_Invalidate	();
}

// The motions have been made for one body and for a few weapons, his jacket is thicker and his weapon is longer. The weapon goes out of the clothes along the
// shortest way, the barrel looks where it did, and the hands follow it. So does the one on the back
void CStalkerAnimationManager::update_weapon_shift	()
{
	PROBE_COST("weapon shift"); // PROBE
	static float const				s_max_distance = 25.f;		// from the camera, farther nobody sees it
	static u32 const				s_unseen_frames = 3;
	static float const				s_leave_speed = .35f, s_return_speed = .12f, s_softness = 8.f;	// metres in a second, and the part of the rest of the way : it does not stop at once
	static float const				s_dead_zone = .01f;
	static float const				s_better = .03f;			// another way is worth it if it is so much less deep there
	static u32 const				s_search_interval = 100;
	static u32 const				s_hold_time = 1200;			// a step to the left and a step to the right, he needs it all this time if he has needed it once
	static float const				s_needed_part = .75f;		// it is needed if so much of it is not enough
	static float const				s_lift_speed = .25f, s_hold_speed = 5.f;	// of the left hand to the forend, and the part of it that joins the weapon in a second

	CWeapon* const					weapon = smart_cast<CWeapon*>(object().inventory().ActiveItem());
	bool const						seen = Device.dwFrame <= m_visual->getVisData().hom_frame + s_unseen_frames;
	bool const						far_away = Device.vCameraPosition.distance_to_sqr(object().Position()) > _sqr(s_max_distance);
	// the clothes have been measured on a man who stands, not on one who lies
	if (!seen || !weapon || object().wounded() || weapon->IsHidden() || (m_arms[eHandRight].m_bones[2] == BI_NONE) || (far_away && fis_zero(m_weapon_shift.magnitude()) && fis_zero(m_left_hold))) {
		m_weapon_shift.set			(0.f,0.f,0.f);
		m_weapon_target				= m_weapon_shift;
		m_weapon_depth				= m_forend_lift = m_left_hold = 0.f;
		return;
	}

	bool const						strapped = object().CObjectHandler::planner().m_storage.property(ObjectHandlerSpace::eWorldPropertyStrapped), changed = strapped != m_weapon_strapped;
	m_weapon_strapped				= strapped;
	if (changed) {
		m_weapon_target.set			(0.f,0.f,0.f);
		m_weapon_depth				= 0.f;
	}

	// The bones are those that have been drawn, the weapon and the hands are taken back in them to where the animation had them
	weapon->ForceUpdateXForm		();
	IKinematics						&kinematics = *smart_cast<IKinematics*>(m_visual);
	Fmatrix	const					&chest = kinematics.LL_GetTransform(kinematics.LL_BoneID("bip01_spine2"));
	Fmatrix							to_chest, world, place;
	to_chest.invert					(chest);
	world.invert					(object().XFORM());
	place.mul_43					(world,weapon->XFORM());

	Fvector							shift;
	chest.transform_dir				(shift,m_weapon_shift);
	place.c.sub						(strapped ? shift : m_arms[eHandRight].m_offset);

	weapon_room::surface const		&surface = weapon_room::get_surface(*weapon);
	float							lift = 0.f;
	bool const						both_hands = !strapped && !far_away && find_forend(place,surface,lift);
	bool const						whole_body = !!m_global.animation() || !m_script_animations.empty();
	if (both_hands)
		m_forend_lift				= fis_zero(m_left_hold) ? lift : approach(m_forend_lift,lift,s_lift_speed);
	m_left_hold						= approach(m_left_hold,both_hands ? 1.f : 0.f,s_hold_speed);
	if (fis_zero(m_left_hold))
		m_forend_lift				= 0.f;

	Fvector							target;
	chest.transform_dir				(target,m_weapon_target);
	if (far_away || (!strapped && (brings_weapon(object(),*weapon) || (whole_body && !both_hands))))
		target.set					(0.f,0.f,0.f);
	else {
		weapon_room::contact const	contact(object(),*weapon,place,strapped);
		float const					depth = _max(contact.depth(target),0.f);
		bool const					sinks = depth > m_weapon_depth + s_dead_zone;
		bool const					needed = sinks || (contact.depth(Fvector().mul(target,s_needed_part),0.f) > 0.f);
		if (needed)
			m_weapon_touch_time		= Device.dwTimeGlobal;

		// there may be no way out at all, he does not look for it in every frame
		bool const					again = needed ? !fis_zero(m_weapon_depth) : (Device.dwTimeGlobal > m_weapon_touch_time + s_hold_time);
		if (changed || (sinks && (Device.dwTimeGlobal > m_weapon_search_time + s_search_interval)) || (again && (Device.dwTimeGlobal > m_weapon_search_time + s_hold_time))) {
			Fvector const			way = contact.way_out(needed ? target : Fvector().set(0.f,0.f,0.f));
			float const				rest = _max(contact.depth(way),0.f);
			bool const				better = !needed || (rest < depth - s_better) || (fis_zero(rest) && !fis_zero(depth));
			m_weapon_depth			= better ? rest : depth;
			if (better)
				target				= way;
			m_weapon_search_time	= m_weapon_touch_time = Device.dwTimeGlobal;
		}
	}
	to_chest.transform_dir			(m_weapon_target,target);

	Fvector							way = Fvector().sub(m_weapon_target,m_weapon_shift);
	float const						rest = way.magnitude();
	float const						speed = m_weapon_target.square_magnitude() > m_weapon_shift.square_magnitude() ? s_leave_speed : s_return_speed;
	if ((rest < EPS_L) || changed)
		m_weapon_shift				= m_weapon_target;
	else
		m_weapon_shift.mad			(way,_min(_min(speed,s_softness*rest)*Device.fTimeDelta/rest,1.f));
	if (strapped)
		return;

	// the hands go with it so far as the arms let them
	chest.transform_dir				(shift,m_weapon_shift);
	float const						length = shift.magnitude();
	if (!fis_zero(length)) {
		shift.mul					(_max(1.f - out_of_reach(eHandRight,shift)/length,0.f));
		follow						(eHandRight,shift);
	}

	if (fis_zero(m_left_hold) || (fis_zero(length) && fis_zero(m_forend_lift)))
		return;

	Fvector							left = Fvector().mul(shift,m_left_hold);
	left.mad						(place.j,m_left_hold*m_forend_lift);
	for (u32 i = 0; i < 3; ++i)
		left.mad					(place.k,-out_of_reach(eHandLeft,left));
	follow							(eHandLeft,left);
}

// of the one on the back, in the world
Fvector CStalkerAnimationManager::weapon_shift		() const
{
	IKinematics						&kinematics = *smart_cast<IKinematics*>(m_visual);
	Fvector							result;
	kinematics.LL_GetTransform(kinematics.LL_BoneID("bip01_spine2")).transform_dir	(result,m_weapon_shift);
	object().XFORM().transform_dir	(result);
	return							(result);
}
