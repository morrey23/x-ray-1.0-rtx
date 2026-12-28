#include "pch_script.h"
#include "entity_alive.h"
#include "inventoryowner.h"
#include "inventory.h"
#include "physicsshell.h"
#include "../xrEngine/gamemtllib.h"
#include "phmovementcontrol.h"
#include "wound.h"
#include "xrmessages.h"
#include "level.h"
#include "../Include/xrRender/Kinematics.h"
#include "relation_registry.h"
#include "monster_community.h"
#include "entitycondition.h"
#include "script_game_object.h"
#include "hit.h"
#include "PHDestroyable.h"
#include "CharacterPhysicsSupport.h"
#include "script_callback_ex.h"
#include "game_object_space.h"
#include "material_manager.h"
#include "game_base_space.h"
#include "GamePersistent.h"
#include "animation_utils.h"
#include "BodyPiece.h"
#include "WeaponShotgun.h"
#include "Actor.h"
#include "../xrEngine/Environment.h"
#include "../xrEngine/Wind.h"
#include "loose_things.h"

#define SMALL_ENTITY_RADIUS		0.6f
#define BLOOD_VISIBLE_DISTANCE	100.f	// the renderer refuses marks that are farther
#define BLOOD_MAN_MASS			80.f
#define BLOOD_POOL_STEP			0.05f	// seconds between two sizes of a pool, the eye sees the steps of a longer one
#define BLOOD_POOL_REST_TIME	0.5f	// so long he has to lie still before it begins, and so often one whose pool is full is looked at
#define BLOOD_POOL_LEVEL		0.9f	// a floor steeper than 25 degrees keeps no pool
#define BLOOD_BURST_SPEED		1.5f	// so the shot carries its particles on, if they take any of it
#define TWITCH_SHARE				.4f		// of the dead whose nerves do not know it yet
#define FLIES_LOOK_PERIOD		.5f
#define FLIES_BACK_TIME			8.f		// they have been scared
#define FLIES_DISTANCE			35.f	// farther nobody sees them
#define FLIES_FEAR_DISTANCE		1.3f
#define FLIES_WIND				12.f	// metres in a second that carry them away, a clear day has gusts of 8
#define BITE_LUMP_SHARE			.3f		// of all the bites
#define BITE_LIMB_SHARE			.05f
#define LIMB_CARRY_TIME			30000	// at most, then the beast lets it fall wherever it is
#define BLOOD_BLAST_MARKS		3		// so many times more of them than a shot leaves, to all sides
#define BLOOD_BLAST_DISTANCE	2.f		// and so many times farther
#define BLOOD_TEAR_IMPULSE		100.f	// of a blast that throws the pieces of a body as far as they usually fly
#define BLOOD_MARKS_SECT		"bloody_marks"

//отметки крови на стенах 
FactoryPtr<IWallMarkArray>* CEntityAlive::m_pBloodMarksVector = NULL;
float CEntityAlive::m_fBloodMarkSizeMin = 0.f;
float CEntityAlive::m_fBloodMarkSizeMax = 0.f;
float CEntityAlive::m_fBloodMarkDistance = 0.f;
float CEntityAlive::m_fNominalHit = 0.f;

float CEntityAlive::m_fBloodAmount = 1.f;
u32	  CEntityAlive::m_dwBloodLimit = 30;
u32	  CEntityAlive::m_dwBloodLimitAll = 120;

CEntityAlive::SBloodSplash CEntityAlive::m_BloodSplashes[eSplashCount];
FactoryPtr<IWallMarkArray>* CEntityAlive::m_pBloodSplashVector = NULL;
u32	  CEntityAlive::m_dwBloodSplashMarksMax = 0;
u32	  CEntityAlive::m_dwBloodSplashBurstsMax = 0;
float CEntityAlive::m_fBloodSplashDistance = 0.f;
Fvector2 CEntityAlive::m_BloodSplashNear = {0.f, 1.f};
float CEntityAlive::m_fMaxHit = 0.f;

LPCSTR CEntityAlive::m_szBodyPieces = NULL;
LPCSTR CEntityAlive::m_szBodyPieceDrop = NULL;
u32	  CEntityAlive::m_dwBodyPiecesMax = 0;
float CEntityAlive::m_fBodyPieceDrops = 0.f;
float CEntityAlive::m_fTearHit = 0.f;
LPCSTR CEntityAlive::m_szTearBones = NULL;
u32	  CEntityAlive::m_dwTearLimbsMax = 0;
Fvector2 CEntityAlive::m_TearShots = {0.f, 0.f};
float CEntityAlive::m_fStumpTime = 0.f;
LPCSTR CEntityAlive::m_szFlies = NULL;
LPCSTR CEntityAlive::m_szFliesSounds = NULL;
float CEntityAlive::m_fFliesTime = 0.f;

//капание крови
FactoryPtr<IWallMarkArray>* CEntityAlive::m_pBloodDropsVector = NULL;
float CEntityAlive::m_fStartBloodWoundSize = 0.3f;
float CEntityAlive::m_fStopBloodWoundSize = 0.1f;
float CEntityAlive::m_fBloodDropSize = 0.03f;

FactoryPtr<IWallMarkArray>* CEntityAlive::m_pBloodSmearsVector = NULL;
FactoryPtr<IWallMarkArray>* CEntityAlive::m_pBloodSmearsAcrossVector = NULL;
float CEntityAlive::m_fBloodSmearSize = 0.f;
float CEntityAlive::m_fBloodSmearShare = 0.f;
float CEntityAlive::m_fBloodTrailStep = 0.f;

FactoryPtr<IWallMarkArray>* CEntityAlive::m_pBloodPoolVector = NULL;
float CEntityAlive::m_fBloodPoolSizeMax = 0.f;
float CEntityAlive::m_fBloodPoolGrowTime = 0.f;


//минимальный размер ожега, после которого горят партиклы
//минимальное время горения
u32	  CEntityAlive::m_dwMinBurnTime = 10000;
//размер раны, чтоб запустить партиклы
float CEntityAlive::m_fStartBurnWoundSize = 0.3f;
//размер раны, чтоб остановить партиклы
float CEntityAlive::m_fStopBurnWoundSize = 0.1f;

STR_VECTOR* CEntityAlive::m_pFireParticlesVector = NULL;

/////////////////////////////////////////////
// CEntityAlive
/////////////////////////////////////////////
CEntityAlive::CEntityAlive()
{
	
	monster_community		= xr_new<MONSTER_COMMUNITY>	();

	m_ef_weapon_type		= u32(-1);
	m_ef_detector_type		= u32(-1);
	b_eating				= false;
	m_is_agresive			= false;
	m_is_start_attack		= false;
	m_use_timeout			= 5000;
	m_used_time				= Device.dwTimeGlobal;
	m_squad_index			= u8(-1);

	m_material_manager		= 0;

	m_stun_time				= 0;
	m_stun_recovery_time	= 0;
	m_stun_end_time			= 0;
	m_dwBloodTime			= 0;
	m_vBloodPos.set			(0.f, 0.f, 0.f);
	m_BloodPoolBone			= BI_NONE;
	m_fBloodPoolSize		= 0.f;
	m_fBloodPoolTime		= 0.f;
	m_dwTornLimbs			= 0;
	m_dwCarryLimbTime		= 0;
	m_pFlies				= NULL;
	m_vFliesPos.set			(0.f, 0.f, 0.f);
	m_fFliesComeTime		= 0.f;
	m_fFliesLookTime		= 0.f;
	m_vTornVelocity.set		(0.f, 0.f, 0.f);
}

CEntityAlive::~CEntityAlive()
{

	xr_delete				(monster_community);
	xr_delete				(m_material_manager);
}

void CEntityAlive::Load		(LPCSTR section)
{
	CEntity::Load					(section);
	conditions().LoadCondition		(section);
	conditions().LoadImmunities		(pSettings->r_string(section,"immunities_sect"),pSettings);

	m_fFood					= 100*pSettings->r_float	(section,"ph_mass");

	m_stun_time				= READ_IF_EXISTS(pSettings,r_u32,section,"stun_time",3000);
	m_stun_recovery_time	= READ_IF_EXISTS(pSettings,r_u32,section,"stun_recovery_time",2000);

	//bloody wallmarks
	if(0==m_pBloodMarksVector)
		LoadBloodyWallmarks (BLOOD_MARKS_SECT);

	if(0==m_pFireParticlesVector)
		LoadFireParticles	("entity_fire_particles");

	//биолог. вид к торому принадлежит монстр или персонаж
	monster_community->set	(pSettings->r_string(section, "species"));
}

static void load_wallmarks	(FactoryPtr<IWallMarkArray>*& wallmarks, LPCSTR section, LPCSTR line)
{
	VERIFY					(0==wallmarks);
	wallmarks				= xr_new<FactoryPtr<IWallMarkArray> >();

	string256	tmp;
	LPCSTR wallmarks_name	= pSettings->r_string(section, line);
	int cnt					= _GetItemCount(wallmarks_name);
	for (int k=0; k<cnt; ++k)
		(*wallmarks)->AppendMark(_GetItem(wallmarks_name,k,tmp));
}

void CEntityAlive::SBloodSplash::load	(LPCSTR section, LPCSTR line, LPCSTR particles_line)
{
	const Fvector4 values	= pSettings->r_fvector4(section, line);
	marks					= values.x;
	bursts					= values.y;
	angle					= deg2rad(_min(values.z, 85.f));	// it goes by the tangent
	pieces					= values.w;
	particles				= pSettings->r_string(section, particles_line);
}

void CEntityAlive::LoadBloodyWallmarks (LPCSTR section)
{
	//кровавые отметки на стенах
	load_wallmarks			(m_pBloodMarksVector, section, "wallmarks");
	
	m_fBloodMarkSizeMin = pSettings->r_float(section, "min_size"); 
	m_fBloodMarkSizeMax = pSettings->r_float(section, "max_size"); 
	m_fBloodMarkDistance = pSettings->r_float(section, "dist"); 
	m_fNominalHit = pSettings->r_float(section, "nominal_hit"); 



	//капли крови с открытых ран
	load_wallmarks			(m_pBloodDropsVector, section, "blood_drops");
	m_fStartBloodWoundSize  = pSettings->r_float(section, "start_blood_size");
	m_fStopBloodWoundSize   = pSettings->r_float(section, "stop_blood_size");
	m_fBloodDropSize		= pSettings->r_float(section, "blood_drop_size");

	// an older config has nothing of what follows, it bleeds as the original game
	m_fBloodAmount			= READ_IF_EXISTS(pSettings, r_float, section, "blood_amount", 1.f);
	if (m_fBloodAmount <= 1.f)
		return;

	m_dwBloodLimit			= _max(pSettings->r_u32(section, "blood_limit"), u32(1));
	m_dwBloodLimitAll		= _max(pSettings->r_u32(section, "blood_limit_all"), u32(1));

	m_BloodSplashes[eSplashBody].load	(section, "splash", "splash_particles");
	m_BloodSplashes[eSplashHead].load	(section, "splash_head", "splash_head_particles");
	m_BloodSplashes[eSplashBlast].load	(section, "splash_blast", "splash_blast_particles");
	load_wallmarks			(m_pBloodSplashVector, section, "splash_wallmarks");
	m_dwBloodSplashMarksMax	= pSettings->r_u32(section, "splash_marks_max");
	m_dwBloodSplashBurstsMax= pSettings->r_u32(section, "splash_bursts_max");
	m_fBloodSplashDistance	= pSettings->r_float(section, "splash_dist");
	m_BloodSplashNear		= pSettings->r_fvector2(section, "splash_near");
	m_fMaxHit				= pSettings->r_float(section, "max_hit");

	m_szBodyPieces			= pSettings->r_string(section, "pieces");
	m_szBodyPieceDrop		= pSettings->r_string(section, "piece_drop");
	m_dwBodyPiecesMax		= pSettings->r_u32(section, "pieces_max");
	m_fBodyPieceDrops		= pSettings->r_float(section, "piece_drops");
	m_fTearHit				= _max(pSettings->r_float(section, "tear_hit"), EPS);
	m_szTearBones			= pSettings->r_string(section, "tear_bones");
	m_dwTearLimbsMax		= pSettings->r_u32(section, "tear_limbs");
	m_TearShots				= pSettings->r_fvector2(section, "tear_shots");
	m_fStumpTime			= _max(pSettings->r_float(section, "stump_time"), EPS);
	CBodyPiece::Load		(section);
	m_szFlies				= pSettings->r_string(section, "flies");
	m_szFliesSounds			= pSettings->r_string(section, "flies_sounds");
	m_fFliesTime			= pSettings->r_float(section, "flies_time");

	// smaller wounds bleed too
	m_fStartBloodWoundSize	= _max(m_fStartBloodWoundSize/m_fBloodAmount, m_fStopBloodWoundSize);
	load_wallmarks			(m_pBloodSmearsVector, section, "blood_smears");
	load_wallmarks			(m_pBloodSmearsAcrossVector, section, "blood_smears_across");
	m_fBloodSmearSize		= pSettings->r_float(section, "blood_smear_size");
	m_fBloodSmearShare		= pSettings->r_float(section, "blood_smear_share");
	m_fBloodTrailStep		= pSettings->r_float(section, "blood_trail_step");

	load_wallmarks			(m_pBloodPoolVector, section, "blood_pools");
	m_fBloodPoolSizeMax		= pSettings->r_float(section, "blood_pool_size");
	m_fBloodPoolGrowTime	= _max(pSettings->r_float(section, "blood_pool_time"), BLOOD_POOL_STEP);
}

void CEntityAlive::UnloadBloodyWallmarks	()
{
	if (m_pBloodMarksVector){ 
//		m_pBloodMarksVector->clear	();
		xr_delete					(m_pBloodMarksVector);
	}
	if (m_pBloodDropsVector){
//		m_pBloodDropsVector->clear	();
		xr_delete					(m_pBloodDropsVector);
	}
	xr_delete						(m_pBloodSplashVector);
	xr_delete						(m_pBloodSmearsVector);
	xr_delete						(m_pBloodSmearsAcrossVector);
	xr_delete						(m_pBloodPoolVector);
}

void CEntityAlive::LoadFireParticles(LPCSTR section)
{
	m_pFireParticlesVector = xr_new<STR_VECTOR>();

	string256	tmp;
	LPCSTR particles_name = pSettings->r_string(section, "fire_particles"); 

	int cnt		=_GetItemCount(particles_name);

	shared_str	s;
	for (int k=0; k<cnt; ++k)
	{
		s  = _GetItem(particles_name,k,tmp);
		m_pFireParticlesVector->push_back	(s);
	}

	m_fStartBurnWoundSize  = pSettings->r_float(section, "start_burn_size");
	m_fStopBurnWoundSize   = pSettings->r_float(section, "stop_burn_size");
	
	m_dwMinBurnTime		   = pSettings->r_u32(section, "min_burn_time");
}

void CEntityAlive::UnloadFireParticles()
{
	if (m_pFireParticlesVector)	{
		m_pFireParticlesVector->clear();
		xr_delete(m_pFireParticlesVector);
	}
}

void CEntityAlive::reinit()
{
	CEntity::reinit			();

	m_fAccuracy				= 25.f;
	m_fIntelligence			= 25.f;
	m_stun_end_time			= 0;
}

// the power of an explosion at his feet is 1
void CEntityAlive::stun		(float power, const Fvector &position)
{
	m_stun_end_time			= _max(m_stun_end_time,Device.dwTimeGlobal + iFloor(power*float(m_stun_time)));
}

float CEntityAlive::GetBlindness	(const Fvector &eyes)
{
	static const float		distance = 2.5f;

	const CEffect_Wind		&wind = *g_pGamePersistent->Environment().eff_Wind;
	if (!wind.GetSmokeCount())
		return				(0.f);

	float					clear = 0.f;
	for (u32 i = 0; i < 4; ++i)
		clear				+= wind.GetClear(eyes,Fvector().set(eyes.x + (i < 2 ? distance*float(1 - int(i%2)*2) : 0.f),eyes.y,eyes.z + (i < 2 ? 0.f : distance*float(1 - int(i%2)*2))));
	return					(1.f - .25f*clear);
}

void CEntityAlive::reload		(LPCSTR section)
{
	CEntity::reload			(section);
//	CEntityCondition::reload(section);

	m_ef_creature_type		= pSettings->r_u32		(section,"ef_creature_type");
	m_ef_weapon_type		= READ_IF_EXISTS(pSettings,r_u32,section,"ef_weapon_type",u32(-1));
	m_ef_detector_type		= READ_IF_EXISTS(pSettings,r_u32,section,"ef_detector_type",u32(-1));

	m_fFood					= 100*pSettings->r_float	(section,"ph_mass");
}

// For some seconds after his death an arm or a leg still jerks, weaker and weaker. Who does it and how long is told by his number, so there is nothing to keep
static void twitch(CEntityAlive& body)
{
	static LPCSTR const	limbs[] = {"bip01_l_forearm", "bip01_r_forearm", "bip01_l_hand", "bip01_l_calf", "bip01_r_calf", "bip01_l_foot", "bip01_r_foot", "bip01_head"};

	CRandom				own(s32(u32(body.ID())*7919));
	const bool			has_nerves = own.randF() < TWITCH_SHARE;
	const float			lasts = own.randF(2.5f, 7.f);
	const float			age = float(Device.dwTimeGlobal - body.GetLevelDeathTime())*.001f;
	if(!has_nerves || (age > lasts) || !body.PPhysicsShell() || !body.PPhysicsShell()->isFullActive())
		return;

	// by fits, and between them he lies still
	const float			power = 1.f - age/lasts;
	if((_sin(age*(5.f + 3.f*power) + own.randF(PI_MUL_2)) < .2f) || (::Random.randF() > .3f + .3f*power))
		return;
	IKinematics*		V = smart_cast<IKinematics*>(body.Visual());
	const u16			bone = V->LL_BoneID(limbs[::Random.randI(sizeof(limbs)/sizeof(limbs[0]))]);
	CPhysicsElement*	element = ((BI_NONE == bone) || !V->LL_GetBoneVisible(bone)) ? NULL : body.PPhysicsShell()->get_Element(bone);
	if(!element)
		return;
	Fvector				way = Fvector().random_dir();
	way.y				= _abs(way.y);
	element->applyImpulse(way, element->getMass()*::Random.randF(.8f, 2.2f)*power);
}

void CEntityAlive::shedule_Update(u32 dt)
{
	inherited::shedule_Update	(dt);

	//condition update with the game time pass
	conditions().UpdateConditionTime	();
	conditions().UpdateCondition		();
	//Обновление партиклов огня
	UpdateFireParticles	();
	//капли крови
	UpdateBloodDrops	();
	UpdateBloodTrail	();
	UpdateBloodPool		();
	UpdateTornLimbs		();
	UpdateStumps		();
	UpdateFlies			();
	if(!g_Alive() && AlreadyDie())
		twitch			(*this);
	//обновить раны
	conditions().UpdateWounds		();

	//убить сущность
	if(Local() && !g_Alive() && !AlreadyDie())
	{
		if(conditions().GetWhoHitLastTime()) {
//			Msg			("%6d : KillEntity from CEntityAlive (using who hit last time) for object %s",Device.dwTimeGlobal,*cName());
			KillEntity	(conditions().GetWhoHitLastTimeID());
		}
		else {
//			Msg			("%6d : KillEntity from CEntityAlive for object %s",Device.dwTimeGlobal,*cName());
			KillEntity	(ID());
		}
	}
}

BOOL CEntityAlive::net_Spawn	(CSE_Abstract* DC)
{
	//установить команду в соответствии с community
/*	if(monster_community->team() != 255)
		id_Team = monster_community->team();*/

	conditions().reinit			();
	inherited::net_Spawn		(DC);

	m_BloodWounds.clear			();
	m_ParticleWounds.clear		();
	m_BloodPoolBone				= BI_NONE;
	m_dwTornLimbs				= 0;
	m_LimbHits.clear			();
	m_Stumps.clear				();

	//добавить кровь и огонь на партиклы, если нужно
	for(WOUND_VECTOR::const_iterator it = conditions().wounds().begin(); conditions().wounds().end() != it; ++it)
	{
		CWound					*pWound = *it;
		StartFireParticles		(pWound);
		StartBloodDrops			(pWound);
	}

	return						(TRUE);
}

void CEntityAlive::net_Destroy	()
{
	// a motion of death works over the shell and the visual, the inherited deletes both
	if (character_physics_support())
		character_physics_support()->destroy_imotion	();
	CParticlesObject::Destroy	(m_pFlies);
	m_FliesSound.destroy		();
	inherited::net_Destroy		();
}

void CEntityAlive::HitImpulse	(float /**amount/**/, Fvector& /**vWorldDir/**/, Fvector& /**vLocalDir/**/)
{
	//	float Q					= 2*float(amount)/m_PhysicMovementControl->GetMass();
	//	m_PhysicMovementControl->vExternalImpulse.mad	(vWorldDir,Q);
}

//void CEntityAlive::Hit(float P, Fvector &dir,CObject* who, s16 element,Fvector position_in_object_space, float impulse, ALife::EHitType hit_type, float AP)
void	CEntityAlive::Hit							(SHit* pHDS)
{
	SHit HDS = *pHDS;
	//-------------------------------------------------------------------
	if (HDS.hit_type == ALife::eHitTypeWound_2)
		HDS.hit_type = ALife::eHitTypeWound;
	//-------------------------------------------------------------------
	CDamageManager::HitScale(HDS.boneID, conditions().hit_bone_scale(), conditions().wound_bone_scale(),pHDS->aim_bullet);

	//изменить состояние, перед тем как родительский класс обработает хит
	CWound* pWound = conditions().ConditionHit(&HDS);

	if(pWound){
		if(ALife::eHitTypeBurn == HDS.hit_type)
			StartFireParticles(pWound);
		else if(ALife::eHitTypeWound == HDS.hit_type || ALife::eHitTypeFireWound == HDS.hit_type)
			StartBloodDrops(pWound);
	}

	if (HDS.hit_type != ALife::eHitTypeTelepatic){
		//добавить кровь на стены
		if (!use_simplified_visual())
			BloodyWallmarks (HDS);
	}

	//-------------------------------------------
	conditions().SetConditionDeltaTime(0);
	//-------------------------------------------
	inherited::Hit(&HDS);

	if (g_Alive()&&IsGameTypeSingle()) {
		CEntityAlive* EA = smart_cast<CEntityAlive*>(HDS.who);
		if(EA && EA->g_Alive() && EA->ID() != ID())
		{
			RELATION_REGISTRY().FightRegister(EA->ID(), ID(), this->tfGetRelationType(EA), HDS.damage());
			RELATION_REGISTRY().Action(EA, this, RELATION_REGISTRY::ATTACK);
		}
	}

}

void CEntityAlive::Die	(CObject* who)
{
	if(IsGameTypeSingle())
		RELATION_REGISTRY().Action(smart_cast<CEntityAlive*>(who), this, RELATION_REGISTRY::KILL);
	inherited::Die(who);
	StartBloodPool();
	m_fFliesComeTime = Device.fTimeGlobal + m_fFliesTime*::Random.randF(.7f, 1.3f);
	
	const CGameObject *who_object = smart_cast<const CGameObject*>(who);
	callback(GameObject::eDeath)(lua_game_object(), who_object ? who_object->lua_game_object() : 0);

	if (!getDestroy() && (GameID() == eGameIDSingle)) {
		NET_Packet		P;
		u_EventGen		(P,GE_ASSIGN_KILLER,ID());
		P.w_u16			(u16(who->ID()));
		u_EventSend		(P);
	}

	// disable react to sound
	ISpatial* self	= smart_cast<ISpatial*> (this);
	if (self)		self->spatial.type &=~STYPE_REACTTOSOUND;
	if(character_physics_support())
		character_physics_support()->in_Die();
}

//вывзывает при подсчете хита
float CEntityAlive::CalcCondition(float /**hit/**/)
{	
	conditions().UpdateCondition();

	//dont call inherited::CalcCondition it will be meaningless
	return conditions().GetHealthLost();//*100.f;
}

///////////////////////////////////////////////////////////////////////
u16	CEntityAlive::PHGetSyncItemsNumber()
{
	return
		character_physics_support()->PHGetSyncItemsNumber();
}
CPHSynchronize* CEntityAlive::PHGetSyncItem	(u16 item)
{
	return
		character_physics_support()->PHGetSyncItem( item );
}
void CEntityAlive::PHUnFreeze()
{
	if(character_physics_support()->movement()->CharacterExist()) character_physics_support()->movement()->UnFreeze();
	else if(m_pPhysicsShell) m_pPhysicsShell->UnFreeze();
}
void CEntityAlive::PHFreeze()
{
	if(character_physics_support()->movement()->CharacterExist()) character_physics_support()->movement()->Freeze();
	else if(m_pPhysicsShell) m_pPhysicsShell->Freeze();
}
//////////////////////////////////////////////////////////////////////

//добавление кровавых отметок на стенах, после получения хита
void CEntityAlive::BloodyWallmarks (const SHit& hit)
{
	if(BI_NONE == hit.bone())
		return;

	//вычислить координаты попадания
	IKinematics* V = smart_cast<IKinematics*>(Visual());
		
	Fvector start_pos = hit.bone_space_position();
	if(V)
	{
		Fmatrix& m_bone = (V->LL_GetBoneInstance(hit.bone())).mTransform;
		m_bone.transform_tiny(start_pos);
	}
	XFORM().transform_tiny(start_pos);
	// a blast tells its place in the world and not at the bone : CExplosive::ExplodeWaveProcessObject
	if(ALife::eHitTypeExplosion == hit.type())
		Center(start_pos);

	float small_entity = 1.f;
	if(Radius()<SMALL_ENTITY_RADIUS) small_entity = 0.5;


	float wallmark_size = m_fBloodMarkSizeMax;
	wallmark_size *= (hit.damage()/m_fNominalHit);
	wallmark_size *= small_entity;
	clamp(wallmark_size, m_fBloodMarkSizeMin, m_fBloodMarkSizeMax);

	VERIFY(m_pBloodMarksVector);
	if(::Random.randF() < m_fBloodAmount)
		PlaceBloodWallmark(hit.dir, start_pos, m_fBloodMarkDistance, 
						wallmark_size, &**m_pBloodMarksVector);

	// a fire, a shock and a blow of a fist do not throw it around
	if((ALife::eHitTypeFireWound == hit.type()) || (ALife::eHitTypeWound == hit.type()) || (ALife::eHitTypeExplosion == hit.type()))
	{
		BloodySplash(hit, start_pos);
		AddLimbHit(hit);
	}
}

// 1 throws what is torn off as far as it usually flies
static float GetTearForce (const SHit& hit)
{
	return clampr(hit.phys_impulse()/BLOOD_TEAR_IMPULSE, .6f, 1.6f);
}

// drops of different size fly in a cone along the shot, onto a wall behind him or onto the floor
void CEntityAlive::BloodySplash (const SHit& hit, const Fvector& start_pos)
{
	if(m_fBloodAmount <= 1.f)
		return;

	IKinematics* V = smart_cast<IKinematics*>(Visual());
	EBloodSplash type = eSplashBody;
	if(ALife::eHitTypeExplosion == hit.type())
	{
		if(CanBeTorn(hit))
			type = eSplashBlast;
	}
	else if(V && find_in_parents(V->LL_BoneID("bip01_head"), hit.bone(), *V))
		type = eSplashHead;
	const SBloodSplash& splash = m_BloodSplashes[type];

	float power = _min(hit.damage(), m_fMaxHit)/m_fNominalHit*(m_fBloodAmount - 1.f);
	float pieces = 0.f;
	if(eSplashBlast == type)
	{
		const float excess = hit.damage()/m_fTearHit;
		pieces			= splash.pieces*(m_fBloodAmount - 1.f)*_min(excess, 2.f);
		m_dwTornLimbs	= _min(u32(excess), m_dwTearLimbsMax);
		m_vTornVelocity.mul(hit.direction(), 4.f*GetTearForce(hit));
	}
	if(hit.initiator() && (hit.initiator()->Position().distance_to(Position()) < m_BloodSplashNear.x))
	{
		power *= m_BloodSplashNear.y;
		// for every pellet that has hit
		if((ALife::eHitTypeFireWound == hit.type()) && smart_cast<CWeaponShotgun*>(Level().Objects.net_Find(hit.weaponID)))
			pieces = splash.pieces*power;
	}
	ThrowBodyPieces(hit, start_pos, _min(u32(pieces + ::Random.randF()), m_dwBodyPiecesMax));

	Fvector dir, down;
	dir.normalize_safe(hit.dir);
	down.set(0.f, -1.f, 0.f);

	// they would stand before the eyes of the one who looks from this body
	u32 bursts = IsMyCamera() ? 0 : _min(u32(splash.bursts*power + ::Random.randF()), m_dwBloodSplashBurstsMax);
	for(; bursts && SpendBlood(start_pos); --bursts)
	{
		string256	tmp;
		Fvector		back;
		back.random_dir(Fvector().invert(dir), splash.angle*0.5f);

		Fmatrix		pos;
		CParticlesPlayer::MakeXFORM(this, hit.bone(), back, Fvector().set(0.f, 0.f, 0.f), pos);
		pos.c.set	(start_pos);

		CParticlesObject* ps = CParticlesObject::Create(_GetItem(splash.particles, ::Random.randI(_GetItemCount(splash.particles)), tmp), TRUE);
		ps->UpdateParent(pos, Fvector().mul(dir, BLOOD_BURST_SPEED));
		GamePersistent().ps_needtoplay.push_back(ps);
	}

	VERIFY(m_pBloodSplashVector);
	const float wallmark_size = m_fBloodMarkSizeMax*_min(hit.damage()/m_fNominalHit, 1.f)*GetBloodScale();
	const bool torn = eSplashBlast == type;
	const float distance = m_fBloodSplashDistance*(torn ? BLOOD_BLAST_DISTANCE : 1.f);
	u32 marks = _min(u32(splash.marks*power*(torn ? BLOOD_BLAST_MARKS : 1) + ::Random.randF()), m_dwBloodSplashMarksMax*(torn ? BLOOD_BLAST_MARKS : 1));
	for(; marks; --marks)
	{
		Fvector fly;
		// a half of what a blast throws goes away from it, the rest anywhere
		if(torn && (marks & 1))
			fly.random_dir();
		else
			fly.random_dir(dir, splash.angle);
		const float dist = distance*::Random.randF(0.1f, 1.f);
		const float size = _max(wallmark_size*::Random.randF(0.3f, 1.f), m_fBloodMarkSizeMin);

		if(!PlaceBloodWallmark(fly, start_pos, dist, size, &**m_pBloodSplashVector))
			PlaceBloodWallmark(down, Fvector().mad(start_pos, fly, dist), distance, size, &**m_pBloodSplashVector);
	}
}

// The player stays whole, and those whom the story needs
bool CEntityAlive::CanBeTorn () const
{
	return (m_fBloodAmount > 1.f) && (ALife::_STORY_ID(-1) == story_id()) && !smart_cast<const CActor*>(this);
}

// He was near, and it has killed him or has found him dead
bool CEntityAlive::CanBeTorn (const SHit& hit) const
{
	return (ALife::eHitTypeExplosion == hit.type()) && (hit.damage() >= m_fTearHit) && (conditions().GetHealthLost() >= conditions().GetHealth()) && CanBeTorn();
}

bool CEntityAlive::IsTorn () const
{
	return m_dwTornLimbs || std::any_of(m_LimbHits.begin(), m_LimbHits.end(), [](const SLimbHit& limb) {return limb.left <= 0.f;});
}

// The limb that is hit bears so much and then comes off. Nobody lives on without it
void CEntityAlive::AddLimbHit (const SHit& hit)
{
	if((ALife::eHitTypeExplosion == hit.type()) || !CanBeTorn() || (g_Alive() && !conditions().CanBeHarmed()))
		return;

	IKinematics*	V = smart_cast<IKinematics*>(Visual());
	const int		kinds = V ? _GetItemCount(m_szTearBones) : 0;
	u16				torn = BI_NONE;
	for(int i = 0; i < kinds; ++i)
	{
		string256	tmp;
		const u16	bone = V->LL_BoneID(_GetItem(m_szTearBones, i, tmp));
		// the nearest one that the wound hangs on
		if((BI_NONE != bone) && V->LL_GetBoneVisible(bone) && find_in_parents(bone, hit.bone(), *V) && ((BI_NONE == torn) || find_in_parents(torn, bone, *V)))
			torn	= bone;
	}
	// a beast does not say where it bites : it holds on to the limb that it has seized
	if((BI_NONE == torn) && V && (hit.bone() == V->LL_GetBoneRoot()) && (ALife::eHitTypeWound == hit.type()))
	{
		string256	tmp;
		torn		= m_LimbHits.empty() ? V->LL_BoneID(_GetItem(m_szTearBones, ::Random.randI(kinds), tmp)) : m_LimbHits.back().bone;
	}
	if((BI_NONE == torn) || !V->LL_GetBoneVisible(torn))
		return;

	xr_vector<SLimbHit>::iterator limb = std::find_if(m_LimbHits.begin(), m_LimbHits.end(), [torn](const SLimbHit& other) {return other.bone == torn;});
	if(m_LimbHits.end() == limb)
	{
		const float	bears = (V->LL_BoneID("bip01_head") == torn) ? m_TearShots.x : m_TearShots.y;
		const SLimbHit whole = {torn, bears*GetBloodScale(), {0.f, 0.f, 0.f}};
		limb		= m_LimbHits.insert(m_LimbHits.end(), whole);
	}
	limb->left		-= hit.damage();
	limb->velocity.mul(hit.direction(), 4.f*GetTearForce(hit));
	if((limb->left <= 0.f) && g_Alive())
		SetfHealth	(0.f);
}

// A blast throws them from all over the body, a shot from the wound
void CEntityAlive::ThrowBodyPieces (const SHit& hit, const Fvector& start_pos, u32 count)
{
	if(!count || IsMyCamera() || (Device.vCameraPosition.distance_to_sqr(start_pos) > _sqr(BLOOD_VISIBLE_DISTANCE)))
		return;

	const bool		blast = ALife::eHitTypeExplosion == hit.type();
	const float		force = blast ? GetTearForce(hit) : .7f;
	const u32		drops = u32(float(count)*m_fBodyPieceDrops);
	const int		kinds = _GetItemCount(m_szBodyPieces), first = ::Random.randI(kinds);
	IKinematics*	V = smart_cast<IKinematics*>(Visual());

	for(u32 i = 0; i < count + drops; ++i)
	{
		const bool	drop = i >= count;
		Fmatrix		place;
		place.setHPB(::Random.randF(PI_MUL_2), ::Random.randF(PI_MUL_2), ::Random.randF(PI_MUL_2));
		place.c		= start_pos;
		if(blast && V)
			XFORM().transform_tiny(place.c, V->LL_GetTransform(u16(::Random.randI(V->LL_BoneCount()))).c);

		Fvector		velocity;
		velocity.mul(hit.direction(), ::Random.randF(1.5f, 5.f));
		velocity.mad(Fvector().random_dir(), ::Random.randF(1.f, 3.f));
		velocity.mul(drop ? force*1.4f : force);

		string256	tmp;
		if(drop)
			xr_new<CBodyPiece>(Render->model_Create(m_szBodyPieceDrop), CBodyPiece::eDrop, place, velocity, ::Random.randF(.6f, 1.4f), &**m_pBloodDropsVector, m_fBloodDropSize*1.5f);
		else
			xr_new<CBodyPiece>(Render->model_Create(_GetItem(m_szBodyPieces, (first + i)%kinds, tmp)), CBodyPiece::eSolid, place, velocity, 
				GetBloodScale()*::Random.randF(.8f, 1.25f)*(blast ? 1.f : .5f), &**m_pBloodSplashVector, m_fBloodMarkSizeMax*.6f);
	}
}

CBodyPiece* CEntityAlive::TearLimb (u16 bone, const Fvector& velocity)
{
	IKinematics*	V = smart_cast<IKinematics*>(Visual());
	CBodyPiece*		piece = CBodyPiece::TearLimb(*V, XFORM(), *cNameVisual(), bone, Fvector().random_dir().mul(1.5f).add(velocity), &**m_pBloodSplashVector, m_fBloodMarkSizeMax);
	const SStump	stump = {bone, Device.fTimeGlobal + m_fStumpTime, 0.f};
	m_Stumps.push_back(stump);
	m_BloodPoolBone	= V->LL_GetData(bone).GetParentID();
	return piece;
}

void CEntityAlive::EatFrom (CEntityAlive& body)
{
	StainMuzzle		();
	if(body.g_Alive() || !body.CanBeTorn() || !body.PPhysicsShell() || !body.PPhysicsShell()->isFullActive())
		return;

	Fvector			at;
	body.Center		(at);
	at.lerp			(at, Position(), .3f);
	Fvector			velocity = Fvector().random_dir().mul(1.2f);
	velocity.y		= ::Random.randF(1.f, 2.2f);
	const float		chance = ::Random.randF();
	if(chance < BITE_LIMB_SHARE)
	{
		const u16	limb = body.FindLimb(Position());
		if(BI_NONE != limb)
			body.TearLimb(limb, velocity);
	}
	else if(chance < BITE_LIMB_SHARE + BITE_LUMP_SHARE)
	{
		string256	tmp;
		Fmatrix		place;
		place.setHPB(::Random.randF(PI_MUL_2), ::Random.randF(PI_MUL_2), ::Random.randF(PI_MUL_2));
		place.c		= at;
		xr_new<CBodyPiece>(Render->model_Create(_GetItem(m_szBodyPieces, ::Random.randI(_GetItemCount(m_szBodyPieces)), tmp)), CBodyPiece::eSolid, place, velocity,
			body.GetBloodScale()*::Random.randF(.4f, .8f), &**m_pBloodSplashVector, m_fBloodMarkSizeMax*.5f);
	}
}

void CEntityAlive::StainMuzzle ()
{
	IKinematics*	V = smart_cast<IKinematics*>(Visual());
	const u16		head = (V && (m_fBloodAmount > 1.f)) ? V->LL_BoneID("bip01_head") : BI_NONE;
	if((BI_NONE == head) || !SpendBlood(Position()))
		return;

	Fvector			at, neck, ahead;
	XFORM().transform_tiny(at, V->LL_GetTransform(head).c);
	XFORM().transform_tiny(neck, V->LL_GetTransform(V->LL_GetData(head).GetParentID()).c);
	ahead.sub		(at, neck).normalize_safe();
	at.mad			(ahead, .15f*GetBloodScale());
	for(u32 i = 0; i < 2; ++i)
	{
		// from before it, and the more of it from below
		Fvector		from = Fvector().random_dir().mul(.7f).add(ahead);
		from.y		-= .3f;
		from.normalize_safe();
		::Render->add_SkeletonWallmark(&XFORM(), V, &**m_pBloodSplashVector, Fvector().mad(at, from, .5f), Fvector().invert(from), ::Random.randF(.05f, .11f)*GetBloodScale());
	}
}

u16 CEntityAlive::FindLimb (const Fvector& to) const
{
	IKinematics*	V = smart_cast<IKinematics*>(Visual());
	V->CalculateBones(TRUE);
	const u16		head = V->LL_BoneID("bip01_head");
	u16				nearest = BI_NONE;
	float			distance = flt_max;
	for(int i = 0; i < _GetItemCount(m_szTearBones); ++i)
	{
		string256	tmp;
		const u16	bone = V->LL_BoneID(_GetItem(m_szTearBones, i, tmp));
		if((BI_NONE == bone) || (head == bone) || !V->LL_GetBoneVisible(bone))
			continue;
		Fvector		pos;
		XFORM().transform_tiny(pos, V->LL_GetTransform(bone).c);
		if(pos.distance_to(to) >= distance)
			continue;
		distance	= pos.distance_to(to);
		nearest		= bone;
	}
	return nearest;
}

void CEntityAlive::TakeLimb (CEntityAlive& body)
{
	if(body.g_Alive() || !body.CanBeTorn() || !body.PPhysicsShell() || !body.PPhysicsShell()->isFullActive() || (BI_NONE == smart_cast<IKinematics*>(Visual())->LL_BoneID("bip01_head")))
		return;
	const u16		nearest = body.FindLimb(Position());
	if(BI_NONE == nearest)
		return;

	m_dwCarryLimbTime = Device.dwTimeGlobal + ::Random.randI(LIMB_CARRY_TIME/2, LIMB_CARRY_TIME);
	body.TearLimb	(nearest, Fvector().set(0.f, 0.f, 0.f))->Carry(*this);
}

void CEntityAlive::UpdateTornLimbs ()
{
	// he has survived it by the will of a script
	if(g_Alive())
		m_dwTornLimbs = 0;
	if(!IsTorn() || !character_physics_support() || !character_physics_support()->can_drop_active_weapon() || !PPhysicsShell() || !PPhysicsShell()->isFullActive())
		return;

	IKinematics*	V = smart_cast<IKinematics*>(Visual());
	V->CalculateBones(TRUE);
	for(u32 i = 0; i < m_LimbHits.size(); )
	{
		if(m_LimbHits[i].left > 0.f)
		{
			++i;
			continue;
		}
		if(V->LL_GetBoneVisible(m_LimbHits[i].bone))
			TearLimb(m_LimbHits[i].bone, m_LimbHits[i].velocity);
		m_LimbHits.erase(m_LimbHits.begin() + i);
	}

	const int		kinds = _GetItemCount(m_szTearBones), first = ::Random.randI(kinds);
	for(int i = 0; (i < kinds) && m_dwTornLimbs; ++i)
	{
		string256	tmp;
		const u16	bone = V->LL_BoneID(_GetItem(m_szTearBones, (first + i)%kinds, tmp));
		if((BI_NONE == bone) || !V->LL_GetBoneVisible(bone))
			continue;
		TearLimb	(bone, Fvector().mul(m_vTornVelocity, ::Random.randF(.5f, 1.f)));
		--m_dwTornLimbs;
	}
	m_dwTornLimbs = 0;
}

// With every beat of the heart, each time weaker and later
void CEntityAlive::UpdateStumps ()
{
	for(u32 i = 0; i < m_Stumps.size(); )
	{
		SStump&		stump = m_Stumps[i];
		const float	power = (stump.end_time - Device.fTimeGlobal)/m_fStumpTime;
		if(power <= 0.f)
		{
			m_Stumps.erase(m_Stumps.begin() + i);
			continue;
		}
		++i;
		if(Device.fTimeGlobal < stump.next_time)
			continue;
		stump.next_time	= Device.fTimeGlobal + (.5f - .35f*power)*::Random.randF(.8f, 1.2f);

		IKinematics*	V = smart_cast<IKinematics*>(Visual());
		V->CalculateBones();
		Fvector		pos, from, dir;
		XFORM().transform_tiny(pos, V->LL_GetTransform(stump.bone).c);
		XFORM().transform_tiny(from, V->LL_GetTransform(V->LL_GetData(stump.bone).GetParentID()).c);
		dir.sub		(pos, from).normalize_safe();
		if(!SpendBlood(pos))
			continue;

		for(u32 drops = 2 + u32(6.f*power); drops; --drops)
		{
			Fmatrix		place;
			place.setHPB(0.f, 0.f, 0.f);
			place.c		= pos;
			Fvector		velocity;
			velocity.mul(dir, (1.f + 2.5f*power)*::Random.randF(.6f, 1.f)).mad(Fvector().random_dir(), .5f);
			velocity.y	+= .8f*power;
			xr_new<CBodyPiece>(Render->model_Create(m_szBodyPieceDrop), CBodyPiece::eDrop, place, velocity, ::Random.randF(.6f, 1.4f), &**m_pBloodDropsVector, m_fBloodDropSize*(1.f + power));
		}
		if(::Random.randF() < power)
		{
			LPCSTR		particles = m_BloodSplashes[eSplashHead].particles;
			string256	tmp;
			Fmatrix		place;
			place.identity();
			place.k		= dir;
			Fvector::generate_orthonormal_basis(place.k, place.j, place.i);
			place.c		= pos;
			CParticlesObject* ps = CParticlesObject::Create(_GetItem(particles, ::Random.randI(_GetItemCount(particles)), tmp), TRUE);
			ps->UpdateParent(place, Fvector().mul(dir, BLOOD_BURST_SPEED));
			GamePersistent().ps_needtoplay.push_back(ps);
		}
	}
}

// False : there is no blood for one more ray or burst now, or nobody would see it.
// Each takes its part of a second, who has run ahead of the time by a second waits : there is nothing to count and to reset
bool CEntityAlive::SpendBlood (const Fvector& pos)
{
	static u32 all_time = 0;	// of everybody together
	const u32 now = Device.dwTimeGlobal;

	if((_max(m_dwBloodTime, all_time) > now + 1000) || (Device.vCameraPosition.distance_to_sqr(pos) > _sqr(BLOOD_VISIBLE_DISTANCE)))
		return false;

	m_dwBloodTime	= _max(m_dwBloodTime, now) + 1000/m_dwBloodLimit;
	all_time		= _max(all_time, now) + 1000/m_dwBloodLimitAll;
	return true;
}

// The marks grow with the body : a dog 0.8, a boar 1.5. The radius of the model does not tell it, that of a burer is larger than that of a giant,
// and the food in him is his mass, as much as is left of it
float CEntityAlive::GetBloodScale () const
{
	float scale = powf(_max(m_fFood, 0.f)/(100.f*BLOOD_MAN_MASS), 1.f/3.f);
	clamp(scale, 0.5f, 1.7f);
	return scale;
}

bool CEntityAlive::PlaceBloodWallmark(const Fvector& dir, const Fvector& start_pos, 
									  float trace_dist, float wallmark_size,
									  IWallMarkArray *pwallmarks_vector,
									  float level, collide::rq_target target)
{
	if(!SpendBlood(start_pos))
		return true;

	collide::rq_result	result;
	const bool			reach = !!
		Level().ObjectSpace.RayPick(
			start_pos,
			dir,
			trace_dist, 
			target,
			result,
			this
		);

	//если кровь долетела до статического объекта
	if(reach && !result.O)
	{
		//вычислить нормаль к пораженной поверхности
		CDB::TRI*	pTri	= Level().ObjectSpace.GetStaticTris()+result.element;
		Fvector*	pVerts	= Level().ObjectSpace.GetStaticVerts();
		Fvector		normal;
		normal.mknormal(pVerts[pTri->verts[0]], pVerts[pTri->verts[1]], pVerts[pTri->verts[2]]);
		if(-normal.dotproduct(dir) < level)
			return true;

		//вычислить точку попадания
		Fvector end_point;
		end_point.mad(start_pos, dir, result.range);
		PlaceBloodWallmark(result, end_point, wallmark_size, pwallmarks_vector);
	}
	return reach;
}

void CEntityAlive::PlaceBloodWallmark(const collide::rq_result& surface, const Fvector& pos, float wallmark_size, IWallMarkArray *pwallmarks_vector)
{
	CDB::TRI*	pTri	= Level().ObjectSpace.GetStaticTris()+surface.element;
	SGameMtl*	pMaterial = GMLib.GetMaterialByIdx(pTri->material);
	VERIFY(!pwallmarks_vector->empty());

	//добавить отметку на материале
	if(pMaterial->Flags.is(SGameMtl::flBloodmark))
		::Render->add_StaticWallmark(pwallmarks_vector, pos, wallmark_size, pTri, Level().ObjectSpace.GetStaticVerts());
}



void CEntityAlive::StartFireParticles(CWound* pWound)
{
	if(pWound->TypeSize(ALife::eHitTypeBurn)>m_fStartBurnWoundSize)
	{
		if(std::find(m_ParticleWounds.begin(),
			m_ParticleWounds.end(),
			pWound) == m_ParticleWounds.end())
		{
			m_ParticleWounds.push_back(pWound);
		}

		IKinematics* V = smart_cast<IKinematics*>(Visual());

		u16 particle_bone = CParticlesPlayer::GetNearestBone(V, pWound->GetBoneNum());
		VERIFY(particle_bone  < 64 || BI_NONE == particle_bone);

		pWound->SetParticleBoneNum(particle_bone);
		pWound->SetParticleName((*m_pFireParticlesVector)[::Random.randI(0,m_pFireParticlesVector->size())]);

		if(BI_NONE != particle_bone)
		{
			CParticlesPlayer::StartParticles(pWound->GetParticleName(), 
				pWound->GetParticleBoneNum(),
				Fvector().set(0,1,0),
				ID(), 
				u32(float(m_dwMinBurnTime)*::Random.randF(0.5f,1.5f)), false);
		}
		else
		{
			CParticlesPlayer::StartParticles(pWound->GetParticleName(), 
				Fvector().set(0,1,0),
				ID(), 
				u32(float(m_dwMinBurnTime)*::Random.randF(0.5f,1.5f)), false);
		}
	}
}

void CEntityAlive::UpdateFireParticles()
{
	if(m_ParticleWounds.empty()) return;
	
//	WOUND_VECTOR_IT last_it;

	for(WOUND_VECTOR_IT it = m_ParticleWounds.begin(); 
					  it != m_ParticleWounds.end();)
	{
		CWound* pWound = *it;
		float burn_size = pWound->TypeSize(ALife::eHitTypeBurn);

		if(pWound->GetDestroy() || 
			(burn_size>0 && (burn_size<m_fStopBurnWoundSize || !g_Alive())))
		{
			CParticlesPlayer::AutoStopParticles(pWound->GetParticleName(),
												pWound->GetParticleBoneNum(),
												u32(float(m_dwMinBurnTime)*::Random.randF(0.5f,1.5f))
												);
			it = m_ParticleWounds.erase(it);
			continue;
		}
		it++;
	}
}

ALife::ERelationType CEntityAlive::tfGetRelationType	(const CEntityAlive *tpEntityAlive) const
{
	int relation = MONSTER_COMMUNITY::relation(this->monster_community->index(), tpEntityAlive->monster_community->index());

	switch(relation) {
		case 1:		return(ALife::eRelationTypeFriend);		break;
		case 0:		return(ALife::eRelationTypeNeutral);	break;
		case -1:	return(ALife::eRelationTypeEnemy);		break;
		case -2:	return(ALife::eRelationTypeWorstEnemy);	break;
		
		default:	return(ALife::eRelationTypeDummy);		break;
	}
};

bool CEntityAlive::is_relation_enemy(const CEntityAlive *tpEntityAlive) const
{
	return ((tfGetRelationType(tpEntityAlive) == ALife::eRelationTypeEnemy) ||  
		(tfGetRelationType(tpEntityAlive) == ALife::eRelationTypeWorstEnemy));
}

void CEntityAlive::StartBloodDrops			(CWound* pWound)
{
	if(pWound->BloodSize()>m_fStartBloodWoundSize)
	{
		if(std::find(m_BloodWounds.begin(), m_BloodWounds.end(),
			  pWound) == m_BloodWounds.end())
		{
			if(m_BloodWounds.empty())
				m_vBloodPos = Position();
			m_BloodWounds.push_back(pWound);
			pWound->m_fDropTime = 0.f;
		}
	}
}

void CEntityAlive::UpdateBloodDrops()
{
	static float m_fBloodDropTimeMax = pSettings->r_float(BLOOD_MARKS_SECT, "blood_drop_time_max");
	static float m_fBloodDropTimeMin = pSettings->r_float(BLOOD_MARKS_SECT, "blood_drop_time_min");

	if(m_BloodWounds.empty()) return;

	if(!g_Alive())
	{
		m_BloodWounds.clear();
		return;
	}

//	WOUND_VECTOR_IT last_it;

	for(WOUND_VECTOR_IT it = m_BloodWounds.begin(); 
		it != m_BloodWounds.end();)
	{
		CWound* pWound = *it;
		float blood_size = pWound->BloodSize();

		if(pWound->GetDestroy() || blood_size < m_fStopBloodWoundSize)
		{
			it =  m_BloodWounds.erase(it);
			continue;
		}

		if(pWound->m_fDropTime<Device.fTimeGlobal)
		{
			float size_k = blood_size - m_fStopBloodWoundSize;
			size_k = size_k<1.f?size_k:1.f;
			pWound->m_fDropTime = Device.fTimeGlobal + (m_fBloodDropTimeMax - (m_fBloodDropTimeMax-m_fBloodDropTimeMin)*size_k)*Random.randF(0.8f, 1.2f)/_max(_min(m_fBloodAmount, 1.f), EPS);
			VERIFY(m_pBloodDropsVector);
			if(pWound->GetBoneNum() != BI_NONE)
			{
				Fvector pos;
				Fvector pos_distort;
				pos_distort.random_dir();
				pos_distort.mul(0.15f);
				CParticlesPlayer::GetBonePos(this, pWound->GetBoneNum(), Fvector().set(0,0,0), pos);
				pos.add(pos_distort);
				PlaceBloodWallmark(Fvector().set(0.f, -1.f, 0.f),
								pos, m_fBloodMarkDistance, 
								m_fBloodDropSize, &**m_pBloodDropsVector);
			}
		}
		it++;
	}
}

// whoever walks and bleeds marks his way, the more he bleeds the denser : he can be followed
void CEntityAlive::UpdateBloodTrail()
{
	// from under the one who lies it flows by itself
	if(m_BloodWounds.empty() || (m_fBloodAmount <= 1.f) || (BI_NONE != m_BloodPoolBone))
		return;

	float blood_size = 0.f;
	for(WOUND_VECTOR_IT it = m_BloodWounds.begin(); it != m_BloodWounds.end(); ++it)
		blood_size += (*it)->BloodSize();
	clamp(blood_size, m_fStopBloodWoundSize, 1.f);

	// a runner makes several steps between two updates
	PlaceBloodTrail(Position(), blood_size, 4);
}

// from the last mark to this place, one who was moved by a script does not leave a line
void CEntityAlive::PlaceBloodTrail(const Fvector& to, float blood_size, u32 count_max)
{
	const float step = _max(m_fBloodTrailStep/(blood_size*(m_fBloodAmount - 1.f)), 0.1f);

	for(u32 i = 0; m_vBloodPos.distance_to(to) >= step; ++i)
	{
		if(i == count_max)
		{
			m_vBloodPos = to;
			break;
		}
		Fvector way;
		way.sub(to, m_vBloodPos).normalize();
		m_vBloodPos.mad(way, step);

		// the renderer does not turn a mark on a floor as it is asked : of two kinds the one that lies nearer to his way
		FactoryPtr<IWallMarkArray>* smears = way.x*way.z > 0.f ? m_pBloodSmearsVector : m_pBloodSmearsAcrossVector;
		const bool smear = ::Random.randF() < m_fBloodSmearShare*blood_size;
		Fvector pos;
		pos.random_dir().mul(0.15f).add(m_vBloodPos);
		pos.y += 0.5f;
		PlaceBloodWallmark(Fvector().set(0.f, -1.f, 0.f), pos, m_fBloodMarkDistance, 
						(smear ? m_fBloodSmearSize : m_fBloodDropSize)*GetBloodScale()*::Random.randF(0.6f, 1.2f), 
						&**(smear ? smears : m_pBloodDropsVector));
	}
}

// his blood gathers under the worst of his wounds, those of a blast count too
void CEntityAlive::StartBloodPool()
{
	if(m_fBloodAmount <= 1.f)
		return;

	float worst = m_fStopBloodWoundSize;
	for(WOUND_VECTOR::const_iterator it = conditions().wounds().begin(); it != conditions().wounds().end(); ++it)
	{
		const float size = (*it)->BloodSize() + (*it)->TypeSize(ALife::eHitTypeExplosion);
		if((size <= worst) || (BI_NONE == (*it)->GetBoneNum()))
			continue;
		worst			= size;
		m_BloodPoolBone	= (*it)->GetBoneNum();
	}
	m_vBloodPos = Position();
}

// he has got up, or it does not bleed any more
void CEntityAlive::StopBloodPool()
{
	m_BloodPoolBone = BI_NONE;
}

void CEntityAlive::UpdateBloodPool()
{
	if((BI_NONE == m_BloodPoolBone) || (Device.fTimeGlobal < m_fBloodPoolTime))
		return;
	m_fBloodPoolTime = Device.fTimeGlobal + BLOOD_POOL_STEP;

	// it waits for somebody to come
	if(Device.vCameraPosition.distance_to_sqr(Position()) > _sqr(BLOOD_VISIBLE_DISTANCE))
		return;

	Fvector pos;
	smart_cast<IKinematics*>(Visual())->CalculateBones();
	CParticlesPlayer::GetBonePos(this, m_BloodPoolBone, Fvector().set(0.f, 0.f, 0.f), pos);

	// he still falls or is dragged away, it begins where he comes to rest
	if(!pos.similar(m_vBloodPos, 0.05f))
	{
		PlaceBloodTrail		(pos, 1.f, 10);
		m_vBloodPos			= pos;
		m_fBloodPoolSize	= 0.f;
		m_fBloodPoolTime	= Device.fTimeGlobal + BLOOD_POOL_REST_TIME;
		return;
	}

	// as much flows in every second, so it is the area that grows evenly
	const float size = m_fBloodPoolSizeMax*GetBloodScale()*_sqrt(m_fBloodAmount - 1.f);
	if(m_fBloodPoolSize >= size)
	{
		// whoever kicks or drags him away sees that he has more of it
		m_fBloodPoolTime = Device.fTimeGlobal + BLOOD_POOL_REST_TIME;
		return;
	}
	m_fBloodPoolSize = _sqrt(_sqr(m_fBloodPoolSize) + _sqr(size)*BLOOD_POOL_STEP/m_fBloodPoolGrowTime);

	// The renderer chooses a mark and turns it by random numbers, and a mark takes the place of another one of the same look with the same
	// centre : with the same numbers each time it is one pool that grows. What lies under the body does not hold the blood back
	const CRandom random = ::Random;
	::Random.seed(ID());
	PlaceBloodWallmark(Fvector().set(0.f, -1.f, 0.f), Fvector().set(m_vBloodPos.x, m_vBloodPos.y + 0.2f, m_vBloodPos.z), 
					m_fBloodMarkDistance, m_fBloodPoolSize, &**m_pBloodPoolVector, BLOOD_POOL_LEVEL, collide::rqtStatic);
	::Random = random;
}

void CEntityAlive::ScareFlies()
{
	m_fFliesComeTime = _max(m_fFliesComeTime, Device.fTimeGlobal + FLIES_BACK_TIME);
	m_FliesSound.stop();
	if(!m_pFlies)
		return;
	// those who are in the air fly away
	m_pFlies->SetAutoRemove(true);
	m_pFlies->Stop(TRUE);
	m_pFlies = NULL;
}

void CEntityAlive::UpdateFlies()
{
	if(g_Alive() || (m_fBloodAmount <= 1.f) || (m_fFliesTime <= 0.f) || (Device.fTimeGlobal < m_fFliesLookTime))
		return;
	m_fFliesLookTime = Device.fTimeGlobal + FLIES_LOOK_PERIOD;

	IKinematics* V = smart_cast<IKinematics*>(Visual());
	if(!V || (Device.vCameraPosition.distance_to_sqr(Position()) > _sqr(FLIES_DISTANCE)))
	{
		if(m_pFlies)
			ScareFlies	();
		return;
	}
	Fvector pos;
	V->CalculateBones();
	CParticlesPlayer::GetBonePos(this, (BI_NONE == m_BloodPoolBone) ? V->LL_GetBoneRoot() : m_BloodPoolBone, Fvector().set(0.f, 0.f, 0.f), pos);

	const CEnvironment& environment = g_pGamePersistent->Environment();
	const float hour = Level().GetGameDayTimeSec()/3600.f;
	bool scared = !pos.similar(m_vFliesPos, .1f) || (hour < 6.f) || (hour > 21.f) || (environment.CurrentEnv->rain_density > .05f) || (environment.eff_Wind->GetSpeed(pos) > FLIES_WIND);
	m_vFliesPos = pos;
	if(!scared)
	{
		xr_vector<ISpatial*> nearest;
		g_SpatialSpace->q_sphere(nearest, 0, STYPE_REACTTOSOUND, pos, FLIES_FEAR_DISTANCE);
		scared = std::any_of(nearest.begin(), nearest.end(), [this](ISpatial* one)
		{
			const CEntityAlive* visitor = smart_cast<const CEntityAlive*>(one->dcast_CObject());
			return visitor && (visitor != this) && visitor->g_Alive() && (visitor->Position().distance_to(m_vFliesPos) < FLIES_FEAR_DISTANCE);
		});
	}
	if(scared)
	{
		ScareFlies		();
		return;
	}
	if(Device.fTimeGlobal < m_fFliesComeTime)
		return;

	pos.y += .25f;
	if(!m_pFlies)
	{
		m_pFlies		= CParticlesObject::Create(m_szFlies, FALSE);
		m_pFlies->play_at_pos(pos);
		string256		tmp;
		m_FliesSound.create(_GetItem(m_szFliesSounds, ::Random.randI(_GetItemCount(m_szFliesSounds)), tmp), st_Effect, sg_SourceType);
	}
	else if(!m_pFlies->IsPlaying())
		m_pFlies->play_at_pos(pos);
	if(!m_FliesSound._feedback())
		m_FliesSound.play_at_pos(this, pos);
}

void CEntityAlive::save	(NET_Packet &output_packet)
{
	inherited::save(output_packet);
	conditions().save(output_packet);
}

void CEntityAlive::load	(IReader &input_packet)
{
	inherited::load(input_packet);
	conditions().load(input_packet);
}

BOOL	CEntityAlive::net_SaveRelevant		()
{
	return		(TRUE);
}

CEntityConditionSimple* CEntityAlive::create_entity_condition	(CEntityConditionSimple* ec)
{
	if(!ec)
		m_entity_condition		= xr_new<CEntityCondition>(this);
	else
		m_entity_condition		= smart_cast<CEntityCondition*>(ec);
	
	return		(inherited::create_entity_condition(m_entity_condition));
}

/*
float CEntityAlive::GetfHealth	() const
{
	return conditions().health()*100.f;
}

float CEntityAlive::SetfHealth	(float value)
{
	conditions().health() = value/100.f;
	return value;
}
*/
float CEntityAlive::SetfRadiation		(float value)
{
	conditions().radiation() = value/100.f;
	return value;
}
/*
float CEntityAlive::g_Health	() const
{
	return conditions().GetHealth()*100.f;
}
float CEntityAlive::g_MaxHealth	() const
{
	return conditions().GetMaxHealth()*100.f;
}
*/
float CEntityAlive::g_Radiation	()	const
{
	return conditions().GetRadiation()*100.f;
}


DLL_Pure *CEntityAlive::_construct	()
{
	inherited::_construct	();
	if(character_physics_support())m_material_manager		= xr_new<CMaterialManager>(this,character_physics_support()->movement());
	return					(this);
}

u32	CEntityAlive::ef_creature_type	() const
{
	return	(m_ef_creature_type);
}

u32	CEntityAlive::ef_weapon_type	() const
{
	VERIFY	(m_ef_weapon_type != u32(-1));
	return	(m_ef_weapon_type);
}

u32	 CEntityAlive::ef_detector_type	() const
{
	VERIFY	(m_ef_detector_type != u32(-1));
	return	(m_ef_detector_type);
}
void CEntityAlive::PHGetLinearVell(Fvector& velocity)
{
	if(character_physics_support())
	{
		character_physics_support()->PHGetLinearVell(velocity);
	}
	else
		inherited::PHGetLinearVell(velocity);

}

void CEntityAlive::set_lock_corpse(bool b_l_corpse)
{
	if ( b_eating && !b_l_corpse)
	{
		m_used_time = Device.dwTimeGlobal;
	}
	b_eating = b_l_corpse;
}

bool CEntityAlive::is_locked_corpse()
{
	if (!b_eating)
	{
		if ( m_used_time + m_use_timeout > Device.dwTimeGlobal)
		{
			return true;
		}
	}
	return b_eating;
}

CIKLimbsController*	CEntityAlive::character_ik_controller()
{
	if(character_physics_support())
	{
		return character_physics_support()->ik_controller();
	}
	else
	{
		return NULL;
	}
}
CPHSoundPlayer* CEntityAlive::ph_sound_player()
{
	if(character_physics_support())
	{
		return character_physics_support()->ph_sound_player();
	}
	else
	{
		return NULL;
	}
}

float					CEntityAlive::	EffectiveGravity				()
{
	return loose_things::body_gravity();
}

SCollisionHitCallback*	CEntityAlive::	get_collision_hit_callback		()
{
  CCharacterPhysicsSupport *cs=character_physics_support();
  if(cs)return cs->get_collision_hit_callback();
  else return false;
}

bool					CEntityAlive::	set_collision_hit_callback		(SCollisionHitCallback *cc)
{
	CCharacterPhysicsSupport* cs=character_physics_support();
	if(cs)return cs->set_collision_hit_callback(cc);
	else return false;
}

void CEntityAlive::net_Relcase	(CObject *object)
{
	inherited::net_Relcase		(object);
	conditions().remove_links	(object);
}

Fvector CEntityAlive::predict_position	(const float &time_to_check) const
{
	return						(Position());
}

Fvector CEntityAlive::target_position	() const
{
	return						(Position());
}

// of a part that shots meet, others are not looked at
static float surface_area(IKinematics& kinematics, u16 bone_id)
{
	SBoneShape const&		shape = kinematics.LL_GetData(bone_id).shape;
	if (!kinematics.LL_GetBoneVisible(bone_id) || shape.flags.is(SBoneShape::sfNoPickable))
		return				(0.f);

	switch (shape.type) {
		case SBoneShape::stBox : {
			Fvector const&	half_size = shape.box.m_halfsize;
			return			(8.f*(half_size.x*half_size.y + half_size.y*half_size.z + half_size.z*half_size.x));
		}
		case SBoneShape::stSphere :
			return			(4.f*PI*_sqr(shape.sphere.R));
		case SBoneShape::stCylinder :
			return			(2.f*PI*shape.cylinder.m_radius*(shape.cylinder.m_radius + shape.cylinder.m_height));
		default :
			return			(0.f);
	}
}

// a big part is chosen oftener than a small one : of the one who leans out of a cover only that much is seen
Fvector CEntityAlive::get_new_local_point_on_mesh	(u16& bone_id) const
{
	IKinematics* const		kinematics = smart_cast<IKinematics*>(Visual());
	u16 const				count = kinematics ? kinematics->LL_BoneCount() : 0;
	float					area = 0.f;
	for (u16 i=0; i<count; ++i)
		area				+= surface_area(*kinematics,i);

	if (fis_zero(area))
		return				(inherited::get_new_local_point_on_mesh(bone_id));

	area					= ::Random.randF(area);
	bone_id					= 0;
	for (u16 i=0; (i<count) && (area>=0.f); ++i) {
		float const			part_area = surface_area(*kinematics,i);
		if (fis_zero(part_area))
			continue;

		bone_id				= i;
		area				-= part_area;
	}

	// a bit deeper than the surface, or his soles are under the floor
	static float const		depth_factor = .9f;
	SBoneShape const&		shape = kinematics->LL_GetData(bone_id).shape;
	Fvector					direction = Fvector().random_dir(), result;
	switch (shape.type) {
		case SBoneShape::stBox : {
			Fmatrix			transform;
			shape.box.xform_full		(transform);
			transform.transform_tiny	(result,direction.mul(depth_factor));
			break;
		}
		case SBoneShape::stSphere :
			result.mad		(shape.sphere.P,direction,shape.sphere.R*depth_factor);
			break;
		case SBoneShape::stCylinder : {
			Fvector const&	axis = shape.cylinder.m_direction;
			Fvector const	side = Fvector().crossproduct(axis,direction).normalize_safe();
			result.mad		(shape.cylinder.m_center,axis,shape.cylinder.m_height*depth_factor*::Random.randF(-.5f,.5f));
			result.mad		(side,shape.cylinder.m_radius*depth_factor);
			break;
		}
	}
	return					(result);
}

Fvector CEntityAlive::get_point_on_mesh	(u16 bone_id, const Fvector& local_point) const
{
	IKinematics* const		kinematics = smart_cast<IKinematics*>(Visual());
	if (!kinematics || (bone_id >= kinematics->LL_BoneCount()))
		return				(inherited::get_point_on_mesh(bone_id,local_point));

	Fvector					result;
	kinematics->CalculateBones					();
	kinematics->LL_GetTransform(bone_id).transform_tiny	(result,local_point);
	XFORM().transform_tiny	(result);
	return					(result);
}

void	CEntityAlive::		create_anim_mov_ctrl	( CBlend *b, Fmatrix *start_pose, bool local_animation )
{
	bool b_animation_movement_controlled = animation_movement_controlled();
	inherited::create_anim_mov_ctrl( b, start_pose, local_animation ); 
	CCharacterPhysicsSupport *cs = character_physics_support( );
	 if( !b_animation_movement_controlled && cs )
		 cs->on_create_anim_mov_ctrl( );
}

void	CEntityAlive::	destroy_anim_mov_ctrl( )
{
	 inherited::destroy_anim_mov_ctrl(); 
	 CCharacterPhysicsSupport *cs =character_physics_support( );
	 if( cs )
		cs->on_destroy_anim_mov_ctrl( );
}