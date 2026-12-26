////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_cover.cpp
//	Created 	: 25.04.2006
//  Modified 	: 25.04.2006
//	Author		: Dmitriy Iassenev
//	Description : 
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "pch_script.h"
#include "ai_stalker.h"
#include "../../cover_point.h"
#include "../../cover_evaluators.h"
#include "../../inventory_item.h"
#include "../../inventory.h"
#include "../../ai_space.h"
#include "../../cover_manager.h"
#include "../../stalker_movement_restriction.h"
#include "../../level_graph.h"
#include "../../probe_cost.h" // PROBE
#include "../../stalker_movement_manager.h"
#include "../../stalker_animation_manager.h"
#include "../../detail_path_manager.h"
#include "../../memory_manager.h"
#include "../../visual_memory_manager.h"
#include "../../hit_memory_manager.h"
#include "../../enemy_manager.h"
#include "../../danger_manager.h"
#include "../../weapon.h"
#include "../../ai_debug.h"
#include "../../agent_member_manager.h"
#include "../../agent_enemy_manager.h"
#include "../../ai_object_location.h"
#include "../../stalker_planner.h"
#include "../../stalker_decision_space.h"
#include "../../script_game_object.h"
#include "../../stalker_combat_actions.h"
#include "../../graph_engine.h"
#include "../ai_monsters_misc.h"
#include "../../BoneProtections.h"
#include "../../CustomOutfit.h"
#include "../../agent_plan_manager.h"
#include "../../dragged_body.h"
#include "ai_stalker_space.h"
#include <numeric>

using namespace StalkerSpace;

extern const float MIN_SUITABLE_ENEMY_DISTANCE = 3.f;

#ifdef _DEBUG
static int g_advance_search_count		= 0;
static int g_near_cover_search_count	= 0;
static int g_far_cover_search_count		= 0;
#endif

void CAI_Stalker::subscribe_on_best_cover_changed	(const on_best_cover_changed_delegate &delegate)
{
	VERIFY								(m_cover_delegates.end() == std::find(m_cover_delegates.begin(),m_cover_delegates.end(),delegate));
	m_cover_delegates.push_back			(delegate);
}

void CAI_Stalker::unsubscribe_on_best_cover_changed	(const on_best_cover_changed_delegate &delegate)
{
	cover_delegates::iterator			I = std::find(m_cover_delegates.begin(),m_cover_delegates.end(),delegate);
	VERIFY								(I != m_cover_delegates.end());
	m_cover_delegates.erase				(I);
}

void CAI_Stalker::on_best_cover_changed				(const CCoverPoint *new_cover, const CCoverPoint *old_cover)
{
	m_shot_count						= 0;

	cover_delegates::const_iterator		I = m_cover_delegates.begin();
	cover_delegates::const_iterator		E = m_cover_delegates.end();
	for ( ; I != E; ++I)
		(*I)							(new_cover,old_cover);
}

void CAI_Stalker::compute_enemy_distances			(float &minimum_enemy_distance, float &maximum_enemy_distance)
{
	minimum_enemy_distance				= MIN_SUITABLE_ENEMY_DISTANCE;
	maximum_enemy_distance				= 170.f;

	if (outmatched()) {
		minimum_enemy_distance			= 30.f;
		return;
	}

	// a cover farther than the maximum is taken only if it is on the way to the enemy, nearer than the minimum - on the way from him
	SRange const						range = this->range();
	minimum_enemy_distance				= _max(range.m_min,MIN_SUITABLE_ENEMY_DISTANCE);
	maximum_enemy_distance				= _max(range.m_max,2.f*MIN_SUITABLE_ENEMY_DISTANCE);
}

const CCoverPoint *CAI_Stalker::find_best_cover		(const Fvector &position_to_cover_from)
{
	PROBE_COST("cover"); // PROBE
#ifdef _DEBUG
//	Msg									("* [%6d][%s] search for new cover performed",Device.dwTimeGlobal,*cName());
#endif
	if (const CCoverPoint *monster_cover = find_best_monster_cover(position_to_cover_from))
		return							(monster_cover);

	// the one who does not think of the eyes of his enemies takes what the level graph has, but before a near one he only steps aside
	if (!can_use_smart_covers() && !enemy_near())
		if (const CCoverPoint *level_cover = find_best_level_cover(position_to_cover_from))
			return						(level_cover);

	return								(find_best_smart_cover(position_to_cover_from));
}

const CCoverPoint *CAI_Stalker::find_best_level_cover	(const Fvector &position_to_cover_from)
{
	static const float					near_radius = 10.f;
	float const							far_radius = limps() ? 15.f : 30.f;
	static const float					min_gain = .3f;			// of the cover in the direction of the enemy, he does not turn to another one for less

	float								minimum_enemy_distance, maximum_enemy_distance;
	compute_enemy_distances				(minimum_enemy_distance,maximum_enemy_distance);

#ifdef _DEBUG
	++g_near_cover_search_count;
#endif
	// comrades are told only what he has chosen in the end
	CStalkerMovementRestrictor const	restrictor(this,true,false);
	m_ce_best->setup					(position_to_cover_from,minimum_enemy_distance,maximum_enemy_distance,minimum_enemy_distance);
	const CCoverPoint					*point = ai().cover_manager().best_cover(Position(),near_radius,*m_ce_best,restrictor);
	bool const							can_keep =
		m_best_cover && (m_best_cover->position().distance_to(Position()) < near_radius) &&
		movement().restrictions().accessible(m_best_cover->position()) && restrictor(m_best_cover);
	if (point && can_keep && (point != m_best_cover)) {
		float const						value = m_ce_best->best_value();
		if (best_cover_value(position_to_cover_from) < value + min_gain)
			point						= m_best_cover;
	}

	if (!point) {
#ifdef _DEBUG
		++g_far_cover_search_count;
#endif
		// a long run is worth a cover ten metres off, or half of what the weapon needs
		minimum_enemy_distance			= _min(_max(minimum_enemy_distance,10.f),.5f*maximum_enemy_distance);
		m_ce_best->setup				(position_to_cover_from,minimum_enemy_distance,maximum_enemy_distance,minimum_enemy_distance);
		point							= ai().cover_manager().best_cover(Position(),far_radius,*m_ce_best,restrictor);
	}

	CStalkerMovementRestrictor(this,true).finalize	(point);
	return								(point);
}

// a novice forgets about covers for a while, everyone at his own time
static float whim							(u16 id)
{
	static const u32					period = 15000;
	return								(CRandom(s32(u32(id)*73856093 ^ (Device.dwTimeGlobal/period)*19349663)).randF());
}

bool CAI_Stalker::thinks_of_covers					() const
{
	return								(whim(ID()) < rank_cover());
}

bool CAI_Stalker::thinks_of_jumps					() const
{
	static const float					novice_share = .4f;
	return								(whim(ID()) < novice_share + (1.f - novice_share)*rank_cover());
}

// it is a trick, nobody does it again and again
bool CAI_Stalker::can_roll							() const
{
	static const u32					min_interval = 8000, max_interval = 10000;

	u32 const							interval = min_interval + ID() % (max_interval - min_interval);
	if (limps() || machine_gunner() || (m_last_roll_time && (Device.dwTimeGlobal < m_last_roll_time + interval)))
		return							(false);

	CRandom								random(s32(u32(ID())*19349663 ^ (Device.dwTimeGlobal/min_interval)*83492791));
	return								(random.randF() < rank_roll());
}

// he strikes or runs before such a one, a beast too
static bool enemy_at_hand						(const CAI_Stalker &stalker)
{
	static const float					max_distance = 8.f;

	const CEntityAlive					*enemy = stalker.memory().enemy().selected();
	return								(enemy && stalker.memory().visual().visible_now(enemy) && (stalker.Position().distance_to_sqr(enemy->Position()) < _sqr(max_distance)));
}

// it is too late to go into a pose or to run to a cover when the enemy is here
bool CAI_Stalker::enemy_near						() const
{
	return								(enemy_at_hand(*this) && memory().enemy().selected()->human_being());
}

bool CAI_Stalker::can_use_smart_covers				() const
{
	if (!psAI_Flags.test(aiUseSmartCovers))
		return							(false);

	// to choose a place is the craft of a sniper and of a machine gunner, a novice too does not forget about it
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being() || (!thinks_of_covers() && !sniper() && !machine_gunner()))
		return							(false);

	if (enemy_near())
		return							(false);

	// there is no pose with a launcher or with some of the shotguns, but he looks for a place that hides him in the same way
	if (best_weapon() && ((best_weapon()->object().ef_weapon_type() == 12) || (best_weapon()->object().ef_weapon_type() == 9)))
		return							(true);

	// there are weapons without poses
	const CWeapon						*weapon = smart_cast<const CWeapon*>(best_weapon());
	xr_vector<smart_cover::description> const	&poses = smart_cover::storage::instance().descriptions();
	return								(std::any_of(poses.begin(),poses.end(),[weapon](smart_cover::description const &pose) { return pose.suits(weapon); }));
}

bool CAI_Stalker::can_use_monster_covers			(const Fvector &position_to_cover_from) const
{
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || enemy->human_being() || (!thinks_of_covers() && !afraid_of_monster()))
		return							(false);

	// a grenade is another matter
	MemorySpace::CMemoryInfo			mem_object = memory().memory(enemy);
	return								(mem_object.m_object && mem_object.m_object_params.m_position.similar(position_to_cover_from));
}

// where the enemies are as far as he knows, a wall is no help against monsters
static xr_vector<Fvector> get_enemy_positions		(const CAI_Stalker &stalker)
{
	xr_vector<Fvector>					result;
	for (const CEntityAlive *enemy : stalker.memory().enemy().objects()) {
		if (!enemy->human_being())
			continue;

		MemorySpace::CMemoryInfo		mem_object = stalker.memory().memory(enemy);
		if (mem_object.m_object)
			result.push_back			(mem_object.m_object_params.m_position);
	}
	return								(result);
}

// what the one who gives ground runs from, there is nothing for the others : no place is good for him if one of these is nearer to it than he is
xr_vector<Fvector> CAI_Stalker::flee_positions		() const
{
	xr_vector<Fvector>					result;
	if (grenade() || wounded() || retreating() || outmatched() || agent_manager().plan().withdraws(this) || (under_fire() && !agent_manager().plan().goes_round(this)))
		result							= get_enemy_positions(*this);
	if (grenade())
		result.push_back				(grenade_position());
	return								(result);
}

// a beast, as far as he knows
struct known_monster {
	Fvector								m_position;
	float								m_danger;	// for him, as so many men
};

static xr_vector<known_monster> get_monsters		(const CAI_Stalker &stalker)
{
	static const float					man_probability = .35f;	// of the victory of a man over a man

	xr_vector<known_monster>			result;
	for (const CEntityAlive *enemy : stalker.memory().enemy().objects()) {
		if (enemy->human_being())
			continue;

		MemorySpace::CMemoryInfo		mem_object = stalker.memory().memory(enemy);
		if (mem_object.m_object)
			result.push_back			({
				mem_object.m_object_params.m_position,
				READ_IF_EXISTS(pSettings,r_float,enemy->cNameSect(),"danger_factor",1.f)*stalker.agent_manager().enemy().evaluate(enemy,&stalker)/man_probability
			});
	}
	return								(result);
}

// those of his squad who hold their ground, and men of other groups whom the squad has seen and who fight the same enemies
xr_vector<const CAI_Stalker*> CAI_Stalker::comrades	() const
{
	auto								holds_ground = [](const CAI_Stalker &stalker) { return stalker.g_Alive() && !stalker.wounded() && !stalker.stunned() && !stalker.retreating(); };

	xr_vector<const CAI_Stalker*>		result;
	for (const CMemberOrder *order : agent_manager().member().members()) {
		const CAI_Stalker				&member = order->object();
		if ((&member != this) && holds_ground(member))
			result.push_back			(&member);
	}

	for (const MemorySpace::CVisibleObject &object : memory().visual().objects()) {
		const CAI_Stalker				*other = smart_cast<const CAI_Stalker*>(object.m_object);
		if (!other || (&other->agent_manager() == &agent_manager()) || !holds_ground(*other))
			continue;

		const CEntityAlive				*enemy = other->memory().enemy().selected();
		if (enemy && (enemy != this) && is_relation_enemy(enemy) && !is_relation_enemy(other))
			result.push_back			(other);
	}
	return								(result);
}

// where he goes, or stands : the cover that he has chosen may be somewhere else, and he may have none
CCoverPoint CAI_Stalker::target_cover				() const
{
	u32 const							vertex_id = movement().level_dest_vertex_id();
	if ((movement().target_movement_type() == eMovementTypeStand) || movement().path_completed() || !ai().level_graph().valid_vertex_id(vertex_id))
		return							(CCoverPoint(Position(),ai_location().level_vertex_id()));

	return								(CCoverPoint(ai().level_graph().vertex_position(vertex_id),vertex_id));
}

// the places that he sees around himself or a comrade, there may be no covers in a field
static xr_vector<CCoverPoint> get_covers_around		(const CCoverPoint &center, float distance)
{
	static const u32					direction_count = 16;

	CLevelGraph const					&graph = ai().level_graph();
	xr_vector<CCoverPoint>				result;
	for (u32 i = 0; i < direction_count; ++i) {
		Fvector const					direction = Fvector().setHP(PI_MUL_2*float(i)/float(direction_count),0.f);
		u32 const						vertex_id = graph.check_position_in_direction(center.level_vertex_id(),center.position(),Fvector().mad(center.position(),direction,distance));
		if (graph.valid_vertex_id(vertex_id))
			result.push_back			(CCoverPoint(graph.vertex_position(vertex_id),vertex_id));
	}
	return								(result);
}

// the nearest comrade who is farther from the enemy, but not on the other side of him
static const CAI_Stalker *get_retreat_comrade		(const CAI_Stalker &stalker, const Fvector &position_to_retreat_from)
{
	static const float					comrade_radius = 40.f;
	static const float					min_gain = 5.f;			// it makes no sense to run for less

	const CAI_Stalker					*result = 0;
	float								result_distance = comrade_radius;
	for (const CAI_Stalker *comrade : stalker.comrades()) {
		float const						distance = comrade->Position().distance_to(stalker.Position());
		float const						enemy_distance = comrade->Position().distance_to(position_to_retreat_from);
		if ((distance >= result_distance) || (distance >= enemy_distance) || (enemy_distance < stalker.Position().distance_to(position_to_retreat_from) + min_gain))
			continue;

		result							= comrade;
		result_distance					= distance;
	}
	return								(result);
}

// what is left of the whole : 1 at zero, 0 at the maximum and farther
static float fade									(float value, float max_value)
{
	return								(_max(1.f - value/max_value,0.f));
}

// comrades who fall near him, fresh wounds and too many enemies frighten him, comrades who hold their ground calm him down
float CAI_Stalker::fear_value						() const
{
	static const float					death_value = 2.f, death_radius = 30.f, death_time = 15.f;	// seconds
	static const float					wound_value = 2.f, wound_health = .5f, wound_time = 8.f;
	static const float					min_danger = 1.5f, danger_value = .5f, max_danger_value = .9f;	// strong enemies alone do not make him run, the first wound does
	static const float					comrade_radius = 30.f, comrade_value = .35f;
	static const float					suppression_value = .3f;

	// a beast is another matter, see choose_stance
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being())
		return							(0.f);

	float								result = suppression_value*suppression();

	for (const MemorySpace::CVisibleObject &object : memory().visual().objects()) {
		const CAI_Stalker				*corpse = smart_cast<const CAI_Stalker*>(object.m_object);
		if (!corpse || corpse->g_Alive() || !object.m_squad_mask.test(memory().visual().mask()) || is_relation_enemy(corpse))
			continue;

		// the time of the game is saved, a corpse of yesterday is not fresh after a load
		float const						time = float(s64(Level().GetGameTime() - corpse->GetGameDeathTime()))/(1000.f*Level().GetGameTimeFactor());
		result							+= death_value*fade(Position().distance_to(corpse->Position()),death_radius)*fade(time,death_time);
	}

	u32 const							last_hit_time = memory().hit().last_hit_time();
	if (last_hit_time)
		result							+= wound_value*fade(GetfHealth(),wound_health)*fade(float(Device.dwTimeGlobal - last_hit_time)/1000.f,wound_time);

	result								+= clampr(danger_value*(enemy_danger() - min_danger),0.f,max_danger_value);

	float								comrade_count = 0.f;	// the farther, the less he counts
	for (const CAI_Stalker *comrade : comrades())
		comrade_count					+= fade(Position().distance_to(comrade->Position()),comrade_radius);

	return								(result/(1.f + comrade_value*comrade_count));
}

static bool has_ammo								(const CAI_Stalker &stalker)
{
	const CWeapon						*weapon = smart_cast<const CWeapon*>(stalker.best_weapon());
	return								(weapon && (weapon->GetAmmoElapsed() || weapon->GetSuitableAmmoTotal()));
}

// Contrast is how far a novice and a master are from each other : both ends move away from the middle between them, 0 makes everybody equal.
// Positive numbers move by equal parts, so they stay positive
float CAI_Stalker::rank_value						(float novice, float experienced, float k)
{
	static const float					contrast = READ_IF_EXISTS(pSettings,r_float,"ranks_properties","contrast",1.f);

	if (!fsimilar(contrast,1.f)) {
		bool const						parts = (novice > 0.f) && (experienced > 0.f);
		float const						middle = parts ? _sqrt(novice*experienced) : .5f*(novice + experienced);
		auto							move = [&](float value) { return parts ? middle*powf(value/middle,contrast) : middle + (value - middle)*contrast; };
		novice							= move(novice);
		experienced						= move(experienced);
	}
	return								(novice + (experienced - novice)*k);
}

float CAI_Stalker::rank_strength					(u32 rank)
{
	static const float					novice = READ_IF_EXISTS(pSettings,r_float,"ranks_properties","strength_novice_k",1.f);
	static const float					experienced = READ_IF_EXISTS(pSettings,r_float,"ranks_properties","strength_experienced_k",1.f);
	return								(rank_value(novice,experienced,_min(float(rank)/900.f,1.f)));
}

float CAI_Stalker::torso_armor						() const
{
	return								(m_boneHitProtection ? m_boneHitProtection->getBoneArmor(smart_cast<IKinematics*>(Visual())->LL_BoneID("bip01_spine1")) : 0.f);
}

// what a man is worth in a fight, as so many men with rifles
static float fighting_strength						(float rank_strength, const CInventoryItem *item, float armor, float health)
{
	static const float					armor_value = .6f;	// of an exoskeleton

	float								weapon_value = .3f;	// there is nothing in his hands
	if (const CWeapon *weapon = smart_cast<const CWeapon*>(item))
		switch (weapon->ef_weapon_type()) {
			case 5	: weapon_value = .6f;	break;		// pistols
			case 9	:									// shotguns
			case 10	: weapon_value = 1.2f;	break;		// machine guns
			case 11	: weapon_value = .8f;	break;		// sniper rifles
			case 12	: weapon_value = .7f;	break;		// launchers
			default	: weapon_value = 1.f;
		}
	return								(rank_strength*weapon_value*(1.f + armor_value*_min(armor,1.f))*.5f*(1.f + health));
}

static float fighting_strength						(const CAI_Stalker &stalker)
{
	return								(fighting_strength(stalker.rank_strength(),has_ammo(stalker) ? stalker.best_weapon() : 0,stalker.torso_armor(),stalker.GetfHealth()));
}

// He sees how a man is dressed and armed and how he behaves, the farther, darker and smokier, the less; an unknown one is an ordinary man for him.
// A novice is mistaken both ways, about the same man always in the same way
static float judged_strength						(const CAI_Stalker &stalker, const CEntityAlive &enemy, float distance)
{
	static const float					view_distance = 120.f;
	static const u32					ordinary_rank = 300;
	static const float					max_mistake = .7f;	// of the one who does not think at all
	static const float					victim_value = .35f;	// he has killed one of them
	static const u32					max_victim_count = 3;

	const CInventoryOwner				*owner = smart_cast<const CInventoryOwner*>(&enemy);
	if (!owner)
		return							(CAI_Stalker::rank_strength(ordinary_rank));

	const CAI_Stalker					*other = smart_cast<const CAI_Stalker*>(&enemy);
	if (other && other->wounded())
		return							(0.f);

	CCustomOutfit						*outfit = owner->GetOutfit();
	float const							armor = other ? other->torso_armor() : (outfit ? outfit->GetBoneArmor(smart_cast<IKinematics*>(enemy.Visual())->LL_BoneID("bip01_spine1")) : 0.f);
	float const							strength = fighting_strength(CAI_Stalker::rank_strength(owner->Rank()),owner->inventory().ActiveItem(),armor,enemy.GetfHealth());
	float const							seen = fade(distance,view_distance)*clampr(stalker.memory().visual().object_visibility(&enemy),0.f,1.f);
	float const							victims = float(_min(stalker.agent_manager().enemy().victim_count(&enemy),max_victim_count));

	CRandom								random(s32(u32(stalker.ID())*73856093 ^ u32(enemy.ID())*19349663));
	float const							mistake = max_mistake*(1.f - stalker.rank_cover())*random.randFs(1.f);
	return								((seen*strength + (1.f - seen)*CAI_Stalker::rank_strength(ordinary_rank))*(1.f + mistake)*(1.f + victim_value*victims));
}

// all the enemies whom he knows of, men and beasts, against him and those who hold their ground beside him : 1 when they are as strong, 0 when there are none
float CAI_Stalker::calc_enemy_danger				() const
{
	// the farther, the less they count
	static const float					monster_radius = 35.f, man_radius = 200.f;
	static const float					monster_support_radius = 20.f, support_radius = 60.f;	// a rifle helps from afar, but a beast is quick

	float								danger = 0.f, strength = fighting_strength(*this);
	for (const known_monster &monster : get_monsters(*this))
		danger							+= monster.m_danger*fade(Position().distance_to(monster.m_position),monster_radius);

	for (const CEntityAlive *enemy : memory().enemy().objects()) {
		MemorySpace::CMemoryInfo		mem_object = memory().memory(enemy);
		if (!enemy->human_being() || !mem_object.m_object)
			continue;

		float const						distance = Position().distance_to(mem_object.m_object_params.m_position);
		danger							+= judged_strength(*this,*enemy,distance)*fade(distance,man_radius);
	}

	const CEntityAlive					*selected = memory().enemy().selected();
	float const							radius = selected && !selected->human_being() ? monster_support_radius : support_radius;
	for (const CAI_Stalker *comrade : comrades())
		strength						+= fighting_strength(*comrade)*fade(Position().distance_to(comrade->Position()),radius);
	return								(danger/strength);
}

// a pack of dogs is dangerous, but it is not such a one
static bool strong_monster							(const xr_vector<known_monster> &monsters)
{
	static const float					strong_danger = 1.5f;
	return								(std::any_of(monsters.begin(),monsters.end(),[](const known_monster &monster) { return monster.m_danger >= strong_danger; }));
}

static bool afraid_comrade_near						(const CAI_Stalker &stalker)
{
	static const float					max_distance = 15.f;

	const CAgentMemberManager::MEMBER_STORAGE	&members = stalker.agent_manager().member().members();
	return								(std::any_of(members.begin(),members.end(),[&](const CMemberOrder *order) {
		return							((&order->object() != &stalker) && order->object().afraid_of_monster() && (order->object().Position().distance_to_sqr(stalker.Position()) < _sqr(max_distance)));
	}));
}

EStance CAI_Stalker::choose_stance					() const
{
	static const float					calm_factor = .7f;		// of the danger that he thinks too great, when he does so already
	static const float					monster_danger = 1.f;
	static const float					man_danger = 2.5f, weak_danger = .4f;	// men fight those who are somewhat stronger too
	static const float					flee_danger = 1.6f, flee_distance = 6.f, safe_distance = 14.f;	// one who begins to run does not stop at once
	static const float					attack_rank_strength = 3.f;
	static const float					caught_distance = 3.f;

	// the fearless fight as they are, the story needs its people where they stand
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || fis_zero(rank_panic()))
		return							(eStanceHold);

	float const							danger = enemy_danger();
	if (enemy->human_being()) {
		if (danger >= (outmatched() ? calm_factor : 1.f)*agent_manager().plan().courage(this)*man_danger)
			return						(eStanceWithdraw);
		return							(danger < weak_danger ? eStanceAttack : eStanceHold);
	}

	xr_vector<known_monster> const		monsters = get_monsters(*this);
	if (danger >= (outmatched() ? calm_factor : 1.f)*monster_danger) {
		bool const						flees = m_stance == eStanceFlee;
		bool const						at_hand = std::any_of(monsters.begin(),monsters.end(),[&](const known_monster &monster) { return Position().distance_to(monster.m_position) < (flees ? safe_distance : flee_distance); });
		// one who cannot fire stays behind the others if there are any
		bool const						helpless = !has_ammo(*this) && comrades().empty();
		return							(helpless || (at_hand && (flees || (danger >= flee_danger))) ? eStanceFlee : eStanceWithdraw);
	}

	// it holds a comrade or has knocked him down. The one who has the frightened round him does not leave them
	const CAgentMemberManager::MEMBER_STORAGE	&members = agent_manager().member().members();
	bool const							caught = std::any_of(members.begin(),members.end(),[&](const CMemberOrder *order) {
		const CAI_Stalker				&comrade = order->object();
		return							((&comrade != this) && comrade.stunned() && std::any_of(monsters.begin(),monsters.end(),[&](const known_monster &monster) { return comrade.Position().distance_to(monster.m_position) < caught_distance; }));
	});
	return								(caught || ((rank_strength() >= attack_rank_strength) && strong_monster(monsters) && !afraid_comrade_near(*this)) ? eStanceAttack : eStanceHold);
}

void CAI_Stalker::update_stance						()
{
	bool const							was_outmatched = outmatched();
	EStance const						previous = m_stance;
	m_enemy_danger						= calc_enemy_danger();
	m_stance							= choose_stance();
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy)
		return;

	if (m_stance != previous) { static LPCSTR const names[] = {"holds","attacks","withdraws","flees"}; const CInventoryOwner *owner = smart_cast<const CInventoryOwner*>(enemy); float const distance = Position().distance_to(enemy->Position()); Msg("PROBE_DANGER %d (%s) rank %d worth %.2f with comrades %d against %s rank %d, judged %.2f, has killed %d : danger %.2f of %.2f, %s -> %s, avoids %d, %.1f m, sees %d",ID(),*CharacterInfo().Community().id(),Rank(),fighting_strength(*this),comrades().size(),*enemy->cNameSect(),owner ? owner->Rank() : 0,owner ? judged_strength(*this,*enemy,distance) : 0.f,agent_manager().enemy().victim_count(enemy),enemy_danger(),owner ? 2.5f*agent_manager().plan().courage(this) : 1.f,names[previous],names[m_stance],avoids_enemy(),distance,memory().visual().visible_now(enemy)); } // PROBE

	if (outmatched()) {
		if (was_outmatched)
			return;

		// whatever he was doing, now he looks for another place
		best_cover_invalidate			();
		if (enemy->human_being()) {
			// he does not give himself away before the fight has begun
			if (!avoids_enemy() && !comrades().empty())
				agent_manager().member().cry_info_phrase	(this,eStalkerSoundBackup);
			return;
		}

		if (strong_monster(get_monsters(*this))) {
			agent_manager().member().cry_info_phrase	(this,eStalkerSoundPanicMonster);
			frighten					(eFrightMonster);
		}
		return;
	}

	// he calls the frightened to himself
	if (!enemy->human_being() && fis_zero(rank_fright()) && afraid_comrade_near(*this))
		agent_manager().member().cry_noninfo_phrase	(this,eStalkerSoundNeedBackup);
}

// the stance of the one who does not fight any more says nothing
bool CAI_Stalker::outmatched						() const
{
	return								(memory().enemy().selected() && ((m_stance == eStanceWithdraw) || (m_stance == eStanceFlee)));
}

bool CAI_Stalker::afraid_of_monster					() const
{
	return								(outmatched() && !memory().enemy().selected()->human_being());
}

// they have been fired at not long ago, there is nothing to hide from any more
bool CAI_Stalker::provoked							() const
{
	static const u32					time = 60000;

	u32 const							last_time = _max(memory().hit().last_hit_time(),_max(m_suppression_time,last_member_death_time()));
	return								(last_time && (Device.dwTimeGlobal < last_time + time));
}

bool CAI_Stalker::avoids_enemy						() const
{
	static const float					near_distance = 15.f;	// and he is seen there

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!outmatched() || !enemy->human_being() || ((Position().distance_to_sqr(enemy->Position()) < _sqr(near_distance)) && enemies_see_me()))
		return							(false);

	const CAgentMemberManager::MEMBER_STORAGE	&members = agent_manager().member().members();
	return								(std::none_of(members.begin(),members.end(),[](const CMemberOrder *order) { return order->object().provoked(); }));
}

bool CAI_Stalker::panic								()
{
	if (afraid_of_monster() && (m_stance == eStanceFlee))
		return							(true);

	// the one who runs already comes to himself only when a third of the fear is left
	static const float					stop_value = .3f;

	// the one who hardly stands leaves the fight, but he does not come out of a cover before their eyes. The fearless stay if they have nothing to heal themselves with
	bool const							wants_to_heal = (m_healing != eHealingNone) && hardly_stands() && medicine();
	if ((!fis_zero(rank_panic()) || wants_to_heal) && hardly_stands() && (retreating() || !brain().affect_cover() || !enemies_see_me()))
		return							(true);

	if (!fis_zero(rank_panic()) && (fear_value()*rank_panic() >= (retreating() ? stop_value : 1.f)))
		return							(true);

	return								(!!dwfChooseAction(2000,panic_threshold(),0.f,0.f,0.f,g_Team(),g_Squad(),g_Group(),0,1,2,3,4,this,300.f));
}

bool CAI_Stalker::frighten							(StalkerSpace::EFright fright)
{
	struct SFright {
		float							m_value;
		u32								m_min_time;		// of cowering, then he gets up
		u32								m_max_time;
	};
	static const SFright				frights[] = { { 1.f, 900, 1800 }, { .7f, 800, 1500 }, { .5f, 800, 1300 }, { 1.f, 500, 1000 }, { 1.f, 600, 1400 } };	// of EFright
	static const u32					interval = 90000;	// it is funny when he does it all the time
	static const u32					hidden_factor = 3;	// it costs nothing to stay behind a wall, if there is no grenade there
	bool const							ducks = (fright == StalkerSpace::eFrightGrenade) && (grenade_mistake(grenade()) == StalkerSpace::eGrenadeMistakeDuck);	// till it goes off

	if (!g_Alive() || wounded() || retreating() || launches() || critically_wounded() || enemy_at_hand(*this))
		return							(false);

	// he strikes, jumps or throws a grenade
	bool const							hides = !!smart_cover_action();
	if (!hides && animation().global_selector())
		return							(false);

	const SFright						&style = frights[fright];
	if (!ducks && ((m_fright_end_time && (Device.dwTimeGlobal < m_fright_end_time + interval)) || (::Random.randF() >= rank_fright()*style.m_value)))
		return							(false);

	m_fright							= fright;
	m_fright_end_time					= Device.dwTimeGlobal + (ducks ? iFloor(1000.f*_max(grenade_time(),0.f)) : (hides && (fright != StalkerSpace::eFrightGrenade) ? hidden_factor : 1)*::Random.randI(style.m_min_time,style.m_max_time));
	static LPCSTR const names[] = {"a comrade is killed","a comrade is wounded","a burst from nowhere","a grenade","a beast"}; Msg("PROBE_FRIGHT %d (%s) rank %d nerves %.2f : %s, %s for %d ms",ID(),*CharacterInfo().Community().id(),Rank(),rank_fright(),names[fright],hides ? "stays hidden" : "cowers",m_fright_end_time - Device.dwTimeGlobal); // PROBE
	return								(true);
}

// an experienced man is near and knows what to do
void CAI_Stalker::calm_down							()
{
	if (frightened()) Msg("PROBE_FRIGHT %d is calmed down %d ms sooner",ID(),m_fright_end_time - Device.dwTimeGlobal); // PROBE
	m_fright_end_time					= _min(m_fright_end_time,Device.dwTimeGlobal);
}

bool CAI_Stalker::frightened						() const
{
	return								((Device.dwTimeGlobal < m_fright_end_time) && !enemy_at_hand(*this));
}

bool CAI_Stalker::should_cower						() const
{
	return								(frightened() && !smart_cover_action());
}

bool CAI_Stalker::retreating						() const
{
	// a jump on the way does not calm him down, but the one who jumps away from a grenade is not frightened
	u32 const							action_id = combat_action_id();
	return								(
		(action_id == StalkerDecisionSpace::eWorldOperatorRetreatFromEnemy) ||
		((action_id == StalkerDecisionSpace::eWorldOperatorJumpOver) && (movement().target_mental_state() == eMentalStatePanic) && !grenade())
	);
}

// the actor has a sniper on the screen long before he makes him out
bool CAI_Stalker::sees_me							(const CEntityAlive &enemy) const
{
	if ((&enemy == g_actor) && undiscovered())
		return							(false);

	return								(enemy.visual_memory() && enemy.visual_memory()->visible_now(this));
}

// any man of theirs will do, not only the one whom he fights with
bool CAI_Stalker::enemies_see_me					() const
{
	const CEntityAlive					*selected = memory().enemy().selected();
	return								(std::any_of(memory().enemy().objects().begin(),memory().enemy().objects().end(),[&](const CEntityAlive *enemy) {
		return							((enemy->human_being() || (enemy == selected)) && sees_me(*enemy));
	}));
}

bool CAI_Stalker::hit_lately						() const
{
	static const u32					hit_time = 3000;

	u32 const							last_hit_time = memory().hit().last_hit_time();
	return								(last_hit_time && (Device.dwTimeGlobal < last_hit_time + hit_time));
}

// an enemy who knows of him has a free line to him, whether he looks at him now or not
bool CAI_Stalker::exposed							() const
{
	static const float					max_distance = 50.f;
	static const u32					known_time = 10000;

	xr_vector<Fvector>					positions;
	for (const CEntityAlive *enemy : memory().enemy().objects()) {
		if (!enemy->human_being() || !enemy->visual_memory() || (Position().distance_to_sqr(enemy->Position()) > _sqr(max_distance)))
			continue;

		u32 const						last_time_seen = enemy->visual_memory()->visible_object_time_last_seen(this);
		if ((last_time_seen != u32(-1)) && (Device.dwTimeGlobal < last_time_seen + known_time))
			positions.push_back			(enemy->Position());
	}
	return								(!positions.empty() && smart_cover::blind_loophole(Position(),positions,const_cast<CAI_Stalker*>(this)).m_exposed_count);
}

// one bullet after another passes near him, he comes to himself when they stop
float CAI_Stalker::suppression						() const
{
	static const float					fade_time = 3000.f;		// of 1, of a man of the middle rank

	return								(_max(m_suppression - float(Device.dwTimeGlobal - m_suppression_time)/(rank_delay()*fade_time),0.f));
}

bool CAI_Stalker::suppressed						() const
{
	return								(suppression() >= 1.f);
}

void CAI_Stalker::on_bullet_near					(float power)
{
	static const float					power_value = .5f;		// a burst of a rifle at a man of the middle rank is not enough, two of them or a machine gun are
	static const float					max_value = 2.5f;

	bool const							was_suppressed = suppressed();
	m_suppression						= _min(suppression() + rank_suppression()*power_value*power,max_value);
	m_suppression_time					= Device.dwTimeGlobal;
	if (was_suppressed || !suppressed())
		return;

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !memory().visual().visible_now(enemy))
		frighten						(StalkerSpace::eFrightBullet);
	Msg("PROBE_SUPPRESSED %d (%s) rank %d goes down, bears %.2f, the last bullet %.2f, looked out %d",ID(),*CharacterInfo().Community().id(),Rank(),rank_suppression(),power,looked_out()); // PROBE
}

// he has just been hit, bullets pass near him, or the enemy is too near to miss
bool CAI_Stalker::under_fire						() const
{
	static const float					point_blank_distance = 10.f;

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being())
		return							(false);

	return								(suppressed() || hit_lately() || ((Position().distance_to_sqr(enemy->Position()) < _sqr(point_blank_distance)) && enemies_see_me()));
}

const CCoverPoint *CAI_Stalker::find_retreat_cover	(const Fvector &position_to_retreat_from)
{
	auto								find_cover = [&](const Fvector &position, float radius) {
		m_ce_far->setup					(position_to_retreat_from,0.f,300.f);
		return							(ai().cover_manager().best_cover(position,radius,*m_ce_far,CStalkerMovementRestrictor(this,true)));
	};

	const CAI_Stalker					*comrade = get_retreat_comrade(*this,position_to_retreat_from);
	const CCoverPoint					*result = comrade ? find_cover(comrade->Position(),10.f) : 0;
	// a wall does not matter when there is a beast behind him, a comrade does
	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!result && comrade && enemy && !enemy->human_being())
		result							= ai().cover_manager().cover_point(comrade->ai_location().level_vertex_id());
	if (!result)
		result							= find_cover(Position(),30.f);
	if (!result)
		result							= find_cover(Position(),50.f);
	return								(result);
}

// of the straight way to a place, as far as he knows where the enemies are
float CAI_Stalker::open_part							(const Fvector &position) const
{
	return								(smart_cover::open_part(Position(),position,get_enemy_positions(*this),const_cast<CAI_Stalker*>(this)));
}

// How well the enemy would see him there : 0 behind a wall, little in the dark or behind leaves, 1 in the light.
// The light costs several rays, a place behind a wall only one
float CAI_Stalker::visible_part						(const Fvector &position, const Fvector &enemy_position) const
{
	CAI_Stalker							*object = const_cast<CAI_Stalker*>(this);
	smart_cover::loophole				place;
	place.m_position					= position;
	if (!place.exposed(enemy_position,object))
		return							(0.f);

	return								(smart_cover::leaves_factor(place,enemy_position)*_min(smart_cover::luminocity(position,object)/memory().visual().current_state().m_full_luminocity,1.f));
}

static const float		s_drag_width = .45f;		// to both sides of the way, for two of them

// a stair is too steep for that, and nothing that is not on the map of the level may stand there
static bool is_free_way(const Fvector &start, u32 vertex_id, const Fvector &finish, CObject *object)
{
	static const float		step = .7f, max_slope = .45f;
	static const float		height = .5f;

	const CLevelGraph		&graph = ai().level_graph();
	Fvector const			way = Fvector().sub(finish, start);
	u32 const				count = iCeil(_sqrt(_sqr(way.x) + _sqr(way.z))/step);
	Fvector					position = start;
	position.y				= graph.vertex_plane_y(vertex_id, start.x, start.z);
	for (u32 i = 1; i <= count; ++i) {
		Fvector				next = Fvector().mad(start, way, float(i)/float(count));
		vertex_id			= graph.check_position_in_direction(vertex_id, position, next);
		if (!graph.valid_vertex_id(vertex_id))
			return			(false);

		next.y				= graph.vertex_plane_y(vertex_id, next.x, next.z);
		if (_abs(next.y - position.y) > max_slope*step)
			return			(false);
		position			= next;
	}

	Fvector const			side = Fvector().set(way.z, 0.f, -way.x).normalize_safe();
	for (float offset : { 0.f, -s_drag_width, s_drag_width }) {
		Fvector				from = Fvector().mad(start, side, offset), to = Fvector().mad(position, side, offset);
		from.y				+= height;
		to.y				+= height;
		float const			distance = from.distance_to(to);
		if (Level().ObjectSpace.RayTest(from, to.sub(from).normalize_safe(), distance, collide::rqtBoth, NULL, object))
			return			(false);
	}
	return					(true);
}

// The nearest place where both of them are out of sight, by a straight and level way. If there is none, where they are seen less or at least farther from the enemy.
// 0 : nothing is better than here, or he lies out of sight already
const CCoverPoint *CAI_Stalker::find_drag_cover(const CAI_Stalker &wounded) const
{
	static const float		min_distance = 3.f, max_distance = 15.f;
	static const float		turn_value = 4.f;			// to swing him round is worth so many metres
	static const float		body_length = 1.8f;			// he lies so far behind the one who drags him
	static const float		start_distance = 1.f;		// from him to the way that is free, the one who drags him is there
	static const float		finish_distance = .7f;		// from the end of it to the wall
	static const u32		max_count = 40;				// of the places that he thinks of, he does it once
	static const float		open_value = 20.f;			// to be seen there as well as in the open is worse by so many metres
	static const float		min_open_gain = .25f, min_distance_gain = 5.f;	// or it is not worth the trouble

	Fvector const			&start = wounded.Position();
	xr_vector<Fvector> const	enemy_positions = get_enemy_positions(*this);
	CObject					*object = const_cast<CAI_Stalker*>(this);
	float const				start_open = enemy_positions.empty() ? 0.f : smart_cover::open_part(start, start, enemy_positions, object);
	if (fis_zero(start_open))
		return				(0);

	auto					enemy_distance = [&](const Fvector &position) {
		float				nearest = flt_max;
		for (const Fvector &enemy : enemy_positions)
			nearest			= _min(nearest, position.distance_to(enemy));
		return				(nearest);
	};

	u32 const				vertex_id = wounded.ai_location().level_vertex_id();
	auto					accessible = [this](u32 id) { return movement().restrictions().accessible(id); };
	auto					nearer = [&](const Fvector &position) {
		return				(std::any_of(enemy_positions.begin(), enemy_positions.end(), [&](const Fvector &enemy) { return position.distance_to(enemy) < _min(start.distance_to(enemy), max_distance); }));
	};
	CStalkerMovementRestrictor const	restrictor(const_cast<CAI_Stalker*>(this), true, false);
	Fvector					collar, head_direction;
	wounded.find_collar(collar, head_direction);

	typedef std::pair<float,const CCoverPoint*>	CANDIDATE;
	xr_vector<CANDIDATE>	candidates;
	xr_vector<CCoverPoint*>	covers;
	ai().cover_manager().covers().nearest(start, max_distance, covers);
	for (const CCoverPoint *cover : covers) {
		Fvector				way = Fvector().sub(cover->position(), start);
		way.y				= 0.f;
		float const			distance = way.magnitude();
		if ((distance < min_distance) || nearer(cover->position()) || !restrictor(cover))
			continue;

		candidates.push_back(CANDIDATE(distance + turn_value*acosf(clampr(way.div(distance).dotproduct(head_direction), -1.f, 1.f))/PI, cover));
	}
	std::sort(candidates.begin(), candidates.end());

	u32						PROBE_blocked = 0, PROBE_open = 0; // PROBE
	const CCoverPoint		*result = 0;
	float					best_value = flt_max;
	for (u32 i = 0; (i < candidates.size()) && (i < max_count) && (candidates[i].first < best_value); ++i) {
		const CCoverPoint	*cover = candidates[i].second;
		Fvector const		direction = Fvector().sub(cover->position(), start).normalize_safe();
		Fvector const		way_start = Fvector().mad(start, direction, start_distance);
		Fvector const		way_finish = Fvector().mad(cover->position(), direction, -finish_distance);
		u32 const			way_vertex_id = ai().level_graph().check_position_in_direction(vertex_id, start, way_start);
		if (!ai().level_graph().valid_vertex_id(way_vertex_id) || !can_drag_body(way_start, way_vertex_id, way_finish, s_drag_width, accessible) || !is_free_way(way_start, way_vertex_id, way_finish, object)) {
			++PROBE_blocked; // PROBE
			continue;
		}

		float const			open = smart_cover::open_part(Fvector().mad(cover->position(), direction, -body_length), cover->position(), enemy_positions, object);
		if (!fis_zero(open)) ++PROBE_open; // PROBE
		if ((open > start_open - min_open_gain) && (enemy_distance(cover->position()) < enemy_distance(start) + min_distance_gain))
			continue;

		float const			value = candidates[i].first + open_value*open;
		if (value >= best_value)
			continue;

		result				= cover;
		best_value			= value;
	}
	Msg("PROBE_DRAG %s %s for %s : %d covers, %d fit, no way to %d, %d in sight, %.1f m", *cName(), result ? "has a place" : "finds no place", *wounded.cName(), covers.size(), candidates.size(), PROBE_blocked, PROBE_open, result ? result->position().distance_to(start) : 0.f); // PROBE
	return					(result);
}

// The next place on the way round the enemy, to where the direction from him leads : he goes from one hidden place to another.
// 0 : he is there, or there is nothing better than where he stands
const CCoverPoint *CAI_Stalker::find_detour_cover	(const Fvector &position_to_detour, const Fvector &direction)
{
	static const float					radius = 25.f, min_enemy_distance = 8.f;
	static const u32					max_count = 8;				// the search costs rays
	static const float					min_gain = 4.f;				// it makes no sense to run for less

	// a place is worth the metres that he has to run, and these are added to them
	static const float					left_value = 3.f;			// a metre that is still left to go round the enemy
	static const float					exposed_value = 15.f;		// an enemy sees him there
	static const float					danger_value = 30.f;		// a grenade or a corpse lies there, or he has been hit there
	static const float					open_value = 1.f;			// a metre under fire is worth two
	float const							light_value = stealth_style().m_light_value;	// a place in the light, or a way through it

	float const							enemy_distance = Position().distance_to(position_to_detour);
	auto								left_distance = [&](const Fvector &position) {
		Fvector							from_enemy = Fvector().sub(position,position_to_detour);
		from_enemy.y					= 0.f;
		return							(enemy_distance*acosf(clampr(from_enemy.normalize_safe().dotproduct(direction),-1.f,1.f)));
	};
	auto								past_enemy = [&](const Fvector &position) {
		Fvector const					way = Fvector().sub(position,Position());
		float const						progress = Fvector().sub(position_to_detour,Position()).dotproduct(way)/_max(way.square_magnitude(),EPS_L);
		return							(Fvector().mad(Position(),way,clampr(progress,0.f,1.f)).distance_to(position_to_detour) < _min(min_enemy_distance,.9f*enemy_distance));
	};

	const CCoverPoint					*result = 0;
	float								best_value = left_value*left_distance(Position()) - min_gain;
	if (best_value <= 0.f)
		return							(0);

	typedef std::pair<float,const CCoverPoint*>	CANDIDATE;
	xr_vector<CANDIDATE>				candidates;
	CStalkerMovementRestrictor const	restrictor(this,true);
	xr_vector<CCoverPoint*>				covers;
	ai().cover_manager().covers().nearest	(Position(),radius,covers);
	for (const CCoverPoint *cover : covers) {
		Fvector const					&position = cover->position();
		float const						value = position.distance_to(Position()) + left_value*left_distance(position) + danger_value*(1.f - agent_manager().location().danger(cover,this));
		if ((value < best_value) && (_abs(position.y - Position().y) <= 3.f) && !past_enemy(position) && movement().restrictions().accessible(position) && restrictor(cover))
			candidates.push_back		(CANDIDATE(value,cover));
	}
	std::sort							(candidates.begin(),candidates.end());
	if (candidates.size() > max_count)
		candidates.resize				(max_count);

	xr_vector<Fvector> const			enemy_positions = get_enemy_positions(*this);
	for (const CANDIDATE &candidate : candidates) {
		// rays can only add to the value
		if (candidate.first >= best_value)
			break;

		Fvector const					&position = candidate.second->position();
		float const						open_distance = position.distance_to(Position())*smart_cover::open_part(Position(),position,enemy_positions,this);
		float							value = candidate.first + open_value*open_distance + exposed_value*float(smart_cover::blind_loophole(position,enemy_positions,this).m_exposed_count) + restrictor.comrades_value(candidate.second);
		if (value < best_value)
			value						+= light_value*(visible_part(position,position_to_detour) + visible_part(Fvector().average(Position(),position),position_to_detour));
		if (value >= best_value)
			continue;

		result							= candidate.second;
		best_value						= value;
	}
	return								(result);
}

// The next few metres to the enemy whom he sees : straight on, but round a lit place if that is not much longer.
// Not farther from the enemy than the given distance, 0 : there is no such place
const CCoverPoint *CAI_Stalker::find_approach_cover	(const Fvector &enemy_position, float max_enemy_distance)
{
	static const float					distance = 6.f;
	static const u32					max_count = 5;				// the search costs rays, these are the ways up to 45 degrees aside
	float const							light_value = stealth_style().m_light_value;

	typedef std::pair<float,u32>		CANDIDATE;
	xr_vector<CANDIDATE>				candidates;
	for (const CCoverPoint &place : get_covers_around(CCoverPoint(Position(),ai_location().level_vertex_id()),distance)) {
		float const						enemy_distance = place.position().distance_to(enemy_position);
		if ((enemy_distance <= max_enemy_distance) && movement().restrictions().accessible(place.level_vertex_id()))
			candidates.push_back		(CANDIDATE(enemy_distance,place.level_vertex_id()));
	}
	std::sort							(candidates.begin(),candidates.end());
	if (candidates.size() > max_count)
		candidates.resize				(max_count);

	const CCoverPoint					*result = 0;
	float								best_value = flt_max;
	for (const CANDIDATE &candidate : candidates) {
		if (candidate.first >= best_value)
			break;

		const CCoverPoint				*cover = ai().cover_manager().cover_point(candidate.second);
		float const						value = candidate.first + light_value*(visible_part(cover->position(),enemy_position) + visible_part(Fvector().average(Position(),cover->position()),enemy_position));
		if (value >= best_value)
			continue;

		result							= cover;
		best_value						= value;
	}
	return								(result);
}

// He can not reach the enemy behind a corner, but a grenade that falls beside him is as good. The nearest place to him that it can fly to and that he is not hidden from
bool CAI_Stalker::find_throw_target					(const CGrenade &grenade, const Fvector &enemy_position, u32 enemy_vertex_id, CObject *enemy)
{
	static const float					distances[] = { 2.f, 4.f };
	static const float					burst_height = .3f, chest_height = .9f;
	static const float					min_shoot_factor = .5f;
	static const float					min_distance = 10.f;

	if (!ai().level_graph().valid_vertex_id(enemy_vertex_id))
		return							(false);

	Fvector const						chest = Fvector().set(enemy_position.x,enemy_position.y + chest_height,enemy_position.z);
	for (float distance : distances)
		for (const CCoverPoint &place : get_covers_around(CCoverPoint(enemy_position,enemy_vertex_id),distance)) {
			Fvector const				&position = place.position();
			if (Position().distance_to_sqr(position) < _sqr(min_distance))
				continue;

			throw_target				(position,enemy);
			if (!throw_enabled() || (smart_cover::shoot_factor(Fvector().set(position.x,position.y + burst_height,position.z),chest,enemy) < min_shoot_factor))
				continue;

			if (!can_kill_member_by_throw(grenade,position))
				return					(true);
		}
	return								(false);
}

// The nearest place where the enemy hardly sees him : behind a wall, behind a bush or in the dark, and not nearer to the enemy than he is now.
// 0 : there is none
const CCoverPoint *CAI_Stalker::find_dark_cover		(const Fvector &enemy_position, float min_step, float max_step)
{
	static const float					max_visible_part = .35f;
	static const float					max_floor_difference = 3.f;
	static const u32					max_count = 10;				// the search costs rays
	static const float					same_place_part = .2f;		// of the step, two places that are nearer to each other are equally dark
	static const float					max_enemy_step = 1.f;		// to the enemy, he is not sent there for more

	// it may be good enough where he is
	xr_vector<const CCoverPoint*>		places(1,ai().cover_manager().cover_point(ai_location().level_vertex_id()));
	xr_vector<CCoverPoint*>				covers;
	ai().cover_manager().covers().nearest	(Position(),max_step,covers);
	places.insert						(places.end(),covers.begin(),covers.end());
	smart_cover::leaves_covers			(Position(),max_step,enemy_position,places);
	for (const CCoverPoint &place : get_covers_around(CCoverPoint(Position(),ai_location().level_vertex_id()),max_step))
		places.push_back				(ai().cover_manager().cover_point(place.level_vertex_id()));

	typedef std::pair<float,const CCoverPoint*>	CANDIDATE;
	xr_vector<CANDIDATE>				candidates;
	CStalkerMovementRestrictor const	restrictor(this,true);
	float const							enemy_distance = Position().distance_to(enemy_position);
	for (const CCoverPoint *cover : places) {
		Fvector const					&position = cover->position();
		float const						step = position.distance_to(Position());
		if ((step >= min_step) && (_abs(position.y - Position().y) <= max_floor_difference) && (position.distance_to(enemy_position) >= enemy_distance - max_enemy_step) && movement().restrictions().accessible(position) && restrictor(cover))
			candidates.push_back		(CANDIDATE(step,cover));
	}
	std::sort							(candidates.begin(),candidates.end());
	xr_vector<Fvector>					looked;
	for (const CANDIDATE &candidate : candidates) {
		if (looked.size() == max_count)
			break;

		Fvector const					&position = candidate.second->position();
		if (std::any_of(looked.begin(),looked.end(),[&](Fvector const &other) { return position.distance_to_sqr(other) < _sqr(same_place_part*max_step); }))
			continue;
		looked.push_back				(position);

		if (visible_part(position,enemy_position) <= max_visible_part)
			return						(candidate.second);
	}
	return								(0);
}

// The nearest place with something solid between him and the grenade, if he comes there before it goes off, 0 if there is none.
// The blast goes through things as a bullet does
const CCoverPoint *CAI_Stalker::find_escape_cover	(const Fvector &position_to_escape_from)
{
	static const float					max_distance = 20.f, max_floor_difference = 3.f;
	static const float					turn_time = .6f;		// he turns to run and sits down at the end
	static const float					detour_factor = 1.4f;	// of a way that is not straight
	static const float					min_distance = 5.f, near_value = 2.f;	// nobody likes a wall right behind which it lies
	static const float					heights[] = { .3f, .9f };	// of the one who crouches

	if (grenade_mistake(grenade()) == StalkerSpace::eGrenadeMistakeStray) {
		agent_manager().location().make_suitable	(this,0);
		return							(0);
	}

	// a novice believes that thin boards help
	float const							max_shoot_factor = .15f + .65f*(1.f - rank_grenade());
	float const							reach = _min(movement().sprint_speed()*(grenade_time() - turn_time),max_distance);
	Fvector const						blast = Fvector().set(position_to_escape_from.x,position_to_escape_from.y + .3f,position_to_escape_from.z);
	CLevelGraph const					&graph = ai().level_graph();
	CStalkerMovementRestrictor const	restrictor(this,true);

	// he may be behind a wall already
	xr_vector<const CCoverPoint*>		covers(1,ai().cover_manager().cover_point(ai_location().level_vertex_id()));
	if (reach > 0.f) {
		xr_vector<CCoverPoint*>			level_covers;
		ai().cover_manager().covers().nearest	(Position(),reach,level_covers);
		covers.insert					(covers.end(),level_covers.begin(),level_covers.end());
		smart_cover::object_covers		(Position(),reach,position_to_escape_from,this,covers);
	}

	typedef std::pair<float,const CCoverPoint*>	CANDIDATE;
	xr_vector<CANDIDATE>				candidates;
	for (const CCoverPoint *cover : covers) {
		Fvector const					&position = cover->position();
		if ((_abs(position.y - Position().y) > max_floor_difference) || !movement().restrictions().accessible(position) || !restrictor(cover))
			continue;

		candidates.push_back			(CANDIDATE(
			position.distance_to(Position()) +
			near_value*_max(min_distance - position.distance_to(position_to_escape_from),0.f) +
			restrictor.comrades_value(cover),
			cover
		));
	}
	std::sort							(candidates.begin(),candidates.end());

	const CCoverPoint					*result = 0;
	float								best_value = flt_max;
	for (const CANDIDATE &candidate : candidates) {
		if (candidate.first >= best_value)
			break;

		Fvector const					&position = candidate.second->position();
		float const						distance = position.distance_to(Position());
		bool const						straight = graph.valid_vertex_id(graph.check_position_in_direction(ai_location().level_vertex_id(),Position(),position));
		float const						detour = straight ? 0.f : (detour_factor - 1.f)*distance;
		if ((candidate.first + detour >= best_value) || (distance + detour > _max(reach,1.f)))
			continue;

		if (std::any_of(std::begin(heights),std::end(heights),[&](float height) { return smart_cover::shoot_factor(blast,Fvector().set(position.x,position.y + height,position.z),this) > max_shoot_factor; }))
			continue;

		result							= candidate.second;
		best_value						= candidate.first + detour;
	}

	// the others look for other places
	agent_manager().location().make_suitable	(this,result);
	return								(result);
}

// where nothing hides him : the farthest place that he can run to straight away, not side by side with a comrade
CCoverPoint CAI_Stalker::find_escape_place			(const Fvector &position_to_escape_from)
{
	static const float					distances[] = { 15.f, 8.f, 4.f };

	if (grenade_mistake(grenade()) == StalkerSpace::eGrenadeMistakeStray)
		return							(find_stray_place(position_to_escape_from));

	CCoverPoint const					center(Position(),ai_location().level_vertex_id());
	CStalkerMovementRestrictor const	restrictor(this,true);
	CCoverPoint							result = center;
	float								best_value = Position().distance_to(position_to_escape_from);
	for (float distance : distances)
		for (const CCoverPoint &place : get_covers_around(center,distance)) {
			float const					value = place.position().distance_to(position_to_escape_from) - restrictor.comrades_value(&place);
			if ((value <= best_value) || restrictor.behind_enemy(&place) || !movement().restrictions().accessible(place.position()))
				continue;

			result						= place;
			best_value					= value;
		}
	return								(result);
}

// where a man who has lost his head runs : to a comrade, or aside and not away, the same way all the time. Where he is if he can not
CCoverPoint CAI_Stalker::find_stray_place			(const Fvector &position_to_escape_from) const
{
	static const float					comrade_probability = .5f, max_comrade_distance = 20.f, near_distance = 1.5f;
	static const float					open_distance = 8.f, min_angle = PI_DIV_3, max_angle = 2.f*PI_DIV_3;

	const CAI_Stalker					*nearest = 0;
	float								nearest_distance = max_comrade_distance;
	for (const CAI_Stalker *comrade : comrades())
		if (comrade->Position().distance_to(Position()) < nearest_distance) {
			nearest						= comrade;
			nearest_distance			= comrade->Position().distance_to(Position());
		}

	CRandom								random(s32(u32(ID())*19349663 ^ u32(grenade()->ID())*73856093));
	bool const							to_comrade = (random.randF() < comrade_probability) && nearest;
	float								yaw, pitch;
	Fvector().sub						(Position(),to_comrade ? nearest->Position() : position_to_escape_from).getHP(yaw,pitch);
	if (!to_comrade)
		yaw								+= (random.randI(2) ? 1.f : -1.f)*random.randF(min_angle,max_angle);

	const CAI_Stalker					&start = to_comrade ? *nearest : *this;
	CLevelGraph const					&graph = ai().level_graph();
	u32 const							vertex_id = graph.check_position_in_direction(start.ai_location().level_vertex_id(),start.Position(),Fvector().mad(start.Position(),Fvector().setHP(yaw,0.f),to_comrade ? near_distance : open_distance));
	if (!graph.valid_vertex_id(vertex_id) || !movement().restrictions().accessible(vertex_id))
		return							(CCoverPoint(Position(),ai_location().level_vertex_id()));

	return								(CCoverPoint(graph.vertex_position(vertex_id),vertex_id));
}

// does the other one stand before the barrel of the one who fires from the position
static bool in_line									(const Fvector &position, const Fvector &other, const Fvector &enemy_position)
{
	static const float					max_side_distance = 3.5f;

	Fvector const						to_enemy = Fvector().sub(enemy_position,position);
	Fvector const						to_other = Fvector().sub(other,position);
	float const							distance = to_enemy.magnitude(), other_distance = to_other.magnitude();
	float const							other_range = to_other.dotproduct(to_enemy)/_max(distance,EPS_L);
	return								((other_distance < distance) && (other_range > _cos(PI_DIV_8)*other_distance) && (_sqr(other_distance) - _sqr(other_range) < _sqr(max_side_distance)));
}

// 1 right before the eyes of the enemy, 0 beside him and behind his back
static float front_part								(const Fvector &position, const CEntityAlive &enemy)
{
	Fvector								direction = Fvector().sub(position,enemy.Position());
	direction.y							= 0.f;
	return								(_max(direction.normalize_safe().dotproduct(enemy.Direction()),0.f));
}

// what comrades make a place worse by, in the metres that he would run for another one
float CAI_Stalker::comrades_value					(const Fvector &position, const xr_vector<const CAI_Stalker*> &comrades, const xr_vector<CAI_Stalker*> &partners) const
{
	static const float					comrade_distance = 3.f;	// twice as far they do not crowd any more
	static const float					crowd_value = 10.f;		// a comrade stands there or goes side by side with him
	static const float					line_value = 12.f;		// one of them is before the barrel of the other
	static const float					partner_line_value = 30.f;	// the same of his partner, who fires while he runs
	static const float					side_value = 20.f;		// a comrade is on the same side of the enemy, for the most experienced; two thirds of it for a novice
	static const float					side_angle = PI_DIV_2;	// and this is quite another side

	const CEntityAlive					*enemy = memory().enemy().selected();
	Fvector const						enemy_position = enemy ? memory().memory_position(enemy) : position;
	Fvector const						middle = Fvector().average(Position(),position);
	float								yaw, pitch;
	Fvector().sub						(position,enemy_position).getHP(yaw,pitch);

	float								crowd = 0.f, side = 0.f, partner = 0.f;
	bool								line = false, partner_line = false;
	for (const CAI_Stalker *comrade : comrades) {
		Fvector const					other = comrade->target_cover().position();
		bool const						same_way = middle.distance_to_sqr(Fvector().average(comrade->Position(),other)) < _sqr(comrade_distance);
		crowd							= _max(crowd,same_way ? 1.f : _min(2.f*fade(position.distance_to(other),2.f*comrade_distance),1.f));
		if (!enemy)
			continue;

		bool const						in_the_way = in_line(position,other,enemy_position) || in_line(other,position,enemy_position);
		line							= line || in_the_way;
		// a pair is together on one side, and he does not run before the barrel of the other either
		if (std::find(partners.begin(),partners.end(),comrade) != partners.end()) {
			partner						= _max(partner,agent_manager().plan().partner_value(position,other));
			partner_line				= partner_line || in_the_way || in_line(other,middle,enemy_position);
			continue;
		}

		float							other_yaw;
		Fvector().sub					(other,enemy_position).getHP(other_yaw,pitch);
		side							= _max(side,fade(angle_difference(yaw,other_yaw),side_angle));
	}

	// against a beast they keep together, and the one who is fired at only hides
	if (enemy && (!enemy->human_being() || under_fire())) {
		side = partner					= 0.f;
		partner_line					= false;
	}

	// a neutral man or the actor may be in the way too
	line								= line || (enemy && can_kill_member_from(position,enemy_position));

	return								(crowd_value*crowd + (partner_line ? partner_line_value : (line ? line_value : 0.f)) + partner + .5f*(1.f + rank_cover())*side_value*side);
}

// How open his back is there, from 0 to 1 : no wall is behind him, and none of his own people either. Whoever goes round them comes from that side
float CAI_Stalker::open_back						(const CCoverPoint &cover, const Fvector &enemy_position, const xr_vector<const CAI_Stalker*> &comrades) const
{
	static const float					guard_distance = 15.f;			// a comrade who stands so near behind him looks after his back
	static const float					guarded_part = .4f;

	float								yaw, pitch, result = 0.f;
	Fvector().sub						(cover.position(),enemy_position).getHP(yaw,pitch);
	for (int i = -1; i <= 1; ++i)
		result							+= ai().level_graph().cover_in_direction(angle_normalize(yaw + float(i)*PI_DIV_4),cover.level_vertex_id())/3.f;

	bool const							guarded = std::any_of(comrades.begin(),comrades.end(),[&](const CAI_Stalker *comrade) {
		Fvector const					way = Fvector().sub(comrade->target_cover().position(),cover.position());
		float							comrade_yaw;
		way.getHP						(comrade_yaw,pitch);
		return							((way.square_magnitude() > 1.f) && (way.square_magnitude() < _sqr(guard_distance)) && (angle_difference(comrade_yaw,yaw) < PI_DIV_3));
	});
	return								(guarded ? guarded_part*result : result);
}

// what a place lacks for a sniper, in the metres that he would run for a better one
float CAI_Stalker::sniper_value						(const Fvector &position, const Fvector &enemy_position) const
{
	static const float					near_value = 2.f;						// a metre nearer than his weapon wants is worth so many
	static const float					far_value = .5f;						// he wants to be still farther, but not so much
	static const float					max_height = 5.f, height_value = 2.f;	// a metre higher than the enemy
	static const float					stairs_value = 3.f;						// a way up is longer than it looks

	SRange const						range = this->range();
	float const							distance = position.distance_to(enemy_position);
	return								(
		near_value*_max(range.m_min - distance,0.f) +
		far_value*_max(range.m_best - distance,0.f) +
		height_value*clampr(max_height - (position.y - enemy_position.y),0.f,max_height) +
		stairs_value*_abs(position.y - Position().y)
	);
}

// a machine gun is too heavy for another pose, a sniper likes to lie too, the others remember about it seldom, everyone at his own time
bool CAI_Stalker::can_lie_down						() const
{
	static const float					others_probability = .1f;
	static const u32					period = 30000;

	if (under_fire())
		return							(false);

	CRandom								random(s32(u32(ID())*19349663 ^ (Device.dwTimeGlobal/period)*73856093));
	return								(machine_gunner() || sniper() || (random.randF() < others_probability));
}

// a pose at a wall, or on the floor for the one who can lie down
smart_cover::loophole CAI_Stalker::find_loophole	(const Fvector &position, const Fvector &position_to_cover_from) const
{
	const CWeapon						*weapon = smart_cast<const CWeapon*>(best_weapon());
	xr_vector<Fvector> const			enemy_positions = get_enemy_positions(*this);
	CAI_Stalker							*object = const_cast<CAI_Stalker*>(this);
	smart_cover::loophole const			result = smart_cover::best_loophole(position,position_to_cover_from,enemy_positions,weapon,object);
	return								(result.m_description || !can_lie_down() ? result : smart_cover::lying_loophole(position,position_to_cover_from,enemy_positions,weapon,object));
}

const CCoverPoint *CAI_Stalker::find_best_smart_cover	(const Fvector &position_to_cover_from)
{
	static const float					min_enemy_distance = 8.f, max_cover_value = .7f;
	static const u32					max_count = 24, max_lying_count = 16;	// the search costs rays, and on a large level most of the near places have no pose
	static const float					max_search_time = .006f;	// seconds, the best of those that he has looked at by then : it is one frame of the game
	static const float					same_place_distance = 1.5f;	// the same walls are seen from there
	static const float					side_distances[] = { 3.f, 6.f, 12.f, 20.f };	// a few steps aside, the last two are for the one who lies down
	static const float					min_side_cos = -.9f, max_side_cos = .3f;	// neither back along the line of fire nor at the enemy

	// a place is worth the metres that he has to run, and these are added to them
	static const float					danger_value = 30.f;	// a grenade or a corpse lies there, or he has been hit there
	static const float					plan_value = 30.f;		// it is his turn to run, and this place does not serve the plan of the squad
	static const float					left_value = 30.f;		// he has just given it up, it is not better now
	static const float					light_value = 8.f;		// a sniper is seen there as in the sun
	static const float					heavy_value = 10.f;		// a machine gunner does not lie there
	static const float					view_value = 10.f;		// he lies, but sees nothing to the sides of the enemy
	static const float					lying_factor = .5f;		// the one who lies is not so easily seen
	static const float					front_value = 8.f;		// the one who has to come nearer comes to an enemy who looks there
	static const float					range_value = .2f;		// a metre from where his weapon is the best
	static const float					back_value = 12.f;		// nothing and nobody is behind his back, for the most experienced : a novice forgets it, and nobody has the time for it under fire

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being())
		return							(0);

	// the one who is fired at hides in the nearest place, the others come to where they can fire from
	bool const							hurry = under_fire();
	bool const							sniper = !hurry && this->sniper();		// he goes far for a good place and by a hidden way
	bool const							gunner = !hurry && machine_gunner();	// he looks for a place to lie, and seldom leaves it
	bool const							can_lie = can_lie_down();
	float const							radius = limps() ? 10.f : (sniper ? 40.f : (gunner ? 30.f : 20.f));
	float const							change_value = gunner ? 15.f : 6.f;		// it is not the place that he has or runs to
	float const							max_floor_difference = sniper ? 8.f : 3.f;
	bool const							comes_closer = !hurry && this->comes_closer(position_to_cover_from);
	float const							far_value = comes_closer ? 2.5f : 1.f;	// a metre that is still left to come to him
	float const							near_value = keeps_away(position_to_cover_from) ? 2.5f : 1.f;	// or to go from him
	float const							best_distance = outmatched() ? 0.f : range().m_best;
	float const							exposed_value = hurry ? 30.f : (sniper ? 25.f : 15.f);	// an enemy sees him there
	float const							blind_value = hurry ? 12.f : 30.f;		// there is no pose for him
	// a metre under fire is worth so many more, the one who gives ground has time for a hidden way
	float const							open_value = sniper || agent_manager().plan().withdraws(this) ? 4.f : 2.f;

	float								minimum_enemy_distance, maximum_enemy_distance;
	compute_enemy_distances				(minimum_enemy_distance,maximum_enemy_distance);

	CStalkerMovementRestrictor const	restrictor(this,true);
	xr_vector<Fvector> const			enemy_positions = get_enemy_positions(*this);
	xr_vector<const CAI_Stalker*> const	comrades = this->comrades();
	bool const							smart = can_use_smart_covers();
	const CWeapon						*weapon = smart_cast<const CWeapon*>(best_weapon());

	auto								suitable = [&](const CCoverPoint *cover) {
		return							(
			(_abs(cover->position().y - Position().y) <= max_floor_difference) &&
			movement().restrictions().accessible(cover->position()) &&
			restrictor(cover)
		);
	};
	// nobody leans out before an enemy who is nearer
	auto								far_enough = [&](const CCoverPoint *cover) {
		return							(cover->position().distance_to_sqr(position_to_cover_from) >= _sqr(min_enemy_distance));
	};
	// a sniper does not come back to where they have seen him, nor near it, and the others change their place for quite another one if they have the time
	u32 const							left_interval = this->sniper() ? 60000 : 10000;
	float const							left_distance = hurry || limps() ? same_place_distance : 5.f;
	bool const							left = m_left_cover_time && (Device.dwTimeGlobal < m_left_cover_time + left_interval);
	auto								cover_value = [&](const CCoverPoint *cover) {
		float const						enemy_distance = cover->position().distance_to(position_to_cover_from);
		return							(
			cover->position().distance_to(Position()) +
			near_value*_max(minimum_enemy_distance - enemy_distance,0.f) +
			(!hurry && (best_distance > 0.f) ? range_value*rank_cover()*_abs(enemy_distance - best_distance) : 0.f) +
			far_value*_max(enemy_distance - maximum_enemy_distance,0.f) +
			(comes_closer ? front_value*rank_cover()*front_part(cover->position(),*enemy) : 0.f) +
			danger_value*(1.f - agent_manager().location().danger(cover,this)) +
			restrictor.comrades_value(cover) +
			(hurry ? 0.f : back_value*(2.f*rank_cover() - 1.f)*open_back(*cover,position_to_cover_from,comrades)) +
			plan_value*(1.f - agent_manager().plan().weight(cover,this)) +
			(sniper ? sniper_value(cover->position(),position_to_cover_from) : 0.f) +
			(cover != m_best_cover ? change_value : 0.f) +
			(left && (cover->position().distance_to_sqr(m_left_cover_position) < _sqr(left_distance)) ? left_value : 0.f)
		);
	};

	const CCoverPoint					*best_cover = 0;
	smart_cover::loophole				best_loophole;
	float								best_value = flt_max;

	// what he does not like in a pose or in an open place
	float const							min_leaves_factor = memory().visual().transparency_threshold();
	auto								loophole_value = [&](smart_cover::loophole const &loophole) {
		bool const						lies = loophole.m_description && !loophole.m_description->has_wall();
		float							exposed = exposed_value*float(loophole.m_exposed_count);
		float							blind = loophole.m_description ? 0.f : blind_value;
		if (lies)
			exposed						*= lying_factor;
		if (gunner)
			blind						+= lies ? view_value*(1.f - smart_cover::view_part(loophole,this)) : heavy_value;

		// a sniper needs no wall if he sees the enemy, best of all through leaves : the thicker they are, the better, but he must see through them
		bool const						open = lies || (sniper && !loophole.m_description && smart_cover::can_fire_crouched(loophole.m_position,position_to_cover_from,this));
		if (!open)
			return						(exposed + blind);

		float const						factor = smart_cover::leaves_factor(loophole,position_to_cover_from);
		if (factor < min_leaves_factor)
			return						(exposed_value + blind_value);

		return							((exposed + (lies ? blind : .5f*blind))*(factor - min_leaves_factor)/(1.f - min_leaves_factor));
	};
	// rays can only add to the value
	auto								try_cover = [&](const CCoverPoint *cover, float value, smart_cover::loophole const &loophole) {
		if (value < best_value)
			value						+= loophole_value(loophole);
		if (sniper && (value < best_value))
			value						+= light_value*_min(smart_cover::luminocity(loophole.m_position,this)/memory().visual().current_state().m_full_luminocity,1.f);
		if (value < best_value)
			value						+= open_value*Position().distance_to(loophole.m_position)*smart_cover::open_part(Position(),loophole.m_position,enemy_positions,this);
		if (value >= best_value)
			return;

		best_cover						= cover;
		best_loophole					= loophole;
		best_value						= value;
	};
	auto								find_loophole = [&](const CCoverPoint *cover) {
		return							(
			smart && far_enough(cover) ?
			this->find_loophole(cover->position(),position_to_cover_from) :
			smart_cover::blind_loophole(cover->position(),enemy_positions,this)
		);
	};

	// he leaves the place that he has only for a better one
	if (m_best_cover && suitable(m_best_cover)) {
		bool const						same_pose =
			smart && far_enough(m_best_cover) && (m_best_loophole_cover == m_best_cover) && m_best_loophole.m_description &&
			m_best_loophole.m_description->suits(weapon) && m_best_loophole.in_fov(position_to_cover_from) && !m_best_loophole.exposed(position_to_cover_from,this);
		smart_cover::loophole			loophole = same_pose ? m_best_loophole : find_loophole(m_best_cover);
		if (same_pose)
			loophole.m_exposed_count	= loophole.exposed_count(enemy_positions,this);
		try_cover						(m_best_cover,cover_value(m_best_cover),loophole);
	}

	typedef std::pair<float,const CCoverPoint*>	CANDIDATE;
	xr_vector<CANDIDATE>				candidates, open_candidates;

	xr_vector<CCoverPoint*>				covers;
	xr_vector<const CCoverPoint*>		object_covers;
	if (smart) {
		ai().cover_manager().covers().nearest	(Position(),radius,covers);
		smart_cover::object_covers		(Position(),radius,position_to_cover_from,this,object_covers);
	}

	for (const CCoverPoint *cover : covers) {
		float							yaw, pitch;
		Fvector().sub					(position_to_cover_from,cover->position()).getHP(yaw,pitch);
		if ((cover != m_best_cover) && far_enough(cover) && (ai().level_graph().cover_in_direction(yaw,cover->level_vertex_id()) <= max_cover_value) && suitable(cover))
			candidates.push_back		(CANDIDATE(cover_value(cover),cover));
	}

	for (const CCoverPoint *cover : object_covers)
		if ((cover != m_best_cover) && far_enough(cover) && suitable(cover))
			candidates.push_back		(CANDIDATE(cover_value(cover),cover));

	if (sniper) {
		object_covers.clear				();
		smart_cover::leaves_covers		(Position(),radius,position_to_cover_from,object_covers);
		for (const CCoverPoint *cover : object_covers)
			if ((cover != m_best_cover) && far_enough(cover) && suitable(cover))
				open_candidates.push_back	(CANDIDATE(cover_value(cover),cover));
	}

	// there may be nothing to hide behind, but he can always step aside
	CCoverPoint const					center(Position(),ai_location().level_vertex_id());
	Fvector const						to_enemy = Fvector().sub(position_to_cover_from,Position()).normalize_safe();
	for (float distance : side_distances) {
		if ((distance > 2.f*side_distances[0]) && !can_lie)
			break;

		for (const CCoverPoint &place : get_covers_around(center,distance)) {
			float const					side_cos = Fvector().sub(place.position(),Position()).normalize_safe().dotproduct(to_enemy);
			if ((side_cos < min_side_cos) || (side_cos > max_side_cos) || !movement().restrictions().accessible(place.level_vertex_id()) || !restrictor(&place))
				continue;

			const CCoverPoint			*cover = ai().cover_manager().cover_point(place.level_vertex_id());
			open_candidates.push_back	(CANDIDATE(cover_value(cover),cover));
		}
	}

	CTimer PROBE_timer; PROBE_timer.Start(); // PROBE
	int P_y = 0, P_near = 0, P_acc = 0, P_restr = 0, P_dir = 0, P_pose = 0; for (const CCoverPoint *c : covers) { float yaw, pitch; Fvector().sub(position_to_cover_from,c->position()).getHP(yaw,pitch); if (ai().level_graph().cover_in_direction(yaw,c->level_vertex_id()) > max_cover_value) ++P_dir; else if (_abs(c->position().y - Position().y) > 3.f) ++P_y; else if (c->position().distance_to_sqr(position_to_cover_from) < _sqr(min_enemy_distance)) ++P_near; else if (!movement().restrictions().accessible(c->position())) ++P_acc; else if (!restrictor(c)) ++P_restr; } // PROBE
	std::sort							(candidates.begin(),candidates.end());
	xr_vector<Fvector>					looked;
	CTimer								search_timer;
	search_timer.Start					();
	for (const CANDIDATE &candidate : candidates) {
		if ((candidate.first >= best_value) || (looked.size() == max_count) || (best_cover && (search_timer.GetElapsed_sec() > max_search_time)))
			break;

		Fvector const					&position = candidate.second->position();
		if (std::any_of(looked.begin(),looked.end(),[&](Fvector const &other) { return position.distance_to_sqr(other) < _sqr(same_place_distance); }))
			continue;
		looked.push_back				(position);

		try_cover						(candidate.second,candidate.first,find_loophole(candidate.second));
	}

	// there is no wall for a pose, but he may lie there
	u32									lying_count = 0;
	std::sort							(open_candidates.begin(),open_candidates.end());
	for (const CANDIDATE &candidate : open_candidates) {
		bool const						try_to_lie = smart && can_lie && (lying_count < max_lying_count) && (!best_cover || (search_timer.GetElapsed_sec() <= 2.f*max_search_time));
		if (candidate.first + (try_to_lie || sniper ? 0.f : blind_value) >= best_value)
			break;

		Fvector const					&position = candidate.second->position();
		if (try_to_lie)
			++lying_count;
		try_cover						(candidate.second,candidate.first,try_to_lie ? smart_cover::lying_loophole(position,position_to_cover_from,enemy_positions,weapon,this) : smart_cover::blind_loophole(position,enemy_positions,this));
	}

	bool const hidden_cover = best_cover && !best_loophole.m_description && !best_loophole.m_exposed_count; // PROBE
	Msg("PROBE_FIND %d rank %d covers %d : not from there %d, floor %d, near enemy %d, closed %d, taken %d | things %d candidates %d looked %d enemies %d (%.1f m) -> %s hidden %d value %.1f",ID(),Rank(),covers.size(),P_dir,P_y,P_near,P_acc,P_restr,object_covers.size(),candidates.size(),looked.size(),enemy_positions.size(),Position().distance_to(position_to_cover_from),best_cover ? "pose" : "none",hidden_cover != 0,best_value); // PROBE
	if (sniper && best_cover) Msg("PROBE_SNIPER %d place %.1f m from the enemy, %.1f m higher, leaves %.2f, light %.2f, pose %d, exposed %d, bushes near %d",ID(),best_cover->position().distance_to(position_to_cover_from),best_cover->position().y - position_to_cover_from.y,smart_cover::leaves_factor(best_loophole,position_to_cover_from),smart_cover::luminocity(best_loophole.m_position,this),best_loophole.m_description != 0,best_loophole.m_exposed_count,open_candidates.size()); // PROBE
	if (best_loophole.m_description && !best_loophole.m_description->has_wall()) Msg("PROBE_LIE %d chose a place to lie, %.1f m from the enemy, view %.2f, exposed %d, gunner %d",ID(),best_loophole.m_position.distance_to(position_to_cover_from),smart_cover::view_part(best_loophole,this),best_loophole.m_exposed_count,gunner); // PROBE
	Msg("PROBE_PLACE %.2f ms : %d hurry %d smart %d pose %d exposed %d same %d distance %.1f",PROBE_timer.GetElapsed_sec()*1000.f,ID(),hurry,smart,best_loophole.m_description != 0,best_loophole.m_exposed_count,best_cover == m_best_cover,best_cover ? best_cover->position().distance_to(Position()) : -1.f); // PROBE

	m_best_loophole						= best_loophole;
	m_best_loophole_cover				= best_cover;
	m_best_loophole_enemy_position		= position_to_cover_from;
	if (best_cover)
		restrictor.finalize				(best_cover);

	return								(best_cover);
}

// a wall does not stop beasts : he keeps his distance from all of them, has a wall behind his back and his own people beside him.
// The one who hunts comes near from the side
const CCoverPoint *CAI_Stalker::find_best_monster_cover	(const Fvector &position_to_cover_from)
{
	static const float					max_enemy_distance = 9.f;	// when the beast is as strong as they are, one dog may come at arm's length
	static const float					withdraw_distance = 20.f;	// the same for the one who is afraid
	static const float					hunt_distance = 10.f, shotgun_hunt_distance = 5.f;
	static const float					comrade_radius = 40.f, comrade_distance = 3.f, min_comrade_distance = 2.f;
	static const float					step_distance = 3.f, cover_radius = 10.f;
	static const float					min_gain = 2.f;				// it makes no sense to step for less

	// a place is worth the metres that he has to go, and these are added to them
	static const float					enemy_value = 3.f;			// a metre too near to a beast is worth three
	static const float					crowd_value = 10.f;			// a comrade stands there or in the line of fire
	// the greater the danger, the more these matter
	static const float					comrade_value = 3.f;		// a metre from a comrade
	static const float					back_value = 4.f;			// there is no wall behind his back
	static const float					unseen_back_value = 12.f;	// the same when he does not see the beast
	static const float					front_value = 4.f;			// a wall is before him, not behind
	// for the one who is afraid
	static const float					side_value = 3.f;			// a beast may come from the sides too, a corner, a door or a passage are better
	static const float					height_value = 2.f, max_height = 4.f;	// a metre higher than the beast
	// for the one who hunts
	static const float					chase_value = 2.f;			// a metre too far from it
	static const float					muzzle_value = 6.f;			// it looks at him there

	if (!can_use_monster_covers(position_to_cover_from))
		return							(0);

	CLevelGraph const					&graph = ai().level_graph();
	xr_vector<known_monster> const		monsters = get_monsters(*this);

	float const							danger = _min(enemy_danger(),1.f);
	bool const							afraid = afraid_of_monster();
	bool const							hunts = stance() == eStanceAttack;
	bool const							shotgun = best_weapon() && (best_weapon()->object().ef_weapon_type() == 9);
	float const							enemy_distance = hunts ? (shotgun ? shotgun_hunt_distance : hunt_distance) : (afraid ? withdraw_distance : max_enemy_distance)*danger;

	// where they stand or go, the experienced draw the others to themselves
	xr_vector<CCoverPoint>				comrades;
	xr_vector<float>					strengths;
	for (const CAI_Stalker *comrade : this->comrades())
		if (comrade->Position().distance_to_sqr(Position()) <= _sqr(comrade_radius)) {
			comrades.push_back			(comrade->target_cover());
			strengths.push_back			(fighting_strength(*comrade));
		}
	float const							strength = std::accumulate(strengths.begin(),strengths.end(),0.f);

	const CEntityAlive					*enemy = memory().enemy().selected();
	float const							exposed_back_value = memory().visual().visible_now(enemy) ? back_value : unseen_back_value;
	auto								cover_value = [&](const CCoverPoint &cover) {
		Fvector const					&position = cover.position();
		float							result = position.distance_to(Position());

		// the one that he fights with counts twice
		result							+= enemy_value*_max(enemy_distance - position.distance_to(position_to_cover_from),0.f);
		for (const known_monster &monster : monsters)
			result						+= enemy_value*_max(enemy_distance - position.distance_to(monster.m_position),0.f);

		if (hunts) {
			Fvector const				from_enemy = Fvector().sub(position,position_to_cover_from);
			result						+= chase_value*_max(from_enemy.magnitude() - enemy_distance,0.f);
			result						+= muzzle_value*_max(Fvector(from_enemy).normalize_safe().dotproduct(enemy->Direction()),0.f);
		}

		for (u32 i = 0, n = comrades.size(); i < n; ++i) {
			CCoverPoint const			&comrade = comrades[i];
			float const					distance = position.distance_to(comrade.position());
			result						+= danger*comrade_value*_max(distance - comrade_distance,0.f)*strengths[i]/strength;
			if ((distance < min_comrade_distance) || in_line(position,comrade.position(),position_to_cover_from) || in_line(comrade.position(),position,position_to_cover_from))
				result					+= crowd_value;
		}
		// a neutral man or the actor may be in the way too
		if (can_kill_member_from(position,position_to_cover_from))
			result						+= crowd_value;

		float							yaw, pitch;
		Fvector().sub					(position_to_cover_from,position).getHP(yaw,pitch);
		result							+= danger*exposed_back_value*graph.cover_in_direction(angle_normalize(yaw + PI),cover.level_vertex_id());
		result							+= danger*front_value*(1.f - graph.cover_in_direction(angle_normalize(yaw),cover.level_vertex_id()));
		if (afraid) {
			result						+= danger*.5f*side_value*(graph.cover_in_direction(angle_normalize(yaw + PI_DIV_2),cover.level_vertex_id()) + graph.cover_in_direction(angle_normalize(yaw - PI_DIV_2),cover.level_vertex_id()));
			result						-= danger*height_value*clampr(position.y - position_to_cover_from.y,0.f,max_height);
		}
		return							(result);
	};
	auto								suitable = [&](const CCoverPoint &cover) {
		// no beast can be there before him
		float const						distance = cover.position().distance_to(Position());
		return							(
			(_abs(cover.position().y - Position().y) <= (afraid ? max_height : 3.f)) &&
			movement().restrictions().accessible(cover.level_vertex_id()) &&
			std::none_of(monsters.begin(),monsters.end(),[&](const known_monster &monster) { return cover.position().distance_to(monster.m_position) < distance; })
		);
	};

	CCoverPoint const					position(Position(),ai_location().level_vertex_id());
	CCoverPoint							best_cover = m_best_cover && suitable(*m_best_cover) ? *m_best_cover : position;
	float								best_value = cover_value(best_cover) - min_gain;

	auto								try_cover = [&](const CCoverPoint &cover) {
		if (!suitable(cover))
			return;

		float const						value = cover_value(cover);
		if (value >= best_value)
			return;

		best_cover						= cover;
		best_value						= value;
	};
	auto								try_covers_around = [&](const CCoverPoint &center, float distance) {
		for (const CCoverPoint &cover : get_covers_around(center,distance))
			try_cover					(cover);
	};

	try_covers_around					(position,step_distance);
	try_covers_around					(position,2.f*step_distance);
	if (afraid || hunts)
		try_covers_around				(position,4.f*step_distance);
	if (!comrades.empty())
		try_covers_around				(*std::min_element(comrades.begin(),comrades.end(),[&](const CCoverPoint &comrade0, const CCoverPoint &comrade1) {
			return						(comrade0.position().distance_to_sqr(Position()) < comrade1.position().distance_to_sqr(Position()));
		}),comrade_distance);

	xr_vector<CCoverPoint*>				covers;
	ai().cover_manager().covers().nearest	(Position(),cover_radius,covers);
	for (const CCoverPoint *cover : covers)
		try_cover						(*cover);

	// they stand closer to each other than covers from people may be
	const CCoverPoint					*result = m_best_cover && (*m_best_cover == best_cover) ? m_best_cover : ai().cover_manager().cover_point(best_cover.level_vertex_id());
	agent_manager().member().member(this).cover	(result);
	return								(result);
}

// from where he fires with a shotgun : a few metres from the enemy, better at his side, and nothing is between them. After a shot he steps aside
const CCoverPoint *CAI_Stalker::find_close_cover	(const CEntityAlive &enemy, float min_step) const
{
	static const float					distance = 4.5f, max_height = 1.5f;
	static const float					barrel_height = 1.4f, chest_height = 1.2f;
	static const float					front_value = 6.f, danger_value = 30.f;
	static const float					min_shoot_factor = .9f;

	MemorySpace::CMemoryInfo			mem_object = memory().memory(&enemy);
	Fvector const						&enemy_position = mem_object.m_object_params.m_position;
	Fvector const						chest = Fvector().set(enemy_position.x,enemy_position.y + chest_height,enemy_position.z);
	const CCoverPoint					*result = 0;
	float								best_value = flt_max;
	for (const CCoverPoint &place : get_covers_around(CCoverPoint(enemy_position,mem_object.m_object_params.m_level_vertex_id),distance)) {
		Fvector const					&position = place.position();
		float const						step = position.distance_to(Position());
		if ((step < min_step) || (_abs(position.y - enemy_position.y) > max_height) || !movement().restrictions().accessible(place.level_vertex_id()))
			continue;

		float const						value = step + front_value*rank_cover()*front_part(position,enemy) + danger_value*(1.f - agent_manager().location().danger(&place,const_cast<CAI_Stalker*>(this)));
		if ((value >= best_value) || can_kill_member_from(position,enemy_position))
			continue;

		if (smart_cover::shoot_factor(Fvector().set(position.x,position.y + barrel_height,position.z),chest,const_cast<CAI_Stalker*>(this)) < min_shoot_factor)
			continue;

		result							= ai().cover_manager().cover_point(place.level_vertex_id());
		best_value						= value;
	}
	return								(result);
}

const smart_cover::loophole *CAI_Stalker::best_loophole	(const CCoverPoint &cover, const Fvector &position_to_cover_from)
{
	if (!can_use_smart_covers())
		return							(0);

	// he may have taken another weapon
	const CWeapon						*weapon = smart_cast<const CWeapon*>(best_weapon());
	bool								actual = m_best_loophole_cover == &cover;
	if (actual && m_best_loophole.m_description)
		actual							= m_best_loophole.m_description->suits(weapon) && m_best_loophole.in_fov(position_to_cover_from);
	else
		actual							= actual && (m_best_loophole_enemy_position.distance_to_sqr(position_to_cover_from) < _sqr(2.f));

	if (!actual) {
		smart_cover::loophole const		loophole = find_loophole(cover.position(),position_to_cover_from);

		// the enemy has gone too far aside or sees him now, another cover may be better
		if ((m_best_loophole_cover == &cover) && ((m_best_loophole.m_description && !loophole.m_description) || (loophole.m_exposed_count > m_best_loophole.m_exposed_count)))
			m_best_cover_actual			= false;

		m_best_loophole					= loophole;
		m_best_loophole_cover			= &cover;
		m_best_loophole_enemy_position	= position_to_cover_from;
	}

	return								(m_best_loophole.m_description ? &m_best_loophole : 0);
}

static const u32						s_jump_interval = 3000;

// of the way that he would run, flt_max if there is none
static float way_length								(u32 start_vertex_id, const Fvector &start, u32 finish_vertex_id, const Fvector &finish)
{
	static const float					max_length = 60.f;
	static const u32					max_vertex_count = 4096;

	CLevelGraph const					&graph = ai().level_graph();
	xr_vector<u32>						path;
	if (!graph.valid_vertex_id(start_vertex_id) || !graph.valid_vertex_id(finish_vertex_id) || !ai().graph_engine().search(graph,start_vertex_id,finish_vertex_id,&path,GraphEngineSpace::CBaseParameters(max_length,u32(-1),max_vertex_count)))
		return							(flt_max);

	// the path goes along the sides of the vertices, he cuts the corners
	Fvector								corner = start, last = start;
	u32									corner_id = start_vertex_id, last_id = start_vertex_id;
	float								result = 0.f;
	for (u32 vertex_id : path) {
		Fvector const					position = graph.vertex_position(vertex_id);
		if (!graph.valid_vertex_id(graph.check_position_in_direction(corner_id,corner,position))) {
			result						+= corner.distance_to(last);
			corner						= last;
			corner_id					= last_id;
		}
		last							= position;
		last_id							= vertex_id;
	}
	return								(result + corner.distance_to(last) + last.distance_to(finish));
}

// He leaves the pose by a jump over his own cover if he goes forwards and it is shorter so, or if a grenade lies on his side of it
bool CAI_Stalker::find_cover_hurdle					(const CStalkerCombatActionSmartCover &action)
{
	static const float					min_gain = 1.f;			// metres of the way
	static const float					min_grenade_gain = 2.f;	// so much farther from it
	static const float					min_speed = .9f, max_speed = 1.25f;	// of the animation, by the rank

	if (critically_wounded() || limps() || machine_gunner())
		return							(false);

	bool const							escapes = grenade() != 0;
	if (!escapes && ((Device.dwTimeGlobal < m_last_jump_time + s_jump_interval) || !thinks_of_covers()))
		return							(false);

	Fvector								target;
	smart_cover::hurdle					hurdle;
	if ((!escapes && !action.destination(target)) || !action.find_hurdle(hurdle) || !movement().restrictions().accessible(hurdle.m_finish))
		return							(false);

	if (escapes) {
		Fvector const					position = grenade_position();
		if (hurdle.m_finish.distance_to(position) < Position().distance_to(position) + min_grenade_gain)
			return						(false);
	}
	else {
		CLevelGraph const				&graph = ai().level_graph();
		u32 const						target_vertex_id = graph.vertex_id(target);
		float const						jump_way = hurdle.m_start.distance_to(hurdle.m_finish);
		float const						left_way = way_length(graph.vertex_id(hurdle.m_finish),hurdle.m_finish,target_vertex_id,target);
		if ((left_way == flt_max) || (jump_way + left_way + min_gain > way_length(ai_location().level_vertex_id(),Position(),target_vertex_id,target)))
			return						(false);
	}

	hurdle.m_animation_speed			= escapes ? max_speed : clampr(1.f/rank_delay(),min_speed,max_speed);
	if (!smart_cover::fits(hurdle,this))
		return							(false);

	m_hurdle							= hurdle;
	return								(true);
}

// the paths go round everything that is higher than a step, a jump may be shorter
bool CAI_Stalker::find_hurdle						()
{
	static const float					max_way = 12.f, way_step = 1.5f;	// he looks so far along his path
	static const float					movable_way = 4.5f;		// things that can be moved lie on the path itself
	static const float					min_gain = .15f;		// metres of the way : to go round one crate costs no more
	static const float					min_walk_gain = 1.f;	// for the one who walks
	static const float					same_distance = 2.f;	// between two hurdles

	if (const CStalkerCombatActionSmartCover *action = smart_cover_action())
		return							(find_cover_hurdle(*action));

	if (critically_wounded() || limps() || (movement().target_movement_type() == eMovementTypeStand) || (movement().target_body_state() != eBodyStateStand))
		return							(false);

	if (!movement().actual() || movement().path_completed() || movement().path().empty())
		return							(false);

	// a novice seldom thinks of it, but fear makes everybody jump, and the one who runs for his life jumps over everything
	bool const							flees = movement().target_mental_state() == eMentalStatePanic;
	bool const							jumped_lately = Device.dwTimeGlobal < m_last_jump_time + s_jump_interval;
	if (!flees && (jumped_lately || (!retreating() && !thinks_of_jumps())))
		return							(false);

	Fvector const						grenade_position = grenade() ? this->grenade_position() : Position();
	CLevelGraph const					&graph = ai().level_graph();
	auto								straight = [&](u32 vertex_id, const Fvector &start, const Fvector &finish) {
		return							(graph.valid_vertex_id(graph.check_position_in_direction(vertex_id,start,finish)));
	};

	float								best_gain = movement().target_movement_type() == eMovementTypeRun ? min_gain : min_walk_gain;
	bool								found = false;
	smart_cover::hurdle					best_hurdle;
	auto								try_point = [&](const Fvector &point, float way) {
		bool const						around = way - Position().distance_to(point) >= min_gain;
		if (!around && (way != movable_way))
			return;

		smart_cover::hurdle				hurdle;
		if (!smart_cover::find_hurdle(Position(),point,jump_speed(),this,hurdle) || (!around && !hurdle.m_movable))
			return;

		// nobody jumps back at once, or tries again where he has given it up
		if (jumped_lately && (Fvector().lerp(hurdle.m_start,hurdle.m_finish,.5f).distance_to(Fvector().lerp(m_hurdle.m_start,m_hurdle.m_finish,.5f)) < same_distance))
			return;

		if (hurdle.m_finish.distance_to(grenade_position) < Position().distance_to(grenade_position))
			return;

		float const						jump_way = Position().distance_to(hurdle.m_start) + hurdle.m_start.distance_to(hurdle.m_finish) + hurdle.m_finish.distance_to(point);
		float const						gain = around ? way - jump_way : way;
		if ((gain < best_gain) || !movement().restrictions().accessible(hurdle.m_start) || !movement().restrictions().accessible(hurdle.m_finish))
			return;

		if (!hurdle.m_start.similar(Position()) && !straight(ai_location().level_vertex_id(),Position(),hurdle.m_start))
			return;

		if (!straight(graph.vertex_id(hurdle.m_finish),hurdle.m_finish,point))
			return;

		best_hurdle						= hurdle;
		best_gain						= gain;
		found							= true;
	};

	auto const							&path = movement().path();
	Fvector								position = Position();
	float								way = 0.f, next_way = way_step;
	for (u32 i = movement().detail().curr_travel_point_index() + 1, n = path.size(); (i < n) && (way < max_way); ) {
		Fvector const					&next = path[i].position;
		float const						distance = position.distance_to(next);
		if (way + distance >= next_way) {
			position.mad				(Fvector().sub(next,position).normalize(),next_way - way);
			way							= next_way;
			next_way					+= way_step;
			try_point					(position,way);
			continue;
		}

		position						= next;
		way								+= distance;
		if (++i == n)
			try_point					(position,way);
	}
	if (!found)
		return							(find_roll());

	if (!smart_cover::fits(best_hurdle,this))
		return							(false);

	m_hurdle							= best_hurdle;
	return								(true);
}

// the last metres to a cover, out of fire or away from a grenade
bool CAI_Stalker::find_roll							()
{
	static const float					max_way_factor = 1.1f;	// of the straight one

	const CCoverPoint					*cover = agent_manager().member().member(this).cover();
	if (!cover || (cover->level_vertex_id() != movement().level_dest_vertex_id()) || !can_roll())
		return							(false);

	if (!grenade() && (!under_fire() || !enemies_see_me()))
		return							(false);

	smart_cover::hurdle					hurdle;
	if	(
			(movement().detail().distance_to_target() > max_way_factor*Position().distance_to(cover->position())) ||
			!smart_cover::find_roll(Position(),cover->position(),movement().speed(),this,hurdle) ||
			!smart_cover::fits(hurdle,this)
		)
		return							(false);

	m_hurdle							= hurdle;
	return								(true);
}

// everybody slows down before a jump to the speed of the animation, but not the one who runs for his life
float CAI_Stalker::jump_speed						() const
{
	return								(movement().target_mental_state() == eMentalStatePanic ? movement().speed() : 0.f);
}

void CAI_Stalker::on_jump_completed					()
{
	m_last_jump_time					= Device.dwTimeGlobal;
	if (m_hurdle.m_motion == smart_cover::hurdle::eMotionRoll)
		m_last_roll_time				= Device.dwTimeGlobal;
}

float CAI_Stalker::best_cover_value					(const Fvector &position_to_cover_from)
{
	m_ce_best->setup					(position_to_cover_from,MIN_SUITABLE_ENEMY_DISTANCE,170.f,MIN_SUITABLE_ENEMY_DISTANCE);
	m_ce_best->initialize				(Position(),true);
	// comrades come and go, he does not leave the place that he has for that
	m_ce_best->evaluate					(m_best_cover,agent_manager().location().danger(m_best_cover,this));
	return								(m_ce_best->best_value());
}

// he forgets the cover, otherwise the evaluator takes the last one again even if it is far
void CAI_Stalker::best_cover_invalidate				()
{
	if (m_best_cover) {
		m_left_cover_position			= m_best_cover->position();
		m_left_cover_time				= Device.dwTimeGlobal;
	}

	on_best_cover_changed				(0,m_best_cover);
	m_best_cover						= 0;
	m_best_cover_actual					= false;
	m_can_kill_member_time				= Device.dwTimeGlobal;	// at another place he waits for his friends anew
	m_ce_best->setup					(Position(),0.f,0.f);
	m_ce_best->initialize				(Position(),true);
	m_ce_best->invalidate				();
}

// The one whose weapon is good only near the enemy does not stay far away. A novice runs to the next cover at once, the others wait there till the enemy has no time for him, but not for ever
bool CAI_Stalker::can_come_closer					() const
{
	static const u32					min_interval = 1500;
	static const float					max_wait_time = 7000.f;	// of the most experienced

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (!enemy || !enemy->human_being() || !comes_closer(memory().memory_position(enemy)) || under_fire() || limps() || hardly_stands() || outmatched() || !agent_manager().plan().can_advance())
		return							(false);

	return								(Device.dwTimeGlobal >= m_last_advance_time + min_interval + (enemy_distracted() ? 0 : iFloor(rank_cover()*max_wait_time)));
}

void CAI_Stalker::best_cover_can_try_advance		()
{
	if (!m_best_cover_actual)
		return;

	const CEntityAlive					*enemy = memory().enemy().selected();
	if (enemy && comes_closer(memory().memory_position(enemy))) {
		if (!can_come_closer() || !ready_to_detour())
			return;

		// if there is no better place, he stays
		m_last_advance_time				= Device.dwTimeGlobal;
		m_best_cover_actual				= false;
		Msg								("PROBE_RANGE %d rank %d looks for a place nearer to the enemy, %.1f m, distracted %d",ID(),Rank(),memory().memory_position(enemy).distance_to(Position()),enemy_distracted()); // PROBE
		return;
	}

	if (m_best_cover_advance_cover == m_best_cover)
		return;

	m_best_cover_can_try_advance		= true;
}

// it is only a step aside, somebody sees him there too
bool CAI_Stalker::best_cover_exposed				() const
{
	return								(m_best_cover && (m_best_loophole_cover == m_best_cover) && m_best_loophole.m_exposed_count);
}

void CAI_Stalker::update_best_cover_actuality		(const Fvector &position_to_cover_from)
{
	if (!m_best_cover_actual)
		return;

	if (!m_best_cover || lies_in_wait())
		return;

	if (m_best_cover->position().distance_to_sqr(position_to_cover_from) < _sqr(MIN_SUITABLE_ENEMY_DISTANCE)) {
		m_best_cover_actual				= false;
		return;
	}

	// beasts are somewhere else in a moment, he looks for a better place again as soon as he stands
	if (can_use_monster_covers(position_to_cover_from)) {
		if (brain().affect_cover())
			m_best_cover_actual			= false;
		return;
	}

	// rays know more about a place than the level graph does
	if (can_use_smart_covers() && (m_best_loophole_cover == m_best_cover)) {
		// somebody has come round, or there is no wall any more
		if (m_best_loophole.exposed_count(get_enemy_positions(*this),this) > m_best_loophole.m_exposed_count) {
			m_best_cover_actual			= false;
			return;
		}
	}
	else if (best_cover_value(position_to_cover_from) >= m_best_cover_value + 1.f) {
		m_best_cover_actual				= false;
		return;
	}

//	if (cover_value >= 1.5f*m_best_cover_value) {
//		m_best_cover_actual				= false;
//		Msg								("* [%6d][%s] cover became too bad2",Device.dwTimeGlobal,*cName());
//		return;
//	}

	// from the place where he has come he looks once more, there may be a way farther round the enemy; not while he is fired at
	if (!m_best_cover_can_try_advance || under_fire())
		return;

	if (m_best_cover_advance_cover == m_best_cover)
		return;

	m_best_cover_advance_cover			= m_best_cover;
	m_best_cover_can_try_advance		= false;

#ifdef _DEBUG
//	Msg									("* [%6d][%s] advance search performed",Device.dwTimeGlobal,*cName());
#endif
#ifdef _DEBUG
	++g_advance_search_count;
#endif
	m_best_cover_actual					= false;
}

const CCoverPoint *CAI_Stalker::best_cover			(const Fvector &position_to_cover_from)
{
	update_best_cover_actuality			(position_to_cover_from);

	if (m_best_cover_actual)
		return							(m_best_cover);

	m_best_cover_actual					= true;

	const CCoverPoint					*best_cover = find_best_cover(position_to_cover_from);
	if (memory().enemy().selected() && memory().enemy().selected()->human_being()) { SRange const range = this->range(); static LPCSTR const lines[] = {"back","middle","front"}; Msg("PROBE_RANGE %d rank %d %s (%s, %s line) enemy %.1f m off, wants %.1f / %.1f / %.1f : %s, %s %.1f m from him",ID(),Rank(),best_weapon() ? *best_weapon()->object().cNameSect() : "-",range_style().m_name,lines[range_style().m_line],position_to_cover_from.distance_to(Position()),range.m_min,range.m_best,range.m_max,comes_closer(position_to_cover_from) ? "comes closer" : (keeps_away(position_to_cover_from) ? "keeps away" : "fights here"),best_cover == m_best_cover ? "stays" : "goes to a place",best_cover ? best_cover->position().distance_to(position_to_cover_from) : -1.f); } // PROBE
	if (best_cover != m_best_cover) {
		on_best_cover_changed			(best_cover,m_best_cover);
		m_best_cover					= best_cover;
		m_best_cover_advance_cover		= 0;
		m_best_cover_can_try_advance	= false;
	}
	m_best_cover_value					= m_best_cover ? best_cover_value(position_to_cover_from) : flt_max;

	return								(m_best_cover);
}

void CAI_Stalker::on_restrictions_change			()
{
	inherited::on_restrictions_change	();
	m_best_cover_actual					= false;
#ifdef _DEBUG
	Msg									("* [%6d][%s] on_restrictions_change",Device.dwTimeGlobal,*cName());
#endif
}

void CAI_Stalker::on_enemy_change					(const CEntityAlive *enemy)
{
	inherited::on_enemy_change			(enemy);
	m_item_actuality					= false;
	m_best_cover_actual					= false;
	// another fight, what he thought of the last one does not count
	if (!enemy)
		m_stance						= eStanceHold;
#ifdef _DEBUG
//	Msg									("* [%6d][%s] on_enemy_change",Device.dwTimeGlobal,*cName());
#endif
}

void CAI_Stalker::on_danger_location_add			(const CDangerLocation &location)
{
	if (!m_best_cover)
		return;

	if (m_best_cover->position().distance_to_sqr(location.position()) <= _sqr(location.m_radius)) {
#ifdef _DEBUG
//		Msg								("* [%6d][%s] on_danger_add",Device.dwTimeGlobal,*cName());
#endif
		m_best_cover_actual				= false;
	}
}

void CAI_Stalker::on_danger_location_remove			(const CDangerLocation &location)
{
	if (!m_best_cover) {
		if (Position().distance_to_sqr(location.position()) <= _sqr(location.m_radius)) {
#ifdef _DEBUG
//			Msg							("* [%6d][%s] on_danger_remove",Device.dwTimeGlobal,*cName());
#endif
			m_best_cover_actual			= false;
		}

		return;
	}

	if (m_best_cover->position().distance_to_sqr(location.position()) <= _sqr(location.m_radius)) {
#ifdef _DEBUG
//		Msg								("* [%6d][%s] on_danger_remove",Device.dwTimeGlobal,*cName());
#endif
		m_best_cover_actual				= false;
	}
}

void CAI_Stalker::on_cover_blocked					(const CCoverPoint *cover)
{
#ifdef _DEBUG
//	Msg									("* [%6d][%s] cover is blocked",Device.dwTimeGlobal,*cName());
#endif
	m_best_cover_actual					= false;
}
