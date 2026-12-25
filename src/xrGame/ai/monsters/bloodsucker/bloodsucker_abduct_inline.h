#pragma once

#include "../../../../Include/xrRender/Kinematics.h"
#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../level.h"
#include "../../../actor.h"
#include "../../../ai/stalker/ai_stalker.h"
#include "../../../memory_manager.h"
#include "../../../visual_memory_manager.h"
#include "../../../smart_cover.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../PHMovementControl.h"
#include "../../../PHCapture.h"
#include "../../../entitycondition.h"

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateBloodsuckerAbductAbstract CStateBloodsuckerAbduct<_Object>

// whom he takes
#define ABDUCT_VICTIM_DIST			40.f
#define ABDUCT_FELLOWS_DIST			15.f		// so far from the man people count
#define ABDUCT_FELLOWS_COUNT		2.f			// not more of them
#define ABDUCT_FELLOWS_COUNT_DARK	4.f
#define ABDUCT_NEAREST_DIST			6.f			// and none so near
#define ABDUCT_NEAREST_DIST_DARK	3.5f
#define ABDUCT_DARK					0.3f		// it is light with so much
// what becomes of him
#define ABDUCT_MOTION_SEIZE			"norm_critical_hit_torso_0"
#define ABDUCT_MOTION_HOLD			"wounded_monser_1"
#define ABDUCT_HIT					0.25f
#define ABDUCT_BONE					"bip01_neck"
#define ABDUCT_ALARM_DIST			30.f		// his people look round

// the beast
#define ABDUCT_SEARCH_DELAY			1000
#define ABDUCT_HIT_DELAY			5000		// nobody has hit him for so long
#define ABDUCT_HEALTH				0.5f
#define ABDUCT_APPROACH_TIME		15000
#define ABDUCT_SEIZE_DIST			1.5f
#define ABDUCT_LOSE_DIST			2.5f
#define ABDUCT_HOLD_DIST			1.f			// the motions are made for it
#define ABDUCT_HOLD_STEP			0.06f		// he corrects the distance
#define ABDUCT_BLOW_TIME			250			// in the motion that holds the man
#define ABDUCT_HEALTH_LOSS			0.1f		// he lets the man go
#define ABDUCT_TAKE_TIME			2500
#define ABDUCT_LEAP_COUNT			2
#define ABDUCT_CARRY_TIME			8000
#define ABDUCT_RETREAT_TIME			4000

TEMPLATE_SPECIALIZATION
CStateBloodsuckerAbductAbstract::CStateBloodsuckerAbduct(_Object *obj) : inherited(obj)
{
	m_action			= eActionCompleted;
	m_victim			= u16(-1);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::reinit()
{
	inherited::reinit	();

	m_time_search		= 0;
	m_time_last_abduct	= 0;
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::initialize()
{
	inherited::initialize				();

	const CAI_Stalker	*man = find_victim();
	m_victim			= man ? man->ID() : u16(-1);
	m_leap_count		= 0;

	object->start_invisible_predator	();
	object->path().prepare_builder		();
	select_action						(eActionApproach);

	if (man) Msg("PROBE_ABDUCT %s goes for %s, %.1f m, light %.2f", *object->cName(), *man->cName(), man->Position().distance_to(object->Position()), smart_cover::luminocity(man->Position(), const_cast<CAI_Stalker*>(man))); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute()
{
	CAI_Bloodsucker::m_time_abduct		= time();
	CAI_Stalker							*man = smart_cast<CAI_Stalker*>(Level().Objects.net_Find(m_victim));

	switch (m_action) {
		case eActionApproach:	execute_approach(man);	break;
		case eActionSeize:		execute_seize	(man);	break;
		case eActionHold:		execute_hold	(man);	break;
		case eActionTake:		execute_take	(man);	break;
		case eActionCarry:		execute_carry	();		break;
		case eActionRetreat:	execute_retreat	();		break;
		case eActionCompleted:	break;
	}
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::finalize()
{
	critical_finalize					();
}

// his death, a script and a level that is unloaded come here too
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::critical_finalize()
{
	inherited::critical_finalize		();
	if (m_action != eActionCompleted) complete("interrupted"); // PROBE

	if (object->com_man().ta_is_active(object->anim_triple_abduct))
		object->com_man().ta_deactivate	();

	// the hand belongs to the visual, it changes later
	object->character_physics_support()->movement()->PHReleaseObject();
	object->stop_invisible_predator		();

	m_action							= eActionCompleted;
	m_victim							= u16(-1);
	m_time_last_abduct					= time();
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::check_start_conditions()
{
	if (!object->can_abduct() || !object->WantVampire() || object->berserk_always)	return false;
	if (m_time_last_abduct + object->m_vampire_min_delay > time())					return false;
	if (object->HitMemory.get_last_hit_time() + ABDUCT_HIT_DELAY > time())			return false;
	if (object->conditions().GetHealth() < ABDUCT_HEALTH)							return false;

	// only one of them all at a time
	if (CAI_Bloodsucker::m_time_abduct + 2*ABDUCT_SEARCH_DELAY > time())			return false;

	if (m_time_search > time())														return false;
	m_time_search						= time() + ABDUCT_SEARCH_DELAY;

	return (find_victim() != 0);
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::check_completion()
{
	return (m_action == eActionCompleted);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::remove_links(CObject *O)
{
	inherited::remove_links				(O);

	// somebody else may get this ID
	if (O->ID() == m_victim)
		m_victim						= u16(-1);
}

//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_approach(CAI_Stalker *man)
{
	if (!man || !is_suitable(*man)) {
		complete						("the man is not alone any more");
		return;
	}

	if ((time() > m_time_action + ABDUCT_APPROACH_TIME) || (object->HitMemory.get_last_hit_time() > m_time_action)) {
		complete						("could not come to the man");
		return;
	}

	if (can_seize(*man)) {
		m_place							= man->Position();
		m_health						= object->conditions().GetHealth();

		object->stop_invisible_predator	();
		object->com_man().ta_activate	(object->anim_triple_abduct);
		object->sound().play			(CAI_Bloodsucker::eVampireGrasp);
		select_action					(eActionSeize);
		return;
	}

	object->set_action					(ACT_RUN);
	object->anim().accel_activate		(eAT_Aggressive);
	object->anim().accel_set_braking	(false);
	object->path().set_target_point		(man->Position(), man->ai_location().level_vertex_id());
	object->path().set_rebuild_time		(200);
	object->path().set_use_covers		(false);
	object->path().set_distance_to_end	(0.1f);
	object->path().set_use_dest_orient	(false);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_seize(CAI_Stalker *man)
{
	if (LPCSTR hindrance = get_hindrance(man)) {
		break_off						(hindrance);
		return;
	}

	const bool	obeys = hold(*man, ABDUCT_MOTION_SEIZE);
	const float	time_prepare = object->control().animation().motion_time(object->anim_triple_abduct.pool[0], object->Visual());
	if (time() < m_time_action + u32(1000.f*time_prepare) + ABDUCT_BLOW_TIME)
		return;

	if (!obeys) {
		break_off						("something else leads the man");
		return;
	}

	object->HitEntity					(man, ABDUCT_HIT, 0.f, Fvector().set(0.f, 0.f, 1.f));
	alarm_fellows						(*man);
	select_action						(eActionHold);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_hold(CAI_Stalker *man)
{
	if (LPCSTR hindrance = get_hindrance(man)) {
		break_off						(hindrance);
		return;
	}

	hold								(*man, ABDUCT_MOTION_HOLD);
	object->sound().play				(CAI_Bloodsucker::eVampireSucking);

	const float	time_hold = object->control().animation().motion_time(object->anim_triple_abduct.pool[1], object->Visual());
	if (time() > m_time_action + u32(1000.f*time_hold) - ABDUCT_BLOW_TIME)
		take							(*man);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_take(CAI_Stalker *man)
{
	if (!man || is_hurt() || (time() > m_time_action + ABDUCT_TAKE_TIME)) {
		break_off						(!man ? "the body has vanished" : (is_hurt() ? "hurt" : "could not take the body"));
		return;
	}

	object->set_action					(ACT_STAND_IDLE);
	object->dir().face_target			(man);

	CPHMovementControl					*movement = object->character_physics_support()->movement();
	if (movement->PHCapture() && movement->PHCapture()->Captured()) {
		leap							(*man);
		select_action					(eActionCarry);
		return;
	}

	// he is not dead yet or has just fallen
	if (!man->g_Alive())
		movement->PHCaptureObject		(man, smart_cast<IKinematics*>(man->Visual())->LL_BoneID(ABDUCT_BONE));
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_carry()
{
	CPHMovementControl					*movement = object->character_physics_support()->movement();
	CAI_Stalker							*man = smart_cast<CAI_Stalker*>(Level().Objects.net_Find(m_victim));
	if (!man || !movement->PHCapture() || !movement->PHCapture()->Captured() || is_hurt()) {
		break_off						(is_hurt() ? "hurt" : "something has torn the body away");
		return;
	}

	if (object->com_man().jump_is_active() || leap(*man))
		return;

	if (time() > m_time_action + ABDUCT_CARRY_TIME) {
		complete						("carried off");
		return;
	}

	run_away							();
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_retreat()
{
	run_away							();

	if (time() > m_time_action + ABDUCT_RETREAT_TIME)
		complete						("retreated");
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::select_action(EAction action)
{
	m_action							= action;
	m_time_action						= time();
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::complete(LPCSTR reason)
{
	Msg("PROBE_ABDUCT %s ends : %s, leaps %d, %.1f m from the place", *object->cName(), reason, m_leap_count, m_action > eActionApproach ? object->Position().distance_to(m_place) : 0.f); // PROBE
	select_action						(eActionCompleted);
}

// the man is free if he is alive
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::break_off(LPCSTR reason)
{
	Msg("PROBE_ABDUCT %s breaks off : %s, action %d, health %.2f of %.2f, leaps %d", *object->cName(), reason, m_action, object->conditions().GetHealth(), m_health, m_leap_count); // PROBE
	if (object->com_man().ta_is_active(object->anim_triple_abduct))
		object->com_man().ta_deactivate	();

	object->character_physics_support()->movement()->PHReleaseObject();
	object->start_invisible_predator	();
	object->path().prepare_builder		();
	select_action						(eActionRetreat);
}

//////////////////////////////////////////////////////////////////////////
// The man
//////////////////////////////////////////////////////////////////////////

// the nearest of those whom he knows, but if the actor is nearer he is for the vampire
TEMPLATE_SPECIALIZATION
CAI_Stalker *CStateBloodsuckerAbductAbstract::find_victim() const
{
	CAI_Stalker							*result = 0;
	float								best_distance = object->EnemyMan.get_enemy() == Actor() ? Actor()->Position().distance_to(object->Position()) : flt_max;

	const ENEMIES_MAP					&enemies = object->EnemyMemory.get_memory();
	for (ENEMIES_MAP::const_iterator it = enemies.begin(); it != enemies.end(); ++it) {
		CAI_Stalker						*man = smart_cast<CAI_Stalker*>(const_cast<CEntityAlive*>(it->first));
		if (!man || !is_suitable(*man))	continue;

		// he is on his guard
		if (!object->state_invisible && man->memory().visual().visible_right_now(object))	continue;

		const float						distance = man->Position().distance_to(object->Position());
		if (distance < best_distance) {
			best_distance				= distance;
			result						= man;
		}
	}

	return (result);
}

// neither the people of the story nor those whom a scheme of a level designer leads
TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::is_suitable(CAI_Stalker &man) const
{
	if (man.getDestroy() || !man.g_Alive() || man.wounded() || man.critically_wounded() || man.invulnerable() || man.seized() || man.IsTalking())	return false;
	if (man.story_id() != INVALID_STORY_ID)												return false;
	if (man.spawn_ini() && man.spawn_ini()->section_exist("logic"))						return false;

	if (man.Position().distance_to(object->Position()) > ABDUCT_VICTIM_DIST)			return false;
	if (!object->control().path_builder().accessible(man.ai_location().level_vertex_id()))	return false;

	return (is_alone(man));
}

// the darker it is, the bolder he is
TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::is_alone(CAI_Stalker &man) const
{
	xr_vector<CEntityAlive*>			fellows;
	get_fellows							(man, ABDUCT_FELLOWS_DIST, fellows);
	if (fellows.empty())				return true;

	const float	dark = 1.f - _min(smart_cover::luminocity(man.Position(), &man)/ABDUCT_DARK, 1.f);
	if (float(fellows.size()) > ABDUCT_FELLOWS_COUNT + dark*(ABDUCT_FELLOWS_COUNT_DARK - ABDUCT_FELLOWS_COUNT))	return false;

	const float	nearest = ABDUCT_NEAREST_DIST + dark*(ABDUCT_NEAREST_DIST_DARK - ABDUCT_NEAREST_DIST);
	for (const CEntityAlive *fellow : fellows)
		if (fellow->Position().distance_to(man.Position()) < nearest)					return false;

	return true;
}

// who would help him
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::get_fellows(CAI_Stalker &man, float radius, xr_vector<CEntityAlive*> &fellows) const
{
	xr_vector<CObject*>					nearest;
	Level().ObjectSpace.GetNearest		(nearest, man.Position(), radius, &man);

	for (CObject *O : nearest) {
		CEntityAlive					*fellow = smart_cast<CEntityAlive*>(O);
		if (!fellow || !fellow->g_Alive() || ((fellow != Actor()) && !smart_cast<CAI_Stalker*>(fellow)))	continue;
		if (!man.is_relation_enemy(fellow))
			fellows.push_back			(fellow);
	}
}

// they know at once who does it
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::alarm_fellows(CAI_Stalker &man) const
{
	xr_vector<CEntityAlive*>			fellows;
	get_fellows							(man, ABDUCT_ALARM_DIST, fellows);

	for (CEntityAlive *fellow : fellows) {
		CAI_Stalker						*stalker = smart_cast<CAI_Stalker*>(fellow);
		if (stalker && !stalker->wounded() && stalker->is_relation_enemy(object))
			stalker->memory().make_object_visible_somewhen(object);
	}
}

//////////////////////////////////////////////////////////////////////////
// The beast
//////////////////////////////////////////////////////////////////////////

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::can_seize(CAI_Stalker &man) const
{
	if (object->Position().distance_to(man.Position()) > ABDUCT_SEIZE_DIST)				return false;
	if (!object->control().direction().is_face_target(&man, PI_DIV_6))					return false;

	// without the animation he would just hold the man
	return (object->control().check_start_conditions(ControlCom::eControlTripleAnimation));
}

// false : the man does not do what he should
TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::hold(CAI_Stalker &man, LPCSTR motion)
{
	object->set_action					(ACT_STAND_IDLE);
	object->dir().face_target			(&man);

	Fvector	offset = Fvector().sub(man.Position(), object->Position());
	offset.y							= 0.f;
	const float	distance = offset.magnitude();
	if (distance > EPS_L)
		object->update_pos				(offset.mul(clampr(distance - ABDUCT_HOLD_DIST, -ABDUCT_HOLD_STEP, ABDUCT_HOLD_STEP)/distance));

	return (man.seize(object->Position(), motion));
}

TEMPLATE_SPECIALIZATION
LPCSTR CStateBloodsuckerAbductAbstract::get_hindrance(CAI_Stalker *man) const
{
	if (!man || !man->g_Alive() || man->wounded())										return "the man is dead or has fallen";
	if (is_hurt())																		return "hurt";
	if (man->Position().distance_to(object->Position()) > ABDUCT_LOSE_DIST)				return "the man is too far";
	if (!object->com_man().ta_is_active(object->anim_triple_abduct))					return "no animation";

	return 0;
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::is_hurt() const
{
	return (object->critically_wounded() || (object->conditions().GetHealth() < m_health - ABDUCT_HEALTH_LOSS));
}

// He becomes unseen before he takes the body : the hand that holds it belongs to the visual
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::take(CAI_Stalker &man)
{
	object->com_man().ta_deactivate		();
	object->start_invisible_predator	();
	object->SatisfyVampire				();

	man.KillEntity						(object->ID());
	select_action						(eActionTake);
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::leap(CAI_Stalker &man)
{
	if (m_leap_count >= ABDUCT_LEAP_COUNT)
		return false;
	++m_leap_count;

	Fvector	position;
	if (!find_landing(man, position))
		return false;

	object->com_man().script_jump		(position, -1.f);
	Msg("PROBE_ABDUCT %s leaps with %s from %.1f %.1f %.1f to %.1f %.1f %.1f, %d", *object->cName(), *man.cName(), VPUSH(object->Position()), VPUSH(position), object->com_man().jump_is_active()); // PROBE
	return true;
}

// far, dark and away from the people
TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::find_landing(CAI_Stalker &man, Fvector &position) const
{
	static const u32					directions = 12;
	static const float					parts[] = { 1.f, .75f, .5f };
	static const float					dark_value = 10.f;		// it is worth so many metres

	xr_vector<CEntityAlive*>			fellows;
	get_fellows							(man, ABDUCT_ALARM_DIST, fellows);

	const CLevelGraph					&graph = ai().level_graph();
	const Fvector						start = object->Position();
	float								best_value = -flt_max;

	for (u32 i = 0; i < directions; ++i) {
		for (float part : parts) {
			Fvector						point = Fvector().mad(start, Fvector().setHP(PI_MUL_2*float(i)/float(directions), 0.f), part*object->m_abduct_distance);
			if (!graph.valid_vertex_position(point))	continue;

			const u32					vertex = graph.check_position_in_direction(object->ai_location().level_vertex_id(), start, point);
			if (!graph.valid_vertex_id(vertex))			continue;
			point.y						= graph.vertex_plane_y(vertex, point.x, point.z);

			float						distance = ABDUCT_ALARM_DIST;
			for (const CEntityAlive *fellow : fellows)
				distance				= _min(distance, fellow->Position().distance_to(point));

			const float					value = distance + part*object->m_abduct_distance - dark_value*smart_cover::luminocity(point, object);
			if ((value > best_value) && object->com_man().can_jump(point)) {
				best_value				= value;
				position				= point;
			}
		}
	}

	return (best_value > -flt_max);
}

// to a cover away from the place
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::run_away()
{
	object->set_action					(ACT_RUN);
	object->path().set_retreat_from_point	(m_place);
	object->path().set_generic_parameters	();
	object->path().set_use_dest_orient	(false);
	object->anim().accel_activate		(eAT_Aggressive);
	object->anim().accel_set_braking	(false);
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateBloodsuckerAbductAbstract
