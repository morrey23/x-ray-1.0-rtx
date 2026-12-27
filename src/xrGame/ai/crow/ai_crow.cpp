////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_crow.cpp
//	Created 	: 13.05.2002
//  Modified 	: 13.05.2002
//	Author		: Dmitriy Iassenev
//	Description : AI Behaviour for monster "Crow"
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "stdafx.h"
#include "../../physicsshell.h"
#include "ai_crow.h"
#include "../../hudmanager.h"
#include "../../level.h"
#include "../../../Include/xrRender/RenderVisual.h"
#include "../../../Include/xrRender/Kinematics.h"
#include "../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../xrEngine/igame_persistent.h"
#include "../../../xrEngine/environment.h"
#include "../../../xrEngine/Wind.h"
#include "../../../xrEngine/xrXRC.h"
#include "../../../xrEngine/GameMtlLib.h"

#include "../../actor.h"
#include "../../ai_sounds.h"
#include "../../script_callback_ex.h"
#include "../../game_object_space.h"
#include "../../script_game_object.h"
#include "../../hit.h"
#ifdef	DEBUG
//#include "../xrphysics/phvalide.h"
#endif

float				g_crow_sit		= .33f;		// how often a crow that looks for a new way takes a place to sit instead

static const float	sit_height		= .205f;	// of the pelvis, where the crow has its middle, over what it stands on
static const float	sit_time		= .3f;		// seconds to fold the wings or to open them
static const float	hop_turn		= .5f;		// so far round with one hop
static const float	quiet_radius	= 14.f;		// nobody alive may be so near to a new place
static const float	scare_radius	= 10.f;		// and who comes so near to a crow scares it
static const float	crouch_radius	= 5.f;
static const float	shot_radius		= 45.f;
static const float	flock_radius	= 20.f;		// these go with the one that is scared
static const float	tree_height		= 9.f;		// so much lower a roof or a pole may be and is still better than a tree: there it is seen

// How a crow sits. Its motions can only fly, so SitCallback turns every bone: heading, pitch and bank of its matrix
// in the space of the crow, in degrees. The feathers of a closed wing and tail lie over each other: so much is left of the length and the width.
static const struct
{
	LPCSTR			bone;
	float			h, p, b;
	float			length, width;
	float			look;			// how much it turns with the head
}
sit_pose[] =
{
	{ "bip01_pelvis",		0.f,	-43.f,	-90.f,	1.f,	1.f		},
	{ "bip01_neck",			0.f,	-50.f,	-90.f,	1.f,	1.f,	.5f	},
	{ "bip01_head",			180.f,	-84.f,	90.f,	1.f,	1.f,	1.f	},
	{ "bip01_tail",			180.f,	62.f,	90.f,	1.f,	.55f	},
	{ "bip01_tail1",		180.f,	66.f,	90.f,	1.f,	.35f	},
	{ "bip01_l_thigh",		0.f,	44.f,	90.f,	1.f,	1.f		},
	{ "bip01_l_calf",		0.f,	-30.f,	90.f,	1.f,	1.f		},
	{ "bip01_l_foot",		0.f,	18.f,	90.f,	1.f,	1.f		},
	{ "bip01_l_toe0",		0.f,	-65.f,	90.f,	1.f,	1.f		},
	{ "bip01_r_thigh",		0.f,	44.f,	90.f,	1.f,	1.f		},
	{ "bip01_r_calf",		0.f,	-30.f,	90.f,	1.f,	1.f		},
	{ "bip01_r_foot",		0.f,	18.f,	90.f,	1.f,	1.f		},
	{ "bip01_r_toe0",		0.f,	-65.f,	90.f,	1.f,	1.f		},
	{ "bip01_l_upperarm",	-40.f,	-46.f,	40.f,	.3f,	.36f	},
	{ "bip01_l_forearm",	-44.f,	-47.f,	33.f,	.32f,	.46f	},
	{ "bip01_l_hand",		-51.f,	-40.f,	45.f,	.76f,	.55f	},
	{ "bip01_l_finger0",	-38.f,	-45.f,	43.f,	.66f,	.4f		},
	{ "bip01_r_upperarm",	40.f,	-46.f,	140.f,	.3f,	.36f	},
	{ "bip01_r_forearm",	44.f,	-47.f,	147.f,	.32f,	.46f	},
	{ "bip01_r_hand",		51.f,	-40.f,	135.f,	.76f,	.55f	},
	{ "bip01_r_finger0",	38.f,	-45.f,	137.f,	.66f,	.4f		},
};
static const u32	sit_pose_count	= sizeof(sit_pose)/sizeof(sit_pose[0]);

void CAI_Crow::SAnim::Load(IKinematicsAnimated* visual, LPCSTR prefix)
{
	const MotionID		&M = visual->ID_Cycle_Safe(prefix);
	if (M)				m_Animations.push_back(M);
	for (int i = 0; (i<MAX_ANIM_COUNT) && (m_Animations.size()<MAX_ANIM_COUNT); ++i){
		string128		sh_anim;
		sprintf_s(sh_anim, "%s_%d", prefix, i);
		const MotionID	&M = visual->ID_Cycle_Safe(sh_anim);
		if (M)			m_Animations.push_back(M);
	}
	R_ASSERT(m_Animations.size());
}

void CAI_Crow::SSound::Load(LPCSTR prefix)
{
	string_path	fn;
	if (FS.exist(fn, "$game_sounds$", prefix, ".ogg")){
		m_Sounds.push_back(ref_sound());
		::Sound->create(m_Sounds.back(), prefix, st_Effect, sg_SourceType);
	}
	for (int i = 0; (i<MAX_SND_COUNT) && (m_Sounds.size()<MAX_SND_COUNT); ++i){
		string64		name;
		sprintf_s(name, "%s_%d", prefix, i);
		if (FS.exist(fn, "$game_sounds$", name, ".ogg")){
			m_Sounds.push_back(ref_sound());
			::Sound->create(m_Sounds.back(), name, st_Effect, sg_SourceType);
		}
	}
	R_ASSERT(m_Sounds.size());

}

void CAI_Crow::SSound::SetPosition(const Fvector& pos)
{
	for (int i = 0; i<(int)m_Sounds.size(); ++i)
		if (m_Sounds[i]._feedback())
			m_Sounds[i].set_position(pos);
}

void CAI_Crow::SSound::Unload()
{
	for (int i = 0; i<(int)m_Sounds.size(); ++i)
		::Sound->destroy(m_Sounds[i]);
}

void cb_OnHitEndPlaying(CBlend* B)
{
	((CAI_Crow*)B->CallbackParam)->OnHitEndPlaying(B);
}

void CAI_Crow::OnHitEndPlaying(CBlend* /**B/**/)
{
	bPlayDeathIdle = true;
}

CAI_Crow::CAI_Crow()
{
	init();
}

CAI_Crow::~CAI_Crow()
{
	// removing all data no more being neded 
	m_Sounds.m_idle.Unload();
	m_Sounds.m_wings.Unload();
}

void CAI_Crow::init()
{
	st_current = eUndef;
	st_target = eFlyIdle;
	vGoalDir.set(10.0f*(Random.randF() - Random.randF()), 10.0f*(Random.randF() - Random.randF()), 10.0f*(Random.randF() - Random.randF()));
	vCurrentDir.set(0, 0, 1);
	vHPB.set(0, 0, 0);
	fDHeading = 0;
	fGoalChangeDelta = 10.f;
	fGoalChangeTime = 0.f;
	fSpeed = 5.f;
	fASpeed = 0.2f;
	fMinHeight = 40.f;
	vVarGoal.set(10.f, 10.f, 100.f);
	fIdleSoundDelta = 10.f;
	fIdleSoundTime = fIdleSoundDelta;
	vPlace.set(0, 0, 0);
	fGoalHeading = 0;
	fHeadTurn = 0;
	fGoalHeadTurn = 0;
	fHeadTurnTime = 0;
	fSit = 0;
	bPlayDeathIdle = false;
}

void CAI_Crow::Load(LPCSTR section)
{
	inherited::Load(section);
	//////////////////////////////////////////////////////////////////////////
	ISpatial*			self = smart_cast<ISpatial*> (this);
	if (self) {
		self->spatial.type &= ~STYPE_VISIBLEFORAI;
		self->spatial.type |= STYPE_REACTTOSOUND;
	}
	//////////////////////////////////////////////////////////////////////////

	// sounds
	m_Sounds.m_idle.Load("monsters\\crow\\idle");
	m_Sounds.m_wings.Load("ambient\\outdoors\\wings");
	// play defaut

	fSpeed = pSettings->r_float(section, "speed");
	fASpeed = pSettings->r_float(section, "angular_speed");
	fGoalChangeDelta = pSettings->r_float(section, "goal_change_delta");
	fMinHeight = pSettings->r_float(section, "min_height");
	vVarGoal = pSettings->r_fvector3(section, "goal_variability");
	fIdleSoundDelta = pSettings->r_float(section, "idle_sound_delta");
	fIdleSoundTime = fIdleSoundDelta + fIdleSoundDelta*Random.randF(-.5f, .5f);
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, "CAI_Crow::Load( LPCSTR section )"));

}

BOOL CAI_Crow::net_Spawn(CSE_Abstract* DC)
{
	BOOL R = inherited::net_Spawn(DC);
	setVisible(TRUE);
	setEnabled(TRUE);

	// animations
	IKinematicsAnimated*	M = smart_cast<IKinematicsAnimated*>(Visual()); R_ASSERT(M);
	m_Anims.m_death.Load(M, "death");
	m_Anims.m_death_dead.Load(M, "death_drop");
	m_Anims.m_death_idle.Load(M, "death_idle");
	m_Anims.m_fly.Load(M, "fly_fwd");
	m_Anims.m_idle.Load(M, "fly_idle");
	SetCallbacks();

	// disable UpdateCL, enable only on HIT
	processing_deactivate();
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, "CAI_Crow::net_Spawn"));
	return		R;
}

void CAI_Crow::net_Destroy()
{
	inherited::net_Destroy();

	m_Anims.m_death.m_Animations.clear();
	m_Anims.m_death_dead.m_Animations.clear();
	m_Anims.m_death_idle.m_Animations.clear();
	m_Anims.m_fly.m_Animations.clear();
	m_Anims.m_idle.m_Animations.clear();
}

// crow update
void CAI_Crow::switch2_FlyUp()
{
	smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_fly.GetRandom());
}
void CAI_Crow::switch2_FlyIdle()
{
	smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_idle.GetRandom());
}
void CAI_Crow::switch2_FlyDown()
{
	smart_cast<IKinematicsAnimated*>(Visual())->LL_PlayCycle(BI_NONE, m_Anims.m_fly.GetRandom(), TRUE, 2.f, 2.f, 1.5f, FALSE, 0, 0);
	fDHeading = 0;
}
void CAI_Crow::switch2_SitIdle()
{
	smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_idle.GetRandom());
	fIdleSoundTime = _min(fIdleSoundTime, Random.randF(4.f, 60.f));
	Msg("PROBE_CROW [%s] sits at [%.1f %.1f %.1f] for %.0f s", *cName(), VPUSH(vPlace), fGoalChangeTime); // PROBE
}
void CAI_Crow::switch2_FlyAway()
{
	smart_cast<IKinematicsAnimated*>(Visual())->LL_PlayCycle(BI_NONE, m_Anims.m_fly.GetRandom(), TRUE, 4.f, 4.f, 2.5f, FALSE, 0, 0);
	::Sound->play_at_pos(m_Sounds.m_wings.GetRandom(), H_Root(), Position());
	fGoalChangeTime = 2.f*fGoalChangeDelta;
	Msg("PROBE_CROW [%s] flies off to [%.1f %.1f %.1f]", *cName(), VPUSH(vGoalDir)); // PROBE
}
void CAI_Crow::switch2_DeathDead()
{
	// AI need to pickup this
	ISpatial*		self = smart_cast<ISpatial*> (this);
	if (self)		self->spatial.type |= STYPE_VISIBLEFORAI;
	//
	smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_death_dead.GetRandom());
}
void CAI_Crow::switch2_DeathFall()
{
	Fvector V;
	V.mul(XFORM().k, fSpeed);
	//	m_PhysicMovementControl->SetVelocity(V);
	smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_death.GetRandom(), TRUE, cb_OnHitEndPlaying, this);
}

void CAI_Crow::state_Flying(float fdt)
{
	// Update position and orientation of the planes
	float fAT = fASpeed * fdt;
	Fvector& vDirection = XFORM().k;

	// Tweak orientation based on last position and goal
	Fvector vOffset;
	vOffset.sub(vGoalDir, Position());

	// First, tweak the pitch
	if (vOffset.y > 1.0){			// We're too low
		vHPB.y += fAT;
		if (vHPB.y > 0.8f)	vHPB.y = 0.8f;
	}
	else if (vOffset.y < -1.0){	// We're too high
		vHPB.y -= fAT;
		if (vHPB.y < -0.8f)vHPB.y = -0.8f;
	}
	else							// Add damping
		vHPB.y *= 0.95f;

	// Now figure out yaw changes
	vOffset.y = 0.0f;
	vDirection.y = 0.0f;

	vDirection.normalize();
	vOffset.normalize();

	float fDot = vDirection.dotproduct(vOffset);
	fDot = (1.0f - fDot) / 2.0f * fAT * 10.0f;

	vOffset.crossproduct(vOffset, vDirection);

	if (vOffset.y > 0.01f)		fDHeading = (fDHeading * 9.0f + fDot) * 0.1f;
	else if (vOffset.y < 0.01f)fDHeading = (fDHeading * 9.0f - fDot) * 0.1f;

	vHPB.x += fDHeading;
	vHPB.z = -fDHeading * 9.0f;


	// Update position
	vOldPosition.set(Position());
	XFORM().setHPB(vHPB.x, vHPB.y, vHPB.z);
	Position().mad(vOldPosition, vDirection, fSpeed*fdt);
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, "state_Flying		(float fdt)"));
}

void CAI_Crow::TurnTo(float heading, float pitch, float step)
{
	vHPB.x = angle_normalize(vHPB.x);
	angle_lerp(vHPB.x, angle_normalize(heading), step, 1.f);
	vHPB.y += clampr(pitch - vHPB.y, -step, step);
	vHPB.z += clampr(-vHPB.z, -step, step);
}

// To its place or away from it: the circles of state_Flying are too wide to meet a point
void CAI_Crow::state_FlyStraight(float fdt)
{
	const bool lands = eFlyDown == st_current;
	const float away = Position().distance_to(vPlace);
	Fvector way;
	way.sub(lands ? vPlace : vGoalDir, Position());
	const float left = way.magnitude();
	if (left < EPS_L)	return;
	way.div(left);

	float heading, pitch;
	way.getHP(heading, pitch);
	clamp(pitch, -.8f, .8f);
	if (lands && away < 3.f){		// it brakes with its breast and is turned already as it will sit
		heading = fGoalHeading;
		pitch = .6f*(1.f - away/3.f);
	}
	TurnTo(heading, pitch, (lands ? 3.f : 5.f)*fdt);

	// Far from the place it flies where it looks, near to it only the way counts
	vOldPosition.set(Position());
	XFORM().setHPB(vHPB.x, vHPB.y, vHPB.z);
	Fvector vDirection;
	vDirection.lerp(XFORM().k, way, away > 8.f ? 8.f/away : 1.f).normalize_safe();
	const float speed = _min(fSpeed, 1.f + (lands ? 1.5f : 3.f)*away);
	Position().mad(vOldPosition, vDirection, _min(speed*fdt, left));

	fSit = _max(fSit - fdt/sit_time, 0.f);
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, "state_FlyStraight		(float fdt)"));
}

void CAI_Crow::state_SitIdle(float fdt)
{
	const float left = angle_difference(vHPB.x, fGoalHeading);
	TurnTo(fGoalHeading, 0.f, 3.f*fdt);
	XFORM().setHPB(vHPB.x, vHPB.y, vHPB.z);
	Position().set(vPlace);
	Position().y += .05f*_sin(PI*_min(left/hop_turn, 1.f));		// it hops while it turns

	// It looks round in jerks
	fHeadTurnTime -= fdt;
	if (fHeadTurnTime <= 0){
		fHeadTurnTime = Random.randF(.3f, 2.5f);
		fGoalHeadTurn = Random.randF(-1.2f, 1.2f);
		if (0 == Random.randI(10))	fGoalHeading += Random.randI(2) ? hop_turn : -hop_turn;
	}
	fHeadTurn += clampr(fGoalHeadTurn - fHeadTurn, -12.f*fdt, 12.f*fdt);

	fSit = _min(fSit + fdt/sit_time, 1.f);
}

// It flies through leaves
static BOOL solid_callback(collide::rq_result& result, LPVOID params)
{
	const CDB::TRI& tri = Level().ObjectSpace.GetStaticTris()[result.element];
	if (GMLib.GetMaterialByIdx(tri.material)->Flags.is(SGameMtl::flPassable))	return TRUE;
	*(bool*)params = false;
	return FALSE;
}

static bool IsFree(const Fvector& from, const Fvector& way, float range)
{
	bool is_free = true;
	collide::rq_results storage;
	Level().ObjectSpace.RayQuery(storage, collide::ray_defs(from, way, range, CDB::OPT_CULL, collide::rqtStatic), solid_callback, &is_free, NULL, NULL);
	return is_free;
}

// The edge of a roof, a ridge, a wall, a pole or a branch: the higher the better, best of all beside another crow
bool CAI_Crow::FindPlace()
{
	struct SPlace
	{
		Fvector		P;
		float		heading;
		float		worth;
	};
	xr_vector<SPlace> places;
	xr_vector<CAI_Crow*> sitting;
	GetSitting(sitting);

	// Not on the land itself, there are slopes everywhere
	xr_vector<bool> can_hold, is_tree;
	for (u32 i = 0; i<GMLib.CountMaterial(); ++i){
		const SGameMtl* material = GMLib.GetMaterialByIdx(u16(i));
		LPCSTR name = *material->m_Name;
		can_hold.push_back(!material->Flags.is_any(SGameMtl::flPassable | SGameMtl::flClimable)
			&& !strstr(name, "earth") && !strstr(name, "dirt") && !strstr(name, "grass") && !strstr(name, "sand") && !strstr(name, "gravel"));
		is_tree.push_back(strstr(name, "tree") || strstr(name, "bush"));
	}

	const Fvector& eye = Actor()->Position();
	const Fvector half = { 5.f, 13.f, 5.f };
	const CDB::TRI* tris = Level().ObjectSpace.GetStaticTris();
	const Fvector* verts = Level().ObjectSpace.GetStaticVerts();
	xrXRC xrc;
	xrc.box_options(0);
	float best = -flt_max;
	for (int i = 0; i<6; ++i){
		const float angle = Random.randF(0.f, PI_MUL_2), away = Random.randF(15.f, 45.f);
		Fvector center = { eye.x + away*_cos(angle), eye.y + 11.f, eye.z + away*_sin(angle) };
		if (0 == i && !sitting.empty()){
			const Fvector& other = sitting[Random.randI(sitting.size())]->vPlace;
			if (other.distance_to(eye) < 60.f)	center = other;
		}
		xrc.box_query(Level().ObjectSpace.GetStaticModel(), center, half);

		// A point at the highest side of everything there that one can stand on
		places.clear_not_free();
		for (const CDB::RESULT* it = xrc.r_begin(); it != xrc.r_end(); ++it){
			const CDB::TRI& tri = tris[it->id];
			if (!can_hold[tri.material])	continue;
			const Fvector v[3] = { verts[tri.verts[0]], verts[tri.verts[1]], verts[tri.verts[2]] };
			Fvector normal;
			normal.mknormal(v[0], v[1], v[2]);
			if (_abs(normal.y) < .6f)	continue;
			int side = 0;
			float highest = -flt_max;
			for (int k = 0; k<3; ++k){
				const float height = .5f*(v[k].y + v[(k + 1)%3].y) + Random.randF(.1f);
				if (height > highest){
					highest = height;
					side = k;
				}
			}
			SPlace place;
			Fvector along, inside;
			along.sub(v[(side + 1)%3], v[side]);
			place.P.mad(v[side], along, Random.randF(.1f, .9f));
			inside.add(v[0], v[1]).add(v[2]).div(3.f).sub(place.P);
			place.P.mad(inside, _min(.06f/_max(inside.magnitude(), EPS_L), 1.f));
			if (_abs(place.P.x - center.x) > half.x || _abs(place.P.z - center.z) > half.z)	continue;	// the rest of a large one

			place.heading = along.getH() + (Random.randI(2) ? 0.f : PI) + Random.randF(-.3f, .3f);
			place.worth = place.P.y - eye.y + Random.randF(3.f) - (is_tree[tri.material] ? tree_height : 0.f);
			float nearest = flt_max;
			for (u32 k = 0; k<sitting.size(); ++k)
				nearest = _min(nearest, sitting[k]->vPlace.distance_to(place.P) - sit_height);
			if (nearest < .6f)	continue;
			if (nearest < 4.f)	place.worth += 5.f;
			if (place.worth > best)	places.push_back(place);
		}
		std::sort(places.begin(), places.end(), [](const SPlace& a, const SPlace& b) { return a.worth > b.worth; });
		for (u32 k = 0; k<_min(places.size(), u32(12)); ++k){
			SPlace& place = places[k];
			if (!CanSitAt(place.P))	continue;
			best = place.worth;
			vPlace.set(place.P.x, place.P.y + sit_height, place.P.z);
			const CEffect_Wind& wind = *g_pGamePersistent->Environment().eff_Wind;
			fGoalHeading = wind.GetSpeed(place.P) > 5.f ? wind.GetDirection().getH() + PI : place.heading;
			break;
		}
	}
	Msg("PROBE_CROW [%s] looks for a place: %s [%.1f %.1f %.1f], %.1f over the actor and %.1f m from him, %d sit", *cName(), best > -flt_max ? "goes to" : "nothing", VPUSH(vPlace), vPlace.y - eye.y, vPlace.distance_to(eye), sitting.size()); // PROBE
	return best > -flt_max;
}

bool CAI_Crow::CanSitAt(const Fvector& place) const
{
	const Fvector down = { 0.f, -1.f, 0.f };
	const Fvector over = { place.x, place.y + 1.f, place.z }, from = { place.x, place.y + .3f, place.z };
	Fvector way;
	way.sub(from, Position());
	const float distance = way.magnitude();
	if (!IsFree(over, down, .95f) || !IsFree(Position(), way.div(distance), distance))	return false;
	// The sky over it, or nobody sees it among the leaves
	collide::rq_result leaves;
	if (Level().ObjectSpace.RayPick(over, Fvector().set(0.f, 1.f, 0.f), 25.f, collide::rqtStatic, leaves, NULL))	return false;

	// The ground has to be lower on some side
	bool is_edge = false;
	for (int i = 0; i<8 && !is_edge; ++i){
		Fvector side, beside;
		side.setHP(PI_DIV_4*float(i), 0.f);
		beside.mad(from, side, 2.5f);
		is_edge = IsFree(from, side, 2.5f) && IsFree(beside, down, 2.3f);
	}
	return is_edge && !FindAlive(place, quiet_radius, quiet_radius);
}

// Up and away from there, in so many seconds
void CAI_Crow::FlyAway(const Fvector& from, float delay)
{
	if (fGoalChangeTime <= delay)	return;
	fGoalChangeTime = delay;
	Fvector away;
	away.sub(vPlace, from);
	const float heading = away.getH();
	for (int i = 0; i<8; ++i){		// not into a wall
		away.setHP(heading + (.3f + .3f*float(i))*Random.randF(-1.f, 1.f), Random.randF(.7f, 1.f));
		vGoalDir.mad(vPlace, away, 35.f);
		if (IsFree(vPlace, away, 35.f))	break;
	}
}

const CEntityAlive* CAI_Crow::FindAlive(const Fvector& place, float radius, float crouch_radius) const
{
	xr_vector<CObject*> nearest;
	Level().ObjectSpace.GetNearest(nearest, place, radius, NULL);
	for (u32 i = 0; i<nearest.size(); ++i){
		const CEntityAlive* entity = smart_cast<const CEntityAlive*>(nearest[i]);
		if (!entity || !entity->g_Alive())	continue;
		SEntityState state;
		const bool crouches = entity->g_State(state) && state.bCrouch;
		if (entity->Position().distance_to(place) < (crouches ? crouch_radius : radius))	return entity;
	}
	return NULL;
}

void CAI_Crow::GetSitting(xr_vector<CAI_Crow*>& crows)
{
	for (u32 i = 0; i<Level().Objects.o_count(); ++i){
		CAI_Crow* crow = smart_cast<CAI_Crow*>(Level().Objects.o_get_by_iterator(i));
		if (crow && crow->HasPlace())	crows.push_back(crow);
	}
}

void CAI_Crow::feel_sound_new(CObject* who, int type, CSound_UserDataPtr /**user_data/**/, const Fvector& Position, float /**power/**/)
{
	if ((type & SOUND_TYPE_WEAPON_SHOOTING) != SOUND_TYPE_WEAPON_SHOOTING || !HasPlace() || Position.distance_to(vPlace) > shot_radius)	return;
	Msg("PROBE_CROW [%s] is scared by a shot of [%s] at %.1f m", *cName(), who ? *who->cName() : "nobody", Position.distance_to(vPlace)); // PROBE
	FlyAway(Position, Random.randF(.4f));
}

void CAI_Crow::SetCallbacks()
{
	IKinematics* K = smart_cast<IKinematics*>(Visual());
	for (u32 i = 0; i<sit_pose_count; ++i){
		CBoneInstance& B = K->LL_GetBoneInstance(K->LL_BoneID(sit_pose[i].bone));
		B.set_callback(bctCustom, SitCallback, this);
		B.set_param(0, float(i));
	}
}

void CAI_Crow::ResetCallbacks()
{
	IKinematics* K = smart_cast<IKinematics*>(Visual());
	for (u32 i = 0; i<sit_pose_count; ++i)
		K->LL_GetBoneInstance(K->LL_BoneID(sit_pose[i].bone)).reset_callback();
	K->CalculateBones_Invalidate();
	K->CalculateBones(TRUE);
}

void CAI_Crow::SitCallback(CBoneInstance* B)
{
	const CAI_Crow* crow = static_cast<const CAI_Crow*>(B->callback_param());
	if (crow->fSit <= 0)	return;
	const auto& pose = sit_pose[iFloor(B->get_param(0))];
	const float part = crow->fSit*crow->fSit*(3.f - 2.f*crow->fSit);

	Fmatrix sits, flies = B->mTransform;
	sits.setHPB(deg2rad(pose.h), deg2rad(pose.p), deg2rad(pose.b));
	sits.mulA_43(Fmatrix().rotateY(crow->fHeadTurn*pose.look));

	// The bone that it hangs on may have lost its shape
	flies.i.normalize();
	flies.k.crossproduct(flies.i, flies.j).normalize();
	flies.j.crossproduct(flies.k, flies.i);

	Fquaternion from, to, now;
	now.slerp(from.set(flies), to.set(sits), part);
	const Fvector place = B->mTransform.c;
	B->mTransform.mk_xform(now, place);
	B->mTransform.i.mul(1.f + (pose.length - 1.f)*part);
	B->mTransform.j.mul(1.f + (pose.width - 1.f)*part);
}

static Fvector vV = { 0, 0, 0 };
void CAI_Crow::state_DeathFall()
{
	Fvector tAcceleration;
	tAcceleration.set(0, -10.f, 0);
	if (m_pPhysicsShell)
	{
		Fvector velocity;
		m_pPhysicsShell->get_LinearVel(velocity);
		if (velocity.y>-0.001f) st_target = eDeathDead;
	}
	else
		st_target = eDeathDead;

	if (bPlayDeathIdle){
		smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_death_idle.GetRandom());
		bPlayDeathIdle = false;
	}
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, "CAI_Crow::state_DeathFall()"));
}

void CAI_Crow::Die(CObject* who)
{
	inherited::Die(who);
	processing_activate();	// enable UpdateCL for dead crows - especially for physics support
	// and do it especially before Creating physics shell or it definitely throws processing enable/disable calls: underflow  
	ResetCallbacks();		// the shell takes the bones
	CreateSkeleton();

	const CGameObject *who_object = smart_cast<const CGameObject*>(who);
	callback(GameObject::eDeath)(lua_game_object(), who_object ? who_object->lua_game_object() : 0);

};
void CAI_Crow::UpdateWorkload(float fdt)
{
	if (o_workload_frame == Device.dwFrame)	return;
	o_workload_frame = Device.dwFrame;
	switch (st_current)		{
	case eFlyIdle:
	case eFlyUp:
		state_Flying(fdt);
		break;
	case eFlyDown:
	case eFlyAway:
		state_FlyStraight(fdt);
		break;
	case eSitIdle:
		state_SitIdle(fdt);
		break;
	case eDeathFall:
		state_DeathFall();
		break;
	}
}
void CAI_Crow::UpdateCL()
{
	inherited::UpdateCL();
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, " CAI_Crow::UpdateCL		()"));
	if (m_pPhysicsShell)	{
		m_pPhysicsShell->Update();
		XFORM().set(m_pPhysicsShell->mXFORM);
	}
}
void CAI_Crow::renderable_Render()
{
	UpdateWorkload(Device.fTimeDelta);
	inherited::renderable_Render();
	o_workload_rframe = Device.dwFrame;
}
void CAI_Crow::shedule_Update(u32 DT)
{
	float fDT = float(DT) / 1000.F;
	spatial.type &= ~STYPE_VISIBLEFORAI;

	inherited::shedule_Update(DT);

	if (st_target != st_current) {
		switch (st_target)	{
		case eFlyUp: 		switch2_FlyUp();	break;
		case eFlyIdle:		switch2_FlyIdle();	break;
		case eFlyDown:		switch2_FlyDown();	break;
		case eSitIdle:		switch2_SitIdle();	break;
		case eFlyAway:		switch2_FlyAway();	break;
		case eDeathFall:	switch2_DeathFall(); break;
		case eDeathDead:	switch2_DeathDead(); break;
		}
		st_current = st_target;
	}

	switch (st_current)		{
	case eFlyIdle:			if (Position().y>vOldPosition.y)	st_target = eFlyUp;		break;
	case eFlyUp:			if (Position().y <= vOldPosition.y)	st_target = eFlyIdle;	break;
	case eFlyAway:			if (Position().distance_to(vPlace) > 12.f)	st_target = eFlyUp;	break;
	case eDeathFall:		state_DeathFall();											break;
	case eFlyDown:
	case eSitIdle:
		if (const CEntityAlive* who = FindAlive(vPlace, scare_radius, crouch_radius)){
			Msg("PROBE_CROW [%s] is scared by [%s] at %.1f m", *cName(), *who->cName(), who->Position().distance_to(vPlace)); // PROBE
			xr_vector<CAI_Crow*> flock;
			GetSitting(flock);
			for (u32 i = 0; i<flock.size(); ++i)
				if (flock[i]->vPlace.distance_to(vPlace) < flock_radius)
					flock[i]->FlyAway(who->Position(), this == flock[i] ? 0.f : Random.randF(.1f, .7f));
		}
		if (fGoalChangeTime <= 0)	st_target = eFlyAway;
		else if (eFlyDown == st_current && Position().similar(vPlace, EPS_L))	st_target = eSitIdle;
		break;
	}
	if ((eDeathFall != st_current) && (eDeathDead != st_current)){
		// At random times, change the direction (goal) of the plane
		if (fGoalChangeTime <= 0 && (eFlyIdle == st_current || eFlyUp == st_current))	{
			fGoalChangeTime += fGoalChangeDelta + fGoalChangeDelta*Random.randF(-0.5f, 0.5f);
			Fvector			vP = Actor()->Position();
			vP.y += +fMinHeight;
			vGoalDir.x = vP.x + vVarGoal.x*Random.randF(-0.5f, 0.5f);
			vGoalDir.y = vP.y + vVarGoal.y*Random.randF(-0.5f, 0.5f);
			vGoalDir.z = vP.z + vVarGoal.z*Random.randF(-0.5f, 0.5f);
			// or it sits down for a while before it goes there
			if (Random.randF() < g_crow_sit && g_pGamePersistent->Environment().CurrentEnv->rain_density <= .3f && FindPlace())	{
				fGoalChangeTime = Random.randF(25.f, 100.f);
				st_target = eFlyDown;
			}
		}
		fGoalChangeTime -= fDT;
		// sounds
		if (fIdleSoundTime <= 0){
			fIdleSoundTime = fIdleSoundDelta + fIdleSoundDelta*Random.randF(-0.5f, 0.5f);
			//if (st_current==eFlyIdle)
			::Sound->play_at_pos(m_Sounds.m_idle.GetRandom(), H_Root(), Position());
		}
		fIdleSoundTime -= fDT;
	}
	m_Sounds.m_idle.SetPosition(Position());
	m_Sounds.m_wings.SetPosition(Position());

	// work
	if (o_workload_rframe == (Device.dwFrame - 1));
	else					UpdateWorkload(fDT);
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, " CAI_Crow::shedule_Update		(u32 DT)"));
}

// Core events
void CAI_Crow::net_Export(NET_Packet& P)					// export to server
{
	R_ASSERT(Local());

	u8					flags = 0;
	P.w_float(GetfHealth());

	P.w_u32(Level().timeServer());
	P.w_u8(flags);

	P.w_vec3(Position());

	float				yaw, pitch, bank;
	XFORM().getHPB(yaw, pitch, bank);

	P.w_float(yaw);

	P.w_float(yaw);
	P.w_float(pitch);
	P.w_float(0);

	P.w_u8(u8(g_Team()));
	P.w_u8(u8(g_Squad()));
	P.w_u8(u8(g_Group()));
}
//---------------------------------------------------------------------
void CAI_Crow::net_Import(NET_Packet& P)
{
	R_ASSERT(Remote());

	float health;
	P.r_float(health);
	SetfHealth(health);

	P.r_u32();
	P.r_u8();

	P.r_vec3(Position());

	float				yaw, pitch, bank = 0, roll = 0;

	P.r_float(yaw);
	P.r_float(yaw);
	P.r_float(pitch);
	P.r_float(roll);

	id_Team = P.r_u8();
	id_Squad = P.r_u8();
	id_Group = P.r_u8();

	XFORM().setHPB(yaw, pitch, bank);
	VERIFY2(valid_pos(Position()), dbg_valide_pos_string(Position(), this, " CAI_Crow::net_Import	(NET_Packet& P)"));
}
//---------------------------------------------------------------------
void CAI_Crow::HitSignal(float /**HitAmount/**/, Fvector& /**local_dir/**/, CObject* who, s16 /**element/**/)
{
	//bool				first_time = !!g_Alive(); 
	//	bool				first_time = !PPhysicsShell(); 
	SetfHealth(0);
	//set_death_time		()	;
	if (eDeathDead != st_current)
	{
		//		if (first_time)	Die			(who);
		st_target = eDeathFall;
	}
	else smart_cast<IKinematicsAnimated*>(Visual())->PlayCycle(m_Anims.m_death_dead.GetRandom());
}
//---------------------------------------------------------------------
void CAI_Crow::HitImpulse(float	/**amount/**/, Fvector& /**vWorldDir/**/, Fvector& /**vLocalDir/**/)
{
}
//---------------------------------------------------------------------
void CAI_Crow::CreateSkeleton()
{
	m_pPhysicsShell = P_build_Shell(this, false, (BONE_P_MAP*)0);//P_build_SimpleShell(this,0.3f,false);
	m_pPhysicsShell->SetMaterial(smart_cast<IKinematics*>(Visual())->LL_GetData(smart_cast<IKinematics*>(Visual())->LL_GetBoneRoot()).game_mtl_idx);
}

//void CAI_Crow::Hit	(float P, Fvector &dir, CObject* who, s16 element,Fvector p_in_object_space, float impulse, ALife::EHitType hit_type)
void	CAI_Crow::Hit(SHit* pHDS)
{
	//	inherited::Hit	(P,dir,who,element,p_in_object_space,impulse/100.f, hit_type);
	SHit	HDS = *pHDS;
	HDS.impulse /= 100.f;
	inherited::Hit(&HDS);

	const CGameObject *who_object = smart_cast<const CGameObject*>(pHDS->who);
	callback(GameObject::eHit)(lua_game_object(), who_object ? who_object->lua_game_object() : 0);
}

BOOL CAI_Crow::UsedAI_Locations()
{
	return		(FALSE);
}

void CAI_Crow::create_physic_shell()
{
	// do not delete!!!
}
