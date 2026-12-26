////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_misc.cpp
//	Created 	: 27.02.2003
//  Modified 	: 27.02.2003
//	Author		: Dmitriy Iassenev
//	Description : Miscellaneous functions for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "ai_stalker.h"
#include "ai_stalker_space.h"
#include "../../bolt.h"
#include "../../inventory.h"
#include "../../character_info.h"
#include "../../relation_registry.h"
#include "../../memory_manager.h"
#include "../../item_manager.h"
#include "../../stalker_movement_manager.h"
#include "../../explosive.h"
#include "../../agent_manager.h"
#include "../../agent_member_manager.h"
#include "../../agent_explosive_manager.h"
#include "../../agent_location_manager.h"
#include "../../danger_object_location.h"
#include "../../member_order.h"
#include "../../level.h"
#include "../../sound_player.h"
#include "../../enemy_manager.h"
#include "../../danger_manager.h"
#include "../../visual_memory_manager.h"
#include "../../agent_enemy_manager.h"
#include "../../missile.h"
#include "../../CustomRocket.h"
#include "../../ExplosiveItem.h"
#include "../../phworld.h"
#include "../../trajectories.h"

const u32 TOLLS_INTERVAL					= 2000;
const u32 TOLLS_MAX_INTERVAL				= 8000;
const float MEMBER_DEATH_DISTANCE			= 10.f;
const u32 GRENADE_INTERVAL					= 0*1000;
const float FRIENDLY_GRENADE_ALARM_DIST		= 5.f;
const u32 DANGER_INFINITE_INTERVAL			= 60000000;
const float DANGER_EXPLOSIVE_DISTANCE		= 10.f;
const float GRENADE_MIN_FLIGHT_SPEED		= 2.f;		// a slower one rolls and stops soon
const float GRENADE_MAX_FLIGHT_TIME			= 3.f;
const float GRENADE_UNKNOWN_TIME			= 1.5f;		// of one that goes off when it hits something
const float GRENADE_TIME_ERROR				= 1.5f;		// by rank_grenade
const float GRENADE_MIN_PATIENCE			= 1.f;		// by rank_grenade, he waits so long for one that does not go off
const float GRENADE_MAX_PATIENCE			= 3.f;
const float GRENADE_REST_TIME				= 3.f;		// one from a launcher has flown and hit something by then
const float GRENADE_RADIUS_MARGIN			= 3.f;

// seconds till it goes off
static float calc_grenade_time		(const CObject *grenade)
{
	// a barrel that burns
	if (const CExplosiveItem *thing = smart_cast<const CExplosiveItem*>(grenade))
		return			(const_cast<CExplosiveItem*>(thing)->Time());

	const CMissile		*missile = smart_cast<const CMissile*>(grenade);
	return				(missile && (missile->destroy_time() != u32(-1)) ? float(s32(missile->destroy_time() - Device.dwTimeGlobal))/1000.f : GRENADE_UNKNOWN_TIME);
}

// where it lies or will fall
static Fvector calc_grenade_position	(const CObject *grenade)
{
	CPhysicsShellHolder	*object = smart_cast<CPhysicsShellHolder*>(const_cast<CObject*>(grenade));
	float const			time = _min(calc_grenade_time(grenade),GRENADE_MAX_FLIGHT_TIME);
	Fvector				velocity;
	object->PHGetLinearVell	(velocity);
	if ((velocity.magnitude() < GRENADE_MIN_FLIGHT_SPEED) || (time <= EPS_L))
		return			(object->Position());

	Fvector				result = Fvector().mad(object->Position(),velocity,time);
	result.y			-= .5f*ph_world->Gravity()*_sqr(time);
	Fvector const		finish = result;
	collide::rq_results	storage;
	trajectory_intersects_geometry	(time,object->Position(),finish,velocity,result,object,0,storage,0,0,Fvector().set(0.f,0.f,0.f));
	return				(result);
}

static float calc_grenade_radius	(const CObject *grenade)
{
	return				(smart_cast<const CExplosive*>(grenade)->DangerRadius() + GRENADE_RADIUS_MARGIN);
}

// a grenade finds him all attention at 0 and dozing at 1, it is the same for the two of them all the time
static float grenade_inattention	(const CAI_Stalker &stalker, const CObject *grenade)
{
	CRandom				random(s32(u32(stalker.ID())*73856093 ^ u32(grenade->ID())*19349663));
	return				(random.randF());
}

bool CAI_Stalker::useful		(const CItemManager *manager, const CGameObject *object) const
{
	const CExplosive	*explosive = smart_cast<const CExplosive*>(object);

	if (explosive && (explosive->CurrentParentID() == 0xffff) && smart_cast<const CInventoryItem*>(object))
		remember_explosive_thing	(*object);

	if (explosive && (explosive->CurrentParentID() != 0xffff)) {
		agent_manager().explosive().register_explosive(explosive,object);
		CEntityAlive			*entity_alive = smart_cast<CEntityAlive*>(Level().Objects.net_Find(explosive->CurrentParentID()));
		// friends say what they throw
		if (entity_alive && (!explosive->IsSmoke() || is_relation_enemy(entity_alive)))
			notice_grenade		(entity_alive,object);
	}

	if (!memory().item().useful(object))
		return			(false);

	const CInventoryItem *inventory_item = smart_cast<const CInventoryItem*>(object);
	if (!inventory_item || !inventory_item->useful_for_NPC())
		return			(false);

	if (!const_cast<CAI_Stalker*>(this)->can_take(inventory_item))
		return			(false);

	const CBolt			*bolt = smart_cast<const CBolt*>(object);
	if (bolt)
		return			(false);

	CInventory			*inventory_non_const = const_cast<CInventory*>(&inventory());
	CInventoryItem		*inventory_item_non_const = const_cast<CInventoryItem*>(inventory_item);
	if (!inventory_non_const->CanTakeItem(inventory_item_non_const))
		return			(false);

	return				(true);
}

float CAI_Stalker::evaluate		(const CItemManager *manager, const CGameObject *object) const
{
	float				distance = Position().distance_to_sqr(object->Position());
	distance			= !fis_zero(distance) ? distance : EPS_L;
	return				(distance);
}

bool CAI_Stalker::useful		(const CEnemyManager *manager, const CEntityAlive *object) const
{
	if (!agent_manager().enemy().useful_enemy(object,this))
		return			(false);

	return				(memory().enemy().useful(object));
}

// nobody leaves his place because of a grenade that is far, or of a round that has fallen out of a launcher
bool CAI_Stalker::useful		(const CDangerManager *manager, const CDangerObject &object) const
{
	const CObject		*grenade = object.dependent_object();
	const CCustomRocket	*rocket = smart_cast<const CCustomRocket*>(grenade);
	if (grenade && ((rocket && !rocket->m_bLaunched) || (Position().distance_to(calc_grenade_position(grenade)) > calc_grenade_radius(grenade))))
		return			(false);

	return				(inherited::useful(manager,object));
}

ALife::ERelationType CAI_Stalker::tfGetRelationType	(const CEntityAlive *tpEntityAlive) const
{
	const CInventoryOwner* pOtherIO = smart_cast<const CInventoryOwner*>(tpEntityAlive);
	
	ALife::ERelationType relation = ALife::eRelationTypeDummy;
		
	if(pOtherIO && !(const_cast<CEntityAlive*>(tpEntityAlive)->cast_base_monster()))
		relation = RELATION_REGISTRY().GetRelationType(static_cast<const CInventoryOwner*>(this), pOtherIO);
	
	if(ALife::eRelationTypeDummy != relation)
		return relation;
	else
		return inherited::tfGetRelationType(tpEntityAlive);
}

// the more he dozes, the greater the folly. The one who has not noticed a grenade himself and is told of it does what he should
StalkerSpace::EGrenadeMistake CAI_Stalker::grenade_mistake	(const CObject *grenade) const
{
	if (!grenade)
		return					(StalkerSpace::eGrenadeMistakeNone);

	float						attention = 1.f - grenade_inattention(*this,grenade);
	for (u32 i = 0; i < StalkerSpace::eGrenadeMistakeNone; ++i) {
		attention				-= m_fRankGrenadeMistakes[i];
		if (attention < 0.f)
			return				(StalkerSpace::EGrenadeMistake(i));
	}
	return						(StalkerSpace::eGrenadeMistakeNone);
}

// it becomes a danger to him a moment later, he who is on the alert already needs no time
void CAI_Stalker::notice_grenade		(const CEntityAlive *initiator, const CGameObject *grenade) const
{
	float						delay = m_grenade_min_delay + (m_grenade_max_delay - m_grenade_min_delay)*grenade_inattention(*this,grenade);
	u32							time = Device.dwTimeGlobal + iFloor(rank_delay()*delay);
	for (const CDangerObject &object : memory().danger().objects())
		if (object.type() == CDangerObject::eDangerTypeGrenade)
			time				= object.dependent_object() == grenade ? object.time() : _min(time,_max(object.time(),Device.dwTimeGlobal));

	memory().danger().add		(CDangerObject(initiator,grenade->Position(),time,CDangerObject::eDangerTypeGrenade,CDangerObject::eDangerPerceiveTypeVisual,grenade));
}

// that he knows of and that has not gone off yet
const CObject *CAI_Stalker::grenade		() const
{
	const CDangerObject			*danger = memory().danger().selected();
	return						(danger ? danger->dependent_object() : 0);
}

// where it lies or will fall
Fvector CAI_Stalker::grenade_position	() const
{
	return						(calc_grenade_position(grenade()));
}

// seconds till it goes off as he thinks, a novice does not count them
float CAI_Stalker::grenade_time			() const
{
	return						(calc_grenade_time(grenade()) + GRENADE_TIME_ERROR*(1.f - rank_grenade()));
}

// farther nobody is afraid of it
float CAI_Stalker::grenade_radius		() const
{
	return						(calc_grenade_radius(grenade()));
}

// it should have gone off long ago, the experienced understand it sooner. One that goes off when it hits something has no clock
bool CAI_Stalker::believes_in_grenade	() const
{
	if (smart_cast<const CExplosive*>(grenade())->IsExploding())
		return					(true);

	float const					patience = GRENADE_MIN_PATIENCE + (GRENADE_MAX_PATIENCE - GRENADE_MIN_PATIENCE)*(1.f - rank_grenade());
	const CMissile				*missile = smart_cast<const CMissile*>(grenade());
	if (missile && (missile->destroy_time() != u32(-1)))
		return					(calc_grenade_time(missile) > -patience);

	return						(Device.dwTimeGlobal < memory().danger().selected()->time() + iFloor(1000.f*(GRENADE_REST_TIME + patience)));
}

// somebody near cries of it now
bool CAI_Stalker::hears_grenade_alarm	() const
{
	for (const CAI_Stalker *comrade : comrades())
		if (comrade->sound().active_sound_type(u32(StalkerSpace::eStalkerSoundMaskGrenadeAlarm)) && (Position().distance_to(comrade->Position()) < grenade_alarm_distance()))
			return				(true);
	return						(false);
}

void CAI_Stalker::react_on_grenades		()
{
	// he looks for a cover away from it, those who do not know of it stay in theirs
	const CDangerObject			*danger = memory().danger().selected();
	if (danger && danger->dependent_object())
		agent_manager().location().add	(
			xr_new<CDangerObjectLocation>(
				smart_cast<const CGameObject*>(danger->dependent_object()),
				Device.dwTimeGlobal,
				DANGER_INFINITE_INTERVAL,
				DANGER_EXPLOSIVE_DISTANCE,
				agent_manager().member().mask(this)
			)
		);

	CMemberOrder::CGrenadeReaction	&reaction = agent_manager().member().member(this).grenade_reaction();
	if (!reaction.m_processing)
		return;

	if (Device.dwTimeGlobal < reaction.m_time + GRENADE_INTERVAL)
		return;

//	u32							interval = AFTER_GRENADE_DESTROYED_INTERVAL;
	const CMissile				*missile = smart_cast<const CMissile*>(reaction.m_grenade);
//	if (missile && (missile->destroy_time() > Device.dwTimeGlobal))
//		interval				= missile->destroy_time() - Device.dwTimeGlobal + AFTER_GRENADE_DESTROYED_INTERVAL;
//	m_object->agent_manager().add_danger_location(reaction.m_game_object->Position(),Device.dwTimeGlobal,interval,GRENADE_RADIUS);

	if (missile && agent_manager().member().group_behaviour()) {
//		Msg						("%6d : Stalker %s : grenade reaction",Device.dwTimeGlobal,*m_object->cName());
		CEntityAlive			*initiator = smart_cast<CEntityAlive*>(Level().Objects.net_Find(reaction.m_grenade->CurrentParentID()));
		// it saves their lives and does not wait for anybody's silence. Not every faction has words for a grenade of their own
		bool const				enemy = initiator && is_relation_enemy(initiator);
		bool const				near_friend = !enemy && (missile->Position().distance_to(Position()) < FRIENDLY_GRENADE_ALARM_DIST);
		if (enemy || (near_friend && !sound().play(StalkerSpace::eStalkerSoundFriendlyGrenadeAlarm)))
			sound().play		(StalkerSpace::eStalkerSoundGrenadeAlarm);
		if (enemy || near_friend) Msg("PROBE_CRY %d (%s) rank %d : %s grenade, %.1f m off",ID(),*CharacterInfo().Community().id(),Rank(),enemy ? "enemy" : "friendly",missile->Position().distance_to(Position())); // PROBE
	}

	reaction.clear				();
}

void CAI_Stalker::react_on_member_death	()
{
	CMemberOrder::CMemberDeathReaction	&reaction = agent_manager().member().member(this).member_death_reaction();
	if (!reaction.m_processing)
		return;

	if (Device.dwTimeGlobal < reaction.m_time + TOLLS_INTERVAL)
		return;

	// he waits until the others are silent, but it is no news after some time
	bool const					news = Device.dwTimeGlobal < reaction.m_time + TOLLS_MAX_INTERVAL;
	bool const					wounded = reaction.m_member && reaction.m_member->g_Alive();
	if (news && agent_manager().member().group_behaviour() && !agent_manager().member().cry_info_phrase(this,wounded ? StalkerSpace::eStalkerSoundWounded : StalkerSpace::eStalkerSoundTolls))
		return;

	reaction.clear				();
}

// he need not look at a man who falls beside him
bool CAI_Stalker::member_death_noticed	(const CAI_Stalker *member) const
{
	return						(
		(member->Position().distance_to_sqr(Position()) <= _sqr(MEMBER_DEATH_DISTANCE)) ||
		memory().visual().visible_now(member)
	);
}

u32 CAI_Stalker::last_member_death_time	() const
{
	u32							result = 0;
	for (const MemorySpace::CVisibleObject &object : memory().visual().objects()) {
		const CAI_Stalker		*member = smart_cast<const CAI_Stalker*>(object.m_object);
		if (!member || member->g_Alive())
			continue;

		if ((member->g_Team() != g_Team()) || (member->g_Squad() != g_Squad()) || (member->g_Group() != g_Group()))
			continue;

		if (member_death_noticed(member))
			result				= _max(result,member->GetLevelDeathTime());
	}
	return						(result);
}

void CAI_Stalker::process_enemies		()
{
	if (memory().enemy().selected())
		return;

	typedef MemorySpace::squad_mask_type	squad_mask_type;
	typedef CVisualMemoryManager::VISIBLES	VISIBLES;

	bool						found = false;
	squad_mask_type				mask = memory().visual().mask();
	VISIBLES::const_iterator	I = memory().visual().objects().begin();
	VISIBLES::const_iterator	E = memory().visual().objects().end();
	for ( ; I != E; ++I) {
		if (!(*I).visible(mask))
			continue;

		const CAI_Stalker		*member = smart_cast<const CAI_Stalker*>((*I).m_object);
		if (!member)
			continue;

		if (is_relation_enemy(member))
			continue;

		if (!member->g_Alive())
			continue;

		if (!member->memory().enemy().selected()) {
			// he cries if it is a grenade, see CStalkerSoundDataVisitor
			const CDangerObject	*danger = member->memory().danger().selected();
			if (!memory().danger().selected() && danger && !danger->dependent_object())
				memory().danger().add(*danger);
			continue;
		}

		memory().make_object_visible_somewhen	(member->memory().enemy().selected());
		found					= true;
		break;
	}
}
