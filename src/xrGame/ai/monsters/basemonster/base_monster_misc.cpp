////////////////////////////////////////////////////////////////////////////
//	Module 		: base_monster_misc.cpp
//	Created 	: 26.05.2003
//  Modified 	: 26.05.2003
//	Author		: Serge Zhem
//	Description : Miscellanious functions for all the biting monsters
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "base_monster.h"
#include "../../../entitycondition.h"
#include "../../../ai_space.h"
#include "../../../level_graph.h"
#include "../../../ai_object_location.h"
#include "../../../restricted_object.h"
#include "../control_path_builder.h"
#include "../../../loose_things.h"
#include "../../../monster_community.h"
#include "../../../thrown_things.h"
#include "../../../Hit.h"
#include "../../../PhysicsShell.h"
#include "../../../PHMovementControl.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../Level.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////
// Входные воздействия 
// Зрение, слух, вероятность победы, выгодность противника
void CBaseMonster::UpdateMemory()
{
	// Обновить память
	EnemyMemory.update			();
	SoundMemory.UpdateHearing	();	
	CorpseMemory.update			();
	HitMemory.update			();
	
	// обновить менеджеры врагов и трупов
	EnemyMan.update				();	
	CorpseMan.update			();

	if (!EnemyMan.get_enemy() || can_reach(*EnemyMan.get_enemy()))	m_time_enemy_accessible = time();
		
	// remove hit info from objects that are corpses
	

	hear_dangerous_sound = hear_interesting_sound = false;
	SoundElem se;
	
	if (SoundMemory.IsRememberSound()) {
		SoundMemory.GetSound(se,hear_dangerous_sound);
		hear_interesting_sound = !hear_dangerous_sound;
	}

	// Setup is own additional flags
	m_bDamaged		= ((conditions().GetHealth() < db().m_fDamagedThreshold) ? true : false);
	
	m_bAggressive	=	hear_dangerous_sound || (EnemyMan.get_enemies_count() > 0) || 
						HitMemory.is_hit();

}

// no path leads to one who has climbed on something, only teeth or a leap may get him there
bool CBaseMonster::can_reach(const CEntityAlive &enemy)
{
	static const float			max_distance = 1.2f;

	const Fvector				&position = enemy.Position();
	const u32					vertex_id = enemy.ai_location().level_vertex_id();
	if (ai().level_graph().valid_vertex_id(vertex_id) &&
		(ai().level_graph().vertex_position(vertex_id).distance_to_xz(position) < max_distance) &&
		(position.y - ai().level_graph().vertex_plane_y(vertex_id, position.x, position.z) < reach_height(eReachLeap)) &&
		movement().restrictions().accessible(position))
		return					(true);

	const bool					bites = !MeleeChecker.should_stop_melee(&enemy) && (position.y - Position().y < reach_height(eReachBite));
	return						(bites || can_use_agressive_jump(&enemy));
}

// he does not give up at once
bool CBaseMonster::enemy_accessible()
{
	static const u32			memory_time = 3000;
	return						(m_time_enemy_accessible + memory_time > time());
}



static const float	s_max_push_mass			= 80.f;
static const float	s_min_push_radius		= .1f, s_max_push_radius = 1.2f;	// of the thing

// It runs at its enemy and does not go round what weighs less than it can move : a crate, a barrel, a chair flies before it, at him if he is there
void CBaseMonster::push_things()
{
	static const u32		interval			= 100;
	static const float		min_speed			= 2.5f;		// its own, whoever walks goes round
	static const float		reach				= .5f;

	if (!pushes_things() || !EnemyMan.get_enemy() || (Device.dwTimeGlobal < m_next_push_time))
		return;

	m_next_push_time							= Device.dwTimeGlobal + interval;
	Fvector					direction;
	character_physics_support()->movement()->GetCharacterVelocity	(direction);
	direction.y									= 0.f;
	if (direction.magnitude() < min_speed)
		return;

	if (CPhysicsShellHolder* board = find_board(direction.normalize(), reach))
		break_board								(*board, direction);
	else if (CPhysicsShellHolder* thing = find_thing_to_push(direction, reach))
		push_thing								(*thing, direction);
}

bool CBaseMonster::pushes_things() const
{
	return										!fis_zero(loose_things::get_push_speed(*monster_community->id()));
}

// right before its body, 0 if there is none or if it flies there already
CPhysicsShellHolder* CBaseMonster::find_thing_to_push(const Fvector& direction, float reach, float min_front_cos)
{
	static const float		min_push_speed		= 2.f;

	float const				max_distance		= character_physics_support()->movement()->FootRadius() + reach;
	xr_vector<CObject*>		objects;
	Level().ObjectSpace.GetNearest				(objects, Position(), Radius() + reach, this);
	for (CObject* object : objects) {
		CPhysicsShellHolder*	thing			= loose_things::get_thing(object, s_max_push_mass, s_min_push_radius, s_max_push_radius);
		if (!thing)
			continue;

		CPhysicsShell&		shell				= *thing->PPhysicsShell();
		Fvector				way, velocity;
		thing->Center							(way);
		way.sub									(Position()).y = 0.f;
		float				low, high;
		shell.get_Extensions					(direction, direction.dotproduct(Position()), low, high);
		shell.get_LinearVel						(velocity);
		float const			speed				= loose_things::get_push_speed(*monster_community->id(), shell.getMass());
		if ((low <= max_distance) && (way.normalize_safe().dotproduct(direction) >= min_front_cos) && (speed >= min_push_speed) && (velocity.dotproduct(direction) < speed/2.f))
			return								thing;
	}
	return										0;
}

CPhysicsShellHolder* CBaseMonster::find_board(const Fvector& direction, float reach)
{
	float const				max_distance		= character_physics_support()->movement()->FootRadius() + reach;
	xr_vector<CObject*>		objects;
	Level().ObjectSpace.GetNearest				(objects, Position(), Radius() + reach, this);
	for (CObject* object : objects) {
		CPhysicsShellHolder*	board			= loose_things::get_board(object);
		if (!board)
			continue;

		Fvector				center;
		float				low, high;
		board->Center							(center);
		board->PPhysicsShell()->get_Extensions	(direction, direction.dotproduct(Position()), low, high);
		if ((high >= 0.f) && (low <= max_distance) && (Position().distance_to_xz(center) <= board->Radius() + max_distance))
			return								board;
	}
	return										0;
}

void CBaseMonster::break_board(CPhysicsShellHolder& board, const Fvector& direction)
{
	static const float		power				= 3.f;		// the boards of the game bear one
	static const float		impulse				= 5.f;		// for each kilogram

	Fvector					blow				= direction;
	SHit					hit					(power, blow, this, 0, Fvector().set(0.f, 0.f, 0.f), impulse*board.PPhysicsShell()->getMass(), ALife::eHitTypeStrike, 0.f, false);
	hit.whoID									= ID();
	hit.weaponID								= ID();
	board.Hit									(&hit);
}

// It has nobody to fight and is bored. The nearest thing that it can move, on the same floor and with nothing between them
CPhysicsShellHolder* CBaseMonster::find_toy()
{
	static const float		radius				= 9.f;
	static const float		max_height			= .8f;
	static const float		min_push_speed		= 4.f;		// of its whole strength, it plays with less

	if (Random.randF() > READ_IF_EXISTS(pSettings, r_float, "loose_things_play", *monster_community->id(), 0.f))
		return									0;

	CPhysicsShellHolder*	result				= 0;
	float					nearest				= radius;
	xr_vector<CObject*>		objects;
	Level().ObjectSpace.GetNearest				(objects, Position(), radius, this);
	for (CObject* object : objects) {
		CPhysicsShellHolder*	thing			= loose_things::get_thing(object, s_max_push_mass, s_min_push_radius, s_max_push_radius);
		float const			distance			= thing ? Position().distance_to_xz(thing->Position()) : flt_max;
		if ((distance >= nearest) || (_abs(thing->Position().y - Position().y) > max_height) || loose_things::get_explosive(thing))
			continue;
		if (loose_things::get_push_speed(*monster_community->id(), thing->PPhysicsShell()->getMass()) < min_push_speed)
			continue;
		if (!ai().level_graph().valid_vertex_id(ai().level_graph().check_position_in_direction(ai_location().level_vertex_id(), Position(), thing->Position())))
			continue;

		nearest									= distance;
		result									= thing;
	}
	return										result;
}

void CBaseMonster::play_with(CPhysicsShellHolder& toy)
{
	static const float		strength			= .45f;		// a part of what it does in a fight
	static const float		min_speed			= 1.8f, max_speed = 5.f;
	static const float		max_side			= .6f;
	static const float		lift				= .35f;
	static const float		spin				= 4.f;

	float const				speed				= clampr(strength*loose_things::get_push_speed(*monster_community->id(), toy.PPhysicsShell()->getMass()), min_speed, max_speed);
	Fvector					push;
	push.sub									(toy.Position(), Position()).y = 0.f;
	push.normalize_safe							();
	push.mad									(Fvector().set(push.z, 0.f, -push.x), Random.randF(-max_side, max_side)).normalize().mul(speed);
	push.y										= lift*speed;
	toy.PPhysicsShell()->Enable					();
	toy.PPhysicsShell()->set_LinearVel			(push);
	toy.PPhysicsShell()->set_AngularVel			(Fvector().random_dir().mul(spin));
}

void CBaseMonster::push_thing(CPhysicsShellHolder& thing, const Fvector& direction)
{
	static const float		min_aim_cos			= .6f;		// the enemy is nearly where it runs
	static const float		max_aim_distance	= 15.f;
	static const float		min_lift			= .15f, max_lift = .5f;	// of the speed

	float const				speed				= loose_things::get_push_speed(*monster_community->id(), thing.PPhysicsShell()->getMass());
	Fvector					push				= direction;
	float					lift				= min_lift*speed;
	if (const CEntityAlive* enemy = EnemyMan.get_enemy()) {
		Fvector				center, way;
		thing.Center							(center);
		way.sub									(enemy->Position(), center).y = 0.f;
		float const			distance			= way.magnitude();
		if ((distance < max_aim_distance) && (way.normalize_safe().dotproduct(direction) > min_aim_cos)) {
			push								= way;
			lift								= clampr(thing.EffectiveGravity()*distance/speed/2.f, min_lift*speed, max_lift*speed);
		}
	}
	push.mul									(speed).y += lift;
	Level().thrown_things().Throw				(thing, push, *this);
}
