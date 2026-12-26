////////////////////////////////////////////////////////////////////////////
//	Module 		: memory_manager.cpp
//	Created 	: 02.10.2001
//  Modified 	: 19.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Memory manager
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "memory_manager.h"
#include "visual_memory_manager.h"
#include "sound_memory_manager.h"
#include "hit_memory_manager.h"
#include "enemy_manager.h"
#include "item_manager.h"
#include "danger_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/stalker/ai_stalker_impl.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "memory_space_impl.h"
#include "ai_object_location.h"
#include "level_graph.h"
#include "profiler.h"
#include "agent_enemy_manager.h"

CMemoryManager::CMemoryManager		(CEntityAlive *entity_alive, CSound_UserDataVisitor *visitor)
{
	VERIFY				(entity_alive);
	m_object			= smart_cast<CCustomMonster*>(entity_alive);
	m_stalker			= smart_cast<CAI_Stalker*>(m_object);

	if (m_stalker)
		m_visual		= xr_new<CVisualMemoryManager>(m_stalker);
	else
		m_visual		= xr_new<CVisualMemoryManager>(m_object);

	m_sound				= xr_new<CSoundMemoryManager>	(m_object, m_stalker, visitor);
	m_hit				= xr_new<CHitMemoryManager>		(m_object, m_stalker);
	m_enemy				= xr_new<CEnemyManager>			(m_object);
	m_item				= xr_new<CItemManager>			(m_object);
	m_danger			= xr_new<CDangerManager>		(m_object);
}

CMemoryManager::~CMemoryManager		()
{
	xr_delete			(m_visual);
	xr_delete			(m_sound);
	xr_delete			(m_hit);
	xr_delete			(m_enemy);
	xr_delete			(m_item);
	xr_delete			(m_danger);
}

void CMemoryManager::Load			(LPCSTR section)
{
	sound().Load		(section);
	hit().Load			(section);
	enemy().Load		(section);
	item().Load			(section);
	danger().Load		(section);
}

void CMemoryManager::reinit			()
{
	visual().reinit		();
	sound().reinit		();
	hit().reinit		();
	enemy().reinit		();
	item().reinit		();
	danger().reinit		();
	m_known_places.clear	();
}

void CMemoryManager::reload			(LPCSTR section)
{
	visual().reload		(section);
	sound().reload		(section);
	hit().reload		(section);
	enemy().reload		(section);
	item().reload		(section);
	danger().reload		(section);
}

#ifdef _DEBUG
extern bool g_enemy_manager_second_update;
#endif // _DEBUG

void CMemoryManager::update_enemies	(const bool &registered_in_combat)
{
#ifdef _DEBUG
	g_enemy_manager_second_update	= false;
#endif // _DEBUG
	enemy().update		();

	if	(
			m_stalker && 
			(
				!enemy().selected() || 
				(
					smart_cast<const CAI_Stalker*>(enemy().selected()) && 
					smart_cast<const CAI_Stalker*>(enemy().selected())->helpless()
				)
			) &&
			registered_in_combat
		)
	{
		m_stalker->agent_manager().enemy().distribute_enemies	();

		if (visual().enabled())
			update		(visual().objects(),true);

		update			(sound().objects(),true);
		update			(hit().objects(),true);

#ifdef _DEBUG
		g_enemy_manager_second_update	= true;
#endif // _DEBUG
		enemy().update	();
	}
}

// The visual memory of a squad is one for all, but everybody has his own eyes : who does not see the enemy knows of him what he has heard from those who do,
// a place some metres beside him, and gets to know another one with the next cry. He has to find him there himself.
// When nobody sees him any more, in smoke or behind a wall, he hides somewhere there : everybody has a guess of his own, the longer ago it was, the wider
void CMemoryManager::update_known_places	()
{
	static const u32				s_lost_time = 1500;			// so long he knows where the one has gone whom he has just seen
	static const u32				s_cry_time = 3000, s_guess_time = 8000;
	static const float				s_hide_speed = 1.5f, s_max_hide_error = 12.f;	// metres in a second, he does not run all the time
	static const float				s_error_factor = .15f, s_min_error = 1.5f, s_max_error = 6.f;	// of the distance, for a man of the middle rank

	if (!visual().enabled() || !m_object->g_Alive())
		return;

	squad_mask_type const			mask = m_stalker->agent_manager().member().mask(m_stalker);
	for (const CVisibleObject &seen : visual().objects()) {
		const CEntityAlive			*enemy = smart_cast<const CEntityAlive*>(seen.m_object);
		if (!enemy || !seen.m_enabled || !seen.m_squad_mask.test(mask) || !m_object->is_relation_enemy(enemy))
			continue;

		auto						place = std::find_if(m_known_places.begin(),m_known_places.end(),[enemy](const CKnownPlace &known) { return (known.m_id == enemy->ID()); });
		bool const					is_new = place == m_known_places.end();
		if (is_new) {
			CKnownPlace const		known = { enemy->ID(), seen.m_object_params.m_position, seen.m_object_params.m_level_vertex_id, 0, 0 };
			m_known_places.push_back(known);
			place					= m_known_places.end() - 1;
		}

		if (seen.visible(mask))
			place->m_seen_time		= Device.dwTimeGlobal;

		if (place->m_seen_time && (Device.dwTimeGlobal < place->m_seen_time + s_lost_time)) {
			place->m_position		= seen.m_object_params.m_position;
			place->m_level_vertex_id	= seen.m_object_params.m_level_vertex_id;
			place->m_time			= Device.dwTimeGlobal;
			continue;
		}

		bool const					hides = Device.dwTimeGlobal > seen.m_level_time + s_lost_time;
		bool const					own_sight = place->m_seen_time && (place->m_time < place->m_seen_time + s_lost_time);	// he goes by what he has seen himself
		if (!is_new && (Device.dwTimeGlobal < place->m_time + (hides ? (own_sight ? s_lost_time : s_guess_time) : s_cry_time)))
			continue;

		bool						heard = hides;
		CAgentMemberManager::for_each_team_member(m_stalker->g_Team(),[&](const CMemberOrder &order) {
			const CAI_Stalker		&comrade = order.object();
			heard					= heard || ((&comrade != m_stalker) && comrade.g_Alive() && comrade.memory().visual().visible_now(enemy) &&
				(comrade.CharacterInfo().Community().index() == m_stalker->CharacterInfo().Community().index()) &&
				m_stalker->hears(comrade));
		});
		if (!is_new && !heard)
			continue;

		const CLevelGraph			&graph = ai().level_graph();
		Fvector const				&position = seen.m_object_params.m_position;
		u32 const					vertex_id = seen.m_object_params.m_level_vertex_id;
		float const					error = m_stalker->rank_delay()*(
			hides ?
			clampr(s_hide_speed*float(Device.dwTimeGlobal - seen.m_level_time)/1000.f,s_min_error,s_max_hide_error) :
			clampr(s_error_factor*m_stalker->Position().distance_to(position),s_min_error,s_max_error)*(heard ? 1.f : 2.f)
		);
		place->m_position			= position;
		place->m_level_vertex_id	= vertex_id;
		place->m_time				= Device.dwTimeGlobal;
		for (u32 i = 0; (i < 6) && graph.valid_vertex_id(vertex_id); ++i) {
			Fvector					about = Fvector().setHP(::Random.randF(PI_MUL_2),0.f).mul(error*::Random.randF(.5f,1.f)).add(position);
			u32 const				about_id = graph.check_position_in_direction(vertex_id,position,about);
			if (!graph.valid_vertex_id(about_id))
				continue;

			about.y					+= graph.vertex_plane_y(about_id,about.x,about.z) - graph.vertex_plane_y(vertex_id,position.x,position.z);
			place->m_position		= about;
			place->m_level_vertex_id	= about_id;
			break;
		}
		Msg("PROBE_KNOWS %d rank %d of %d : %s, %.1f m beside him, %.1f m away", m_stalker->ID(), m_stalker->Rank(), enemy->ID(), hides ? "he hides somewhere there" : (heard ? "has heard" : "only that he is there"), place->m_position.distance_to(enemy->Position()), m_stalker->Position().distance_to(enemy->Position())); // PROBE
	}
}

u32 CMemoryManager::own_seen_time		(const CObject *object) const
{
	for (const CKnownPlace &place : m_known_places)
		if (place.m_id == object->ID())
			return					(place.m_seen_time);

	return							(0);
}

const CMemoryManager::CKnownPlace *CMemoryManager::known_place	(const CVisibleObject &seen) const
{
	if (!m_stalker || seen.visible(m_stalker->agent_manager().member().mask(m_stalker)))
		return						(0);

	for (const CKnownPlace &place : m_known_places)
		if (place.m_id == seen.m_object->ID())
			return					(&place);

	return							(0);
}

void CMemoryManager::update			(float time_delta)
{
	START_PROFILE("Memory Manager")

	visual().update		(time_delta);
	sound().update		();
	hit().update		();
	if (m_stalker)
		update_known_places	();
	
	bool				registered_in_combat = false;
	if (m_stalker)
		registered_in_combat	= m_stalker->agent_manager().member().registered_in_combat(m_stalker);

	// update enemies and items
	enemy().reset		();
	item().reset		();

	if (visual().enabled())
		update			(visual().objects(),true);

	update				(sound().objects(),registered_in_combat ? true : false);
	update				(hit().objects(),registered_in_combat ? true : false);
	
	update_enemies		(registered_in_combat);
	item().update		();
	danger().update		();
	
	STOP_PROFILE
}

void CMemoryManager::enable			(const CObject *object, bool enable)
{
	visual().enable		(object,enable);
	sound().enable		(object,enable);
	hit().enable		(object,enable);
}

template <typename T>
void CMemoryManager::update			(const xr_vector<T> &objects, bool add_enemies)
{
	squad_mask_type					mask = m_stalker ? m_stalker->agent_manager().member().mask(m_stalker) : 0;
	xr_vector<T>::const_iterator	I = objects.begin();
	xr_vector<T>::const_iterator	E = objects.end();
	for ( ; I != E; ++I) {
		if (!(*I).m_enabled)
			continue;
		
		if (m_stalker && !(*I).m_squad_mask.test(mask))
			continue;

		danger().add				(*I);
		
		if (add_enemies) {
			const CEntityAlive		*entity_alive = smart_cast<const CEntityAlive*>((*I).m_object);
			if (entity_alive && enemy().add(entity_alive))
				continue;
		}

		const CAI_Stalker			*stalker = smart_cast<const CAI_Stalker*>((*I).m_object);
		if (m_stalker && stalker)
			continue;

		if ((*I).m_object)
			item().add				((*I).m_object);
	}
}

CMemoryInfo CMemoryManager::memory(const CObject *object) const
{
	CMemoryInfo						result;
	if (!this->object().g_Alive())
		return						(result);

	u32								level_time = 0;
	const CGameObject				*game_object = smart_cast<const CGameObject*>(object);
	VERIFY							(game_object);
	squad_mask_type					mask = m_stalker ? m_stalker->agent_manager().member().mask(m_stalker) : squad_mask_type(-1);

	{
		xr_vector<CVisibleObject>::const_iterator	I = std::find(visual().objects().begin(),visual().objects().end(),object_id(object));
		if (visual().objects().end() != I) {
			(CMemoryObject<CGameObject>&)result	= (CMemoryObject<CGameObject>&)(*I);
			result.visible						((*I).visible(mask));
			result.m_visual_info				= true;
			level_time							= (*I).m_level_time;
			VERIFY								(result.m_object);
			if (const CKnownPlace *place = known_place(*I)) {
				result.m_object_params.m_position			= place->m_position;
				result.m_object_params.m_level_vertex_id	= place->m_level_vertex_id;
			}
		}
	}

	{
		xr_vector<CSoundObject>::const_iterator	I = std::find(sound().objects().begin(),sound().objects().end(),object_id(object));
		if ((sound().objects().end() != I) && (level_time < (*I).m_level_time)) {
			(CMemoryObject<CGameObject>&)result = (CMemoryObject<CGameObject>&)(*I);
			result.m_sound_info						= true;
			level_time								= (*I).m_level_time;
			VERIFY									(result.m_object);
		}
	}
	
	{
		xr_vector<CHitObject>::const_iterator	I = std::find(hit().objects().begin(),hit().objects().end(),object_id(object));
		if ((hit().objects().end() != I) && (level_time < (*I).m_level_time)) {
			(CMemoryObject<CGameObject>&)result = (CMemoryObject<CGameObject>&)(*I);
			result.m_object							= game_object;
			result.m_hit_info						= true;
			VERIFY									(result.m_object);
		}
	}

	return		(result);
}

u32 CMemoryManager::memory_time(const CObject *object) const
{
	u32					result = 0;
	if (!this->object().g_Alive())
		return			(0);

	const CGameObject	*game_object = smart_cast<const CGameObject*>(object);
	VERIFY				(game_object);

	{
		xr_vector<CVisibleObject>::const_iterator	I = std::find(visual().objects().begin(),visual().objects().end(),object_id(object));
		if (visual().objects().end() != I)
			result		= (*I).m_level_time;
	}

	{
		xr_vector<CSoundObject>::const_iterator	I = std::find(sound().objects().begin(),sound().objects().end(),object_id(object));
		if ((sound().objects().end() != I) && (result < (*I).m_level_time))
			result		= (*I).m_level_time;
	}
	
	{
		xr_vector<CHitObject>::const_iterator	I = std::find(hit().objects().begin(),hit().objects().end(),object_id(object));
		if ((hit().objects().end() != I) && (result < (*I).m_level_time))
			result		= (*I).m_level_time;
	}

	return				(result);
}

Fvector CMemoryManager::memory_position	(const CObject *object) const
{
	u32					time = 0;
	Fvector				result = Fvector().set(0.f,0.f,0.f);
	if (!this->object().g_Alive())
		return			(result);

	const CGameObject	*game_object = smart_cast<const CGameObject*>(object);
	VERIFY				(game_object);

	{
		xr_vector<CVisibleObject>::const_iterator	I = std::find(visual().objects().begin(),visual().objects().end(),object_id(object));
		if (visual().objects().end() != I) {
			time		= (*I).m_level_time;
			const CKnownPlace	*place = known_place(*I);
			result		= place ? place->m_position : (*I).m_object_params.m_position;
		}
	}

	{
		xr_vector<CSoundObject>::const_iterator	I = std::find(sound().objects().begin(),sound().objects().end(),object_id(object));
		if ((sound().objects().end() != I) && (time < (*I).m_level_time)) {
			time		= (*I).m_level_time;
			result		= (*I).m_object_params.m_position;
		}
	}
	
	{
		xr_vector<CHitObject>::const_iterator	I = std::find(hit().objects().begin(),hit().objects().end(),object_id(object));
		if ((hit().objects().end() != I) && (time < (*I).m_level_time)) {
			time		= (*I).m_level_time;
			result		= (*I).m_object_params.m_position;
		}
	}

	return				(result);
}

void CMemoryManager::remove_links	(CObject *object)
{
	if (m_object->g_Alive()) {
		visual().remove_links	(object);
		sound().remove_links	(object);
		hit().remove_links		(object);
	}

	danger().remove_links		(object);
	enemy().remove_links		(object);
	item().remove_links			(object);
}

void CMemoryManager::on_restrictions_change	()
{
	if (!m_object->g_Alive())
		return;

//	danger().on_restrictions_change	();
//	enemy().on_restrictions_change	();
	item().on_restrictions_change	();
}

void CMemoryManager::make_object_visible_somewhen	(const CEntityAlive *enemy)
{
	squad_mask_type				mask = stalker().agent_manager().member().mask(&stalker());
	MemorySpace::CVisibleObject	*obj = visual().visible_object(enemy);
//	if (obj) {
//		Msg						("------------------------------------------------------");
//		Msg						("[%6d] make_object_visible_somewhen [%s] = %x",Device.dwTimeGlobal,*enemy->cName(),obj->m_squad_mask.get());
//	}
//	LogStackTrace				("-------------make_object_visible_somewhen-------------");
	bool						prev = obj ? obj->visible(mask) : false;
	visual().add_visible_object	(enemy,.001f,true);
	MemorySpace::CVisibleObject	*obj1 = object().memory().visual().visible_object(enemy);
//	if (obj1)
//		Msg						("[%6d] make_object_visible_somewhen [%s] = %x",Device.dwTimeGlobal,*enemy->cName(),obj1->m_squad_mask.get());
	obj1->visible				(mask,prev);
}

void CMemoryManager::save							(NET_Packet &packet) const
{
	visual().save				(packet);
	sound().save				(packet);
	hit().save					(packet);
	danger().save				(packet);
}

void CMemoryManager::load							(IReader &packet)
{
	visual().load				(packet);
	sound().load				(packet);
	hit().load					(packet);
	danger().load				(packet);
}

// we do this due to the limitation of client spawn manager
// should be revisited from the acrhitectural point of view
void CMemoryManager::on_requested_spawn				(CObject *object)
{
	visual().on_requested_spawn	(object);
	sound().on_requested_spawn	(object);
	hit().on_requested_spawn	(object);
}
