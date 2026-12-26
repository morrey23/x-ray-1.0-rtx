#pragma once

#include "../../../../Include/xrRender/Kinematics.h"
#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../level.h"
#include "../../../actor.h"
#include "../../../ai/stalker/ai_stalker.h"
#include "../../../stalker_movement_manager.h"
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
#define ABDUCT_FELLOWS_SLACK		0.6f		// the one whom he has chosen may come so much nearer to them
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
#define ABDUCT_RETRY_DELAY			8000		// when he has not come to the man
#define ABDUCT_APPROACH_TIME		15000
#define ABDUCT_APPROACH_HEALTH_LOSS	0.25f		// they fire at the noise that he makes, a few bullets do not stop him
#define ABDUCT_LEAD_TIME			0.4f		// he runs to where the man will be
#define ABDUCT_SEIZE_DIST			2.f
#define ABDUCT_SEIZE_ANGLE			PI_DIV_2
#define ABDUCT_LOSE_DIST			3.5f
#define ABDUCT_BLOW_TIME			250			// in the motion that holds the man
#define ABDUCT_OBEY_TIME			600			// after it, for the one who thinks slowly
#define ABDUCT_HEALTH_LOSS			0.1f		// he lets the man go
#define ABDUCT_TAKE_TIME			2500
#define ABDUCT_LEAP_COUNT			2
#define ABDUCT_CARRY_TIME			8000
#define ABDUCT_DRAG_DIST			15.f		// straight on
#define ABDUCT_DRAG_WIDTH			0.8f		// to both sides of the way, the body needs it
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
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::initialize()
{
	inherited::initialize				();

	const CAI_Stalker	*man = find_victim();
	m_victim			= man ? man->ID() : u16(-1);
	m_leap_count		= 0;
	m_target_vertex		= u32(-1);
	m_health			= object->conditions().GetHealth();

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
	m_time_search						= _max(m_time_search, time() + ABDUCT_RETRY_DELAY);
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::check_start_conditions()
{
	if (!object->can_abduct() || !object->WantVampire() || object->berserk_always)	return false;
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
	LPCSTR	hindrance = get_victim_hindrance(man);
	if (hindrance) {
		CAI_Stalker						*other = find_victim();
		Msg("PROBE_ABDUCT %s loses %s : %s, goes for %s", *object->cName(), man ? *man->cName() : "-", hindrance, other ? *other->cName() : "nobody"); // PROBE
		if (other) {
			man							= other;
			m_victim					= other->ID();
			hindrance					= 0;
		}
	}

	if (!hindrance && is_hurt(ABDUCT_APPROACH_HEALTH_LOSS))
		hindrance						= "hurt";
	if (!hindrance && (time() > m_time_action + ABDUCT_APPROACH_TIME))
		hindrance						= "it lasts too long";

	if (hindrance) {
		if (man) Msg("PROBE_ABDUCT %s could not come to %s : %s, %.1f m after %.1f s, on a path %d, light %.2f, health %.2f of %.2f", *object->cName(), *man->cName(), hindrance, man->Position().distance_to(object->Position()), float(time() - m_time_action)/1000.f, object->control().path_builder().is_moving_on_path(), smart_cover::luminocity(man->Position(), man), object->conditions().GetHealth(), m_health); // PROBE
		complete						(hindrance);
		return;
	}

	if (!can_seize(*man)) {
		run_to							(*man);
		return;
	}

	m_place								= man->Position();
	m_health							= object->conditions().GetHealth();
	m_time_search						= time() + object->m_vampire_min_delay;

	object->stop_invisible_predator		();
	object->com_man().ta_activate		(object->anim_triple_abduct);
	object->sound().play				(CAI_Bloodsucker::eVampireGrasp);
	select_action						(eActionSeize);
	hold								(*man, ABDUCT_MOTION_SEIZE);
	Msg("PROBE_ABDUCT %s seizes %s, %.1f m, his speed %.1f, afraid %d", *object->cName(), *man->cName(), man->Position().distance_to(object->Position()), man->movement().speed(), man->afraid_of_monster()); // PROBE
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_seize(CAI_Stalker *man)
{
	if (LPCSTR hindrance = get_hold_hindrance(man)) {
		break_off						(hindrance);
		return;
	}

	const bool	obeys = hold(*man, ABDUCT_MOTION_SEIZE);
	const float	time_prepare = object->control().animation().motion_time(object->anim_triple_abduct.pool[0], object->Visual());
	const u32	blow_time = m_time_action + u32(1000.f*time_prepare) + ABDUCT_BLOW_TIME;
	if (time() < blow_time)
		return;

	if (!obeys) {
		if (time() > blow_time + ABDUCT_OBEY_TIME)
			break_off					("something else leads the man");
		return;
	}

	object->HitEntity					(man, ABDUCT_HIT, 0.f, Fvector().set(0.f, 0.f, 1.f));
	alarm_fellows						(*man);
	select_action						(eActionHold);
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::execute_hold(CAI_Stalker *man)
{
	if (LPCSTR hindrance = get_hold_hindrance(man)) {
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
	const bool	hurt = is_hurt(ABDUCT_HEALTH_LOSS);
	if (!man || hurt || (time() > m_time_action + ABDUCT_TAKE_TIME)) {
		break_off						(!man ? "the body has vanished" : (hurt ? "hurt" : "could not take the body"));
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
	const bool							hurt = is_hurt(ABDUCT_HEALTH_LOSS);
	if (!man || !movement->PHCapture() || !movement->PHCapture()->Captured() || hurt) {
		break_off						(hurt ? "hurt" : "something has torn the body away");
		return;
	}

	if (object->com_man().jump_is_active() || leap(*man))
		return;

	if (time() > m_time_action + ABDUCT_CARRY_TIME) {
		complete						("carried off");
		return;
	}

	drag								(*man);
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
		if (!man || get_victim_hindrance(man))	continue;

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
LPCSTR CStateBloodsuckerAbductAbstract::get_victim_hindrance(CAI_Stalker *man) const
{
	if (!man || man->getDestroy() || !man->g_Alive() || man->wounded())					return "the man is dead or has fallen";
	if (man->invulnerable() || man->IsTalking() || (man->story_id() != INVALID_STORY_ID))	return "nobody may touch him";
	if (man->spawn_ini() && man->spawn_ini()->section_exist("logic"))					return "nobody may touch him";
	if (man->seized())																	return "somebody holds him";

	if (man->Position().distance_to(object->Position()) > ABDUCT_VICTIM_DIST)			return "too far";
	if (!object->control().path_builder().accessible(man->ai_location().level_vertex_id()))	return "no way to him";
	if (man->memory().visual().visible_right_now(object))								return "he sees the beast";

	return (get_fellows_hindrance(*man));
}

// the darker it is, the bolder he is
TEMPLATE_SPECIALIZATION
LPCSTR CStateBloodsuckerAbductAbstract::get_fellows_hindrance(CAI_Stalker &man) const
{
	xr_vector<CEntityAlive*>			fellows;
	get_fellows							(man, ABDUCT_FELLOWS_DIST, fellows);
	if (fellows.empty())				return 0;

	const float	slack = man.ID() == m_victim ? ABDUCT_FELLOWS_SLACK : 1.f;
	const float	dark = 1.f - _min(smart_cover::luminocity(man.Position(), &man)/ABDUCT_DARK, 1.f);
	if (slack*float(fellows.size()) > ABDUCT_FELLOWS_COUNT + dark*(ABDUCT_FELLOWS_COUNT_DARK - ABDUCT_FELLOWS_COUNT))	return "too many people round him for this light";

	const float	nearest = slack*(ABDUCT_NEAREST_DIST + dark*(ABDUCT_NEAREST_DIST_DARK - ABDUCT_NEAREST_DIST));
	for (const CEntityAlive *fellow : fellows)
		if (fellow->Position().distance_to(man.Position()) < nearest)					return "his people are too near for this light";

	return 0;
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

	// he turns the rest of it while he rises
	if (!object->control().direction().is_face_target(&man, ABDUCT_SEIZE_ANGLE))		return false;

	// he jumps over something
	if (!man.character_physics_support()->movement()->CharacterExist())					return false;

	Fvector	from, to;
	object->Center						(from);
	man.Center							(to);
	Fvector								direction = Fvector().sub(to, from);
	const float	distance = direction.magnitude();
	if ((distance > EPS_L) && Level().ObjectSpace.RayTest(from, direction.div(distance), distance, collide::rqtStatic, NULL, object))	return false;

	// without the animation he would just hold the man
	return (object->control().check_start_conditions(ControlCom::eControlTripleAnimation));
}

// wherever he goes
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::run_to(CAI_Stalker &man)
{
	// he has run past him, a turn on the way back would be too wide
	if ((object->Position().distance_to(man.Position()) <= ABDUCT_SEIZE_DIST) && !object->control().direction().is_face_target(&man, ABDUCT_SEIZE_ANGLE)) {
		object->set_action				(ACT_STAND_IDLE);
		object->dir().face_target		(&man);
		return;
	}

	static const float					max_lead = 4.f;		// his path may be an old one

	const CLevelGraph					&graph = ai().level_graph();
	Fvector								position = man.predict_position(ABDUCT_LEAD_TIME);
	u32									vertex = position.distance_to(man.Position()) < max_lead ? graph.check_position_in_direction(man.ai_location().level_vertex_id(), man.Position(), position) : u32(-1);
	if (!graph.valid_vertex_id(vertex) || !object->control().path_builder().accessible(vertex)) {
		position						= man.Position();
		vertex							= man.ai_location().level_vertex_id();
	}

	object->set_action					(ACT_RUN);
	object->anim().accel_activate		(eAT_Aggressive);
	object->anim().accel_set_braking	(false);
	object->path().set_target_point		(position, vertex);
	object->path().set_rebuild_time		(200);
	object->path().set_use_covers		(false);
	object->path().set_distance_to_end	(0.1f);
	object->path().set_use_dest_orient	(false);
}

// false : the man does not do what he should
TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::hold(CAI_Stalker &man, LPCSTR motion)
{
	object->set_action					(ACT_STAND_IDLE);
	object->dir().face_target			(&man);
	object->hold						(man.Position());

	return (man.seize(object->Position(), motion));
}

TEMPLATE_SPECIALIZATION
LPCSTR CStateBloodsuckerAbductAbstract::get_hold_hindrance(CAI_Stalker *man) const
{
	if (!man || !man->g_Alive() || man->wounded())										return "the man is dead or has fallen";
	if (is_hurt(ABDUCT_HEALTH_LOSS))													return "hurt";
	if (man->Position().distance_to(object->Position()) > ABDUCT_LOSE_DIST)				return "the man is too far";
	if (!object->com_man().ta_is_active(object->anim_triple_abduct))					return "no animation";

	return 0;
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::is_hurt(float health_loss) const
{
	return (object->critically_wounded() || (object->conditions().GetHealth() < m_health - health_loss));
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
	u32	vertex_id;
	if (!find_place(man, object->m_abduct_distance, &CStateBloodsuckerAbductAbstract::can_leap_to, position, vertex_id))
		return false;

	object->com_man().script_jump		(position, -1.f);
	Msg("PROBE_ABDUCT %s leaps with %s from %.1f %.1f %.1f to %.1f %.1f %.1f, %d", *object->cName(), *man.cName(), VPUSH(object->Position()), VPUSH(position), object->com_man().jump_is_active()); // PROBE
	return true;
}

// along open straight ways, at a corner the body would be caught
TEMPLATE_SPECIALIZATION
void CStateBloodsuckerAbductAbstract::drag(CAI_Stalker &man)
{
	static const float					arrive_distance = 1.5f;

	if ((m_target_vertex == u32(-1)) || (m_target.distance_to(object->Position()) < arrive_distance))
		if (!find_place(man, ABDUCT_DRAG_DIST, &CStateBloodsuckerAbductAbstract::can_drag_to, m_target, m_target_vertex))
			m_target_vertex				= u32(-1);

	if (m_target_vertex == u32(-1))
		run_away						();
	else {
		object->set_action				(ACT_RUN);
		object->path().set_target_point	(m_target, m_target_vertex);
		object->path().set_rebuild_time	(1000);
		object->path().set_use_covers	(false);
		object->path().set_distance_to_end	(0.5f);
		object->path().set_use_dest_orient	(false);
	}

	object->anim().accel_activate		(eAT_Calm);
	object->anim().accel_set_braking	(false);
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::can_leap_to(const Fvector &position) const
{
	return (object->com_man().can_jump(position));
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::can_drag_to(const Fvector &position) const
{
	const CLevelGraph					&graph = ai().level_graph();
	const Fvector						start = object->Position();
	const u32							start_vertex = object->ai_location().level_vertex_id();

	Fvector	side;
	side.sub							(position, start);
	side.set							(side.z, 0.f, -side.x);
	side.normalize_safe					();

	static const float					offsets[] = { 0.f, -ABDUCT_DRAG_WIDTH, ABDUCT_DRAG_WIDTH };
	for (float offset : offsets) {
		const Fvector					to = Fvector().mad(position, side, offset);
		if (!graph.valid_vertex_position(to))	return false;

		// he may stand by a wall now
		Fvector							from = Fvector().mad(start, side, offset);
		u32								vertex = graph.check_position_in_direction(start_vertex, start, from);
		if (!graph.valid_vertex_id(vertex)) {
			from						= start;
			vertex						= start_vertex;
		}

		vertex							= graph.check_position_in_direction(vertex, from, to);
		if (!graph.valid_vertex_id(vertex) || !object->control().path_builder().accessible(vertex))	return false;
	}

	return true;
}

// far, dark and away from the people
TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerAbductAbstract::find_place(CAI_Stalker &man, float max_distance, check_place check, Fvector &position, u32 &vertex_id) const
{
	static const u32					directions = 12;
	static const float					parts[] = { 1.f, .75f, .5f };
	static const float					dark_value = 10.f;		// it is worth so many metres
	static const float					ahead_value = 6.f;		// he does not swing the body round

	xr_vector<CEntityAlive*>			fellows;
	get_fellows							(man, ABDUCT_ALARM_DIST, fellows);

	const CLevelGraph					&graph = ai().level_graph();
	const Fvector						start = object->Position();
	float								best_value = -flt_max;

	for (u32 i = 0; i < directions; ++i) {
		for (float part : parts) {
			Fvector						point = Fvector().mad(start, Fvector().setHP(PI_MUL_2*float(i)/float(directions), 0.f), part*max_distance);
			if (!graph.valid_vertex_position(point))	continue;

			const u32					vertex = graph.check_position_in_direction(object->ai_location().level_vertex_id(), start, point);
			if (!graph.valid_vertex_id(vertex))			continue;
			point.y						= graph.vertex_plane_y(vertex, point.x, point.z);

			float						distance = ABDUCT_ALARM_DIST;
			for (const CEntityAlive *fellow : fellows)
				distance				= _min(distance, fellow->Position().distance_to(point));

			float						value = distance + point.distance_to(m_place) - dark_value*smart_cover::luminocity(point, object);
			if (m_leap_count > 1)
				value					+= ahead_value*Fvector().sub(point, start).normalize_safe().dotproduct(object->Direction());

			if ((value > best_value) && (this->*check)(point)) {
				best_value				= value;
				position				= point;
				vertex_id				= vertex;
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
