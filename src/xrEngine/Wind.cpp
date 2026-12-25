#include "stdafx.h"
#pragma hdrstop

#include "Wind.h"
#include "Rain.h"
#include "igame_persistent.h"
#include "environment.h"
#include "igame_level.h"
#include "xr_area.h"
#include "xr_object.h"
#include "GameMtlLib.h"
#include "render.h"

ENGINE_API float			ps_wind_speed		= -1.f;
ENGINE_API float			ps_smoke_amount		= 1.f;

static const float			max_speed			= 20.f;		// metres a second at wind_strength_factor 1
static const float			far_radius			= 14.f;		// where things are born around the camera, in a strong wind farther up the wind
static const float			lost_radius			= 26.f;
static const u32			max_born			= 8;		// of a kind in a frame
static const u32			max_dust			= 300;		// puffs of dust and of smoke
static const float			smoke_cell			= 3.f;		// metres
static const float			smoke_step			= .25f;		// seconds
static const u32			max_smoke			= 1500;		// cells

struct CEffect_Wind::SKind
{
	float					from;		// speed of the wind that lifts the first of them
	float					storm;		// and how many there are in a storm
	float					size[2];
	float					fall;		// metres a second in still air
	float					carry;		// share of the wind's speed that it takes in the air
	float					slide;		// and on the ground
	float					rest;		// how high its middle is when it lies, for a size of 1
	bool					on_roofs;	// comes only from there
};

const CEffect_Wind::SKind	CEffect_Wind::kinds	[KINDS] =
{
	//	from	storm	size				fall	carry	slide	rest	on_roofs
	{	3.f,	1000.f,	{ .035f, .07f },	1.2f,	.65f,	.12f,	.15f,	false	},	// leaf
	{	7.f,	14.f,	{ .11f, .16f },		1.4f,	.60f,	.20f,	.08f,	false	},	// paper
	{	6.f,	80.f,	{ .08f, .15f },		1.8f,	.55f,	.15f,	.12f,	false	},	// straw
	{	11.f,	6.f,	{ .14f, .26f },		9.f,	.35f,	.22f,	.05f,	true	},	// plate
	{	9.f,	6.f,	{ .22f, .38f },		5.f,	.50f,	.45f,	.85f,	false	},	// twig
};

struct CEffect_Wind::SSide
{
	Fvector					way;
	s64						step;		// from GetCell of a cell to that of the next one
};

const CEffect_Wind::SSide	CEffect_Wind::sides	[SIDES] =		// two by two, the second is the back of the first
{
	{ { 1.f, 0.f, 0.f }, 1 },				{ { -1.f, 0.f, 0.f }, -1 },
	{ { 0.f, 1.f, 0.f }, s64(1) << 21 },	{ { 0.f, -1.f, 0.f }, -(s64(1) << 21) },
	{ { 0.f, 0.f, 1.f }, s64(1) << 42 },	{ { 0.f, 0.f, -1.f }, -(s64(1) << 42) },
};

static float GetHash(int x, int y)
{
	u32						n		= u32(x) * 374761393u + u32(y) * 668265263u;
	n						= (n ^ (n >> 13)) * 1274126177u;
	return					float((n ^ (n >> 16)) & 0xffff) / 65535.f;
}

// Smooth, from 0 to 1, the next hill is about two steps away.
static float GetHills(float x, float y)
{
	const float				cell_x	= floorf(x), cell_y = floorf(y);
	float					u		= x - cell_x, v = y - cell_y;
	u						*= u * (3.f - 2.f * u);
	v						*= v * (3.f - 2.f * v);
	const int				i		= int(cell_x), k = int(cell_y);
	const float				low		= GetHash(i, k) * (1.f - u) + GetHash(i + 1, k) * u;
	const float				high	= GetHash(i, k + 1) * (1.f - u) + GetHash(i + 1, k + 1) * u;
	return					low * (1.f - v) + high * v;
}

static bool RayPick(const Fvector& from, const Fvector& way, float range, float& distance)
{
	collide::rq_result		result;
	if (!g_pGameLevel->ObjectSpace.RayPick(from, way, range, collide::rqtStatic, result, NULL))
		return				false;
	distance				= result.range;
	return					true;
}

CEffect_Wind::CEffect_Wind()
{
	snd_Ambient.create		("ambient\\rnd_outdoor\\rnd_wind_tree", st_Effect, sg_Undefined);
	m_direction.set			(0.f, 0.f, 1.f);
	m_travelled.set			(0.f, 0.f);
	m_begin					= ::Random.randF(0.f, 1000.f);
	m_smoke_in				= 0.f;
}

CEffect_Wind::~CEffect_Wind()
{
	snd_Ambient.destroy		();
}

//////////////////////////////////////////////////////////////////////////
// How hard it blows

float CEffect_Wind::GetSpeed(const Fvector& place) const
{
	const float				x		= place.x - m_travelled.x, z = place.z - m_travelled.y;
	const float				gust	= GetHills(x / 30.f, z / 30.f) * .65f + GetHills(x / 11.f + 31.f, z / 11.f) * .35f;
	return					g_pGamePersistent->Environment().wind_strength_factor * max_speed * (.45f + 1.1f * gust * gust);
}

Fvector2 CEffect_Wind::GetLean(const Fvector& place, float height) const
{
	const float				speed	= GetSpeed(place) / max_speed;
	const float				push	= speed * (.35f + .65f * speed) * .95f / (1.f + height * .9f);	// tall ones are stiffer
	// swings the slower, the taller it is; what is low only follows the gusts
	const float				phase	= Device.fTimeGlobal * 7.f / _sqrt(_max(height, .3f)) + place.x * .9f + place.z * .7f;
	const float				swing	= .4f * _min(1.f, height / 3.f);
	const float				along	= push * (1.f + swing * _sin(phase));
	const float				across	= push * swing * .5f * _sin(phase * .77f + 1.3f);
	return					Fvector2().set(m_direction.x * along - m_direction.z * across, m_direction.z * along + m_direction.x * across);
}

Fvector CEffect_Wind::GetDrift(const Fvector& from, float height) const
{
	if (height <= 0.f)
		return				Fvector().set(0.f, 0.f, 0.f);
	const float				speed	= GetSpeed(from) / max_speed;
	const float				time	= Device.fTimeGlobal;
	// a flame licks to all sides, and in a wind it is torn faster
	const float				licks	= (.06f + .22f * speed) * _min(height, 2.f);
	const float				along	= speed * 1.8f * height * height / (height + .8f) + licks * _sin(time * (5.f + 9.f * speed) - height * 3.f + from.x);
	const float				across	= licks * _sin(time * (3.7f + 6.f * speed) - height * 2.3f + from.z);
	return					Fvector().set(m_direction.x * along - m_direction.z * across, 0.f, m_direction.z * along + m_direction.x * across);
}

// The weather says how hard it may blow at most. Up to there it rises and falls in the course of minutes.
void CEffect_Wind::UpdateStrength()
{
	CEnvironment&			environment	= g_pGamePersistent->Environment();
	const float				now			= Device.fTimeGlobal + m_begin;
	const float				mood		= GetHills(now / 110.f, 3.7f) * .7f + GetHills(now / 35.f, 11.2f) * .3f;
	const float				share		= clampr((mood - .2f) / .6f, 0.f, 1.f);
	const float				speed		= ps_wind_speed < 0.f ? environment.CurrentEnv->wind_velocity * (.4f + .6f * share * share * (3.f - 2.f * share)) : ps_wind_speed;
	environment.wind_strength_factor	= clampr(speed / max_speed, 0.f, 1.f);

	const float				wanders		= (GetHills(now / 60.f, 23.f) - .5f) * deg2rad(50.f);
	m_direction.setHP		(environment.CurrentEnv->wind_direction + wanders, 0.f);
	m_travelled.mad			(m_travelled, Fvector2().set(m_direction.x, m_direction.z), (1.5f + speed * .9f) * Device.fTimeDelta);
}

//////////////////////////////////////////////////////////////////////////
// What flies

// On whatever is the highest there, so also on a roof, or for leaves in the air over the ground.
bool CEffect_Wind::Born(Item& item, EKind kind) const
{
	const SKind&			behaves		= kinds[kind];
	const Fvector&			eye			= Device.vCameraPosition;
	const float				angle		= ::Random.randF(0.f, PI_MUL_2);
	const float				away		= _sqrt(::Random.randF()) * far_radius;
	const Fvector			down		= { 0.f, -1.f, 0.f };
	const float				up_wind		= 1.f + 9.f * g_pGamePersistent->Environment().wind_strength_factor;
	Fvector					from		= { eye.x + away * _cos(angle) - m_direction.x * up_wind, eye.y + 20.f, eye.z + away * _sin(angle) - m_direction.z * up_wind };
	float					distance, under;
	if (!RayPick(from, down, 45.f, distance))
		return				false;
	from.y					-= distance;
	const bool				is_roof		= RayPick(Fvector().set(from.x, from.y - .5f, from.z), down, 12.f, under) && under > 1.5f;
	if (behaves.on_roofs && !is_roof)
		return				false;

	item.kind				= kind;
	item.size				= ::Random.randF(behaves.size[0], behaves.size[1]);
	item.floor				= from.y;
	item.climb				= 0.f;
	item.P.set				(from.x, from.y + behaves.rest * item.size, from.z);
	item.lies				= true;
	if (kind == kLeaf && !is_roof && ::Random.randI(3)) {
		item.P.y			+= ::Random.randF(.5f, 6.f);
		item.lies			= false;
	}
	item.speed.set			(0.f, 0.f, 0.f);
	const float				heading		= ::Random.randF(0.f, PI_MUL_2);
	item.axis.set			(_cos(heading), 0.f, _sin(heading));
	item.angle				= item.lies ? 0.f : ::Random.randF(0.f, PI_MUL_2);
	item.turn				= ::Random.randF(0.f, PI_MUL_2);
	item.age				= 0.f;
	item.life				= ::Random.randF(9.f, 24.f);
	item.look_in			= ::Random.randF(0.f, .2f);
	item.picture			= ::Random.randI(4);
	return					true;
}

// Is there a wall in its way, and how does the ground go on to where it will be at the next look.
void CEffect_Wind::Look(Item& item) const
{
	item.look_in			= .12f * ::Random.randF(.8f, 1.2f);
	const Fvector			down		= { 0.f, -1.f, 0.f };
	const float				above		= 1.2f;		// it may have come under a slope a little
	float					distance;
	Fvector					way			= { item.speed.x, 0.f, item.speed.z };
	const float				speed		= way.magnitude();
	if (speed > .3f) {
		way.div				(speed);
		if (RayPick(Fvector().set(item.P.x, item.P.y + .15f, item.P.z), way, speed * item.look_in + item.size + .1f, distance)) {
			item.speed.x	*= -.1f;
			item.speed.z	*= -.1f;
		}
	}
	const Fvector			from		= { item.P.x + item.speed.x * item.look_in, item.P.y + above, item.P.z + item.speed.z * item.look_in };
	const float				floor		= RayPick(from, down, 30.f + above, distance) ? from.y - distance : item.P.y - 30.f;
	item.climb				= (floor - item.floor) / item.look_in;
	if (floor < item.floor - .4f) {			// over the edge of a roof
		item.floor			= floor;
		item.climb			= 0.f;
	}
}

void CEffect_Wind::Move(Item& item, float dt) const
{
	const SKind&			behaves		= kinds[item.kind];
	const float				wind		= GetSpeed(item.P);
	item.age				+= dt;
	item.look_in			-= dt;
	if (item.look_in < 0.f)
		Look				(item);
	item.floor				+= item.climb * dt;

	const float				lying		= item.floor + behaves.rest * item.size;
	if (item.lies && item.P.y > lying + .25f)
		item.lies			= false;

	const float				share		= item.lies ? (wind > behaves.from ? behaves.slide : 0.f) : behaves.carry;
	const float				follows		= _min(1.f, dt * (item.lies ? 5.f : item.kind == kPlate ? .7f : 2.5f));
	item.speed.x			+= (m_direction.x * wind * share - item.speed.x) * follows;
	item.speed.z			+= (m_direction.z * wind * share - item.speed.z) * follows;
	if (item.lies) {
		item.speed.y		= 0.f;
		item.P.y			= lying;
		// a gust picks it up; a plate only slides, a twig jumps as it rolls
		if (item.kind != kPlate && wind > behaves.from && ::Random.randF() < dt * (wind - behaves.from) * .35f) {
			item.lies		= false;
			item.speed.y	= ::Random.randF(.08f, .22f) * wind;
		}
	} else {
		const float			rises		= wind * .4f * (GetHills(item.P.x * .3f + Device.fTimeGlobal * .7f, item.P.z * .3f) * 2.f - 1.f);
		if (behaves.fall > 4.f)
			item.speed.y	-= 9.8f * dt;
		else
			item.speed.y	+= (rises - behaves.fall - item.speed.y) * _min(1.f, dt * 4.f);
	}
	item.P.mad				(item.speed, dt);
	if (!item.lies && item.P.y <= lying) {
		item.P.y			= lying;
		const bool			jumps		= item.kind == kTwig && item.speed.y < -1.2f;
		item.speed.y		*= -.35f;
		item.lies			= !jumps;
	}

	if (item.kind == kTwig) {						// a ball of twigs rolls
		item.axis.set		(m_direction.z, 0.f, -m_direction.x);
		item.angle			+= _sqrt(_sqr(item.speed.x) + _sqr(item.speed.z)) / item.size * dt;
	} else if (!item.lies) {
		item.angle			+= (3.f + wind * .6f) * dt * (item.picture & 1 ? 1.f : -1.f);
		item.turn			+= 1.7f * dt;
	} else {										// lies down flat and trembles
		const float			flat		= floorf(item.angle / PI + .5f) * PI;
		item.angle			+= (flat - item.angle) * _min(1.f, dt * 6.f);
		if (wind > behaves.from * .7f)
			item.angle		+= _sin(Device.fTimeGlobal * 23.f + item.turn * 7.f) * dt * 2.5f;
	}
}

void CEffect_Wind::UpdateItems()
{
	const float				dt			= _min(Device.fTimeDelta, .1f);
	const float				speed		= g_pGamePersistent->Environment().wind_strength_factor * max_speed;
	u32						counts	[KINDS]	= {};
	for (u32 i = 0; i < items.size(); ) {
		Move				(items[i], dt);
		if (items[i].age > items[i].life || items[i].P.distance_to(Device.vCameraPosition) > lost_radius) {
			items[i]		= items.back();
			items.pop_back	();
			continue;
		}
		++counts[items[i].kind];
		++i;
	}
	for (u32 kind = 0; kind < KINDS; ++kind) {
		const float			share		= clampr((speed - kinds[kind].from) / (max_speed * .85f - kinds[kind].from), 0.f, 1.f);
		const float			wanted		= kinds[kind].storm * share * _sqrt(share);
		Item				item;
		for (u32 i = 0; i < max_born && float(counts[kind] + i) < wanted; ++i)
			if (Born(item, EKind(kind)))
				items.push_back	(item);
	}
}

bool CEffect_Wind::IsOpen(const Fvector& place)
{
	return					!g_pGameLevel->ObjectSpace.RayTest(place, Fvector().set(0.f, 1.f, 0.f), 50.f, collide::rqtStatic, NULL, NULL);
}

void CEffect_Wind::AddDust(const Fvector& place, const Fvector& normal, LPCSTR material)
{
	static const struct
	{
		LPCSTR				name;
		Fvector				color;
		float				much;
	}						dusts	[]	=
	{
		{ "stucco", { 1.f, .96f, .90f }, 1.f }, { "concrete", { .84f, .83f, .80f }, 1.f }, { "shifer", { .82f, .82f, .80f }, 1.f }, { "bricks", { .86f, .57f, .45f }, 1.f },
		{ "flooring_tile", { .94f, .93f, .90f }, .8f }, { "asphalt", { .58f, .57f, .55f }, .8f }, { "gravel", { .78f, .74f, .68f }, 1.f }, { "sand", { .96f, .86f, .68f }, 1.2f },
		{ "earth", { .76f, .67f, .54f }, 1.f }, { "dirt", { .68f, .58f, .47f }, 1.f }, { "grass", { .70f, .62f, .48f }, .7f }, { "wood", { .84f, .69f, .51f }, .5f }, { "tree", { .74f, .61f, .46f }, .5f }
	};
	u32						kind		= 0;
	while (kind < sizeof(dusts) / sizeof(dusts[0]) && !strstr(material, dusts[kind].name))
		++kind;
	if (kind == sizeof(dusts) / sizeof(dusts[0]) || dust.size() > max_dust - 40 || place.distance_to(Device.vCameraPosition) > 45.f)
		return;
	const Fvector			before		= Fvector().mad(place, normal, .1f);
	const bool				is_open		= IsOpen(before);
	if (is_open && g_pGamePersistent->Environment().eff_Rain->GetWetness() > .25f)
		return;
	const float				much		= dusts[kind].much;
	for (u32 i = 0; i < 3; ++i) {
		Dust				puff;
		puff.P				= before;
		puff.speed.random_dir	(normal, deg2rad(40.f)).mul(::Random.randF(.5f, 2.4f) * much);
		puff.color			= dusts[kind].color;
		puff.size			= ::Random.randF(.06f, .12f);
		puff.spread			= ::Random.randF(.6f, 1.2f) * much;
		puff.drag			= 2.6f;
		puff.drift			= is_open ? .4f : 0.f;
		puff.turn			= ::Random.randF(0.f, PI_MUL_2);
		puff.alpha			= .6f * _min(much, 1.f);
		puff.come			= .06f;
		puff.age			= 0.f;
		puff.life			= ::Random.randF(1.4f, 3.2f);
		dust.push_back		(puff);
	}
}

void CEffect_Wind::AddSmoke(const Fvector& place, const Fvector& way, float much)
{
	if (dust.size() >= max_dust || place.distance_to(Device.vCameraPosition) > 60.f)
		return;
	Dust					puff;
	puff.P.mad				(place, way, ::Random.randF(.1f, .35f));
	puff.speed.random_dir	(way, deg2rad(14.f)).mul(::Random.randF(2.f, 7.f));
	puff.speed.y			+= .4f;
	puff.color.set			(.80f, .82f, .86f);
	puff.size				= ::Random.randF(.05f, .10f);
	puff.spread				= ::Random.randF(.5f, .9f) * (1.f + much);
	puff.drag				= 2.2f;
	puff.drift				= IsOpen(place) ? .5f : 0.f;
	puff.turn				= ::Random.randF(0.f, PI_MUL_2);
	puff.alpha				= .09f + .3f * much;
	puff.come				= .08f;
	puff.age				= 0.f;
	puff.life				= ::Random.randF(1.2f, 2.2f) * (1.f + 1.5f * much);
	dust.push_back			(puff);
}

// Puffs of dust over bare ground, where a gust sweeps it. None as long as the ground is wet.
void CEffect_Wind::UpdateDust()
{
	const float				from		= 6.f;		// speed of the wind that begins to lift it
	const float				most		= 90.f;
	const float				dt			= _min(Device.fTimeDelta, .1f);
	for (u32 i = 0; i < dust.size(); ) {
		Dust&				puff		= dust[i];
		const float			slower		= expf(-puff.drag * dt);
		puff.age			+= dt;
		puff.P.mad			(puff.speed, dt).mad(m_direction, GetSpeed(puff.P) * puff.drift * dt);
		puff.size			+= puff.spread * dt;
		puff.speed.mul		(slower);
		puff.spread			*= slower;
		if (puff.age < puff.life)
			++i;
		else {
			puff			= dust.back();
			dust.pop_back	();
		}
	}

	const CEnvironment&		environment	= g_pGamePersistent->Environment();
	const float				speed		= environment.wind_strength_factor * max_speed;
	const float				wanted		= most * environment.eff_Rain->GetDryness() * clampr((speed - from) / (max_speed * .85f - from), 0.f, 1.f);
	for (u32 i = 0; i < 3 && float(dust.size()) < wanted; ++i) {
		const float			angle		= ::Random.randF(0.f, PI_MUL_2);
		const float			away		= _sqrt(::Random.randF()) * 26.f;
		const Fvector&		eye			= Device.vCameraPosition;
		Fvector				place		= { eye.x + away * _cos(angle) - m_direction.x * 10.f, eye.y + 15.f, eye.z + away * _sin(angle) - m_direction.z * 10.f };
		collide::rq_result	result;
		if (!g_pGameLevel->ObjectSpace.RayPick(place, Fvector().set(0.f, -1.f, 0.f), 40.f, collide::rqtStatic, result, NULL))
			continue;
		place.y				-= result.range;
		LPCSTR				ground		= *GMLib.GetMaterialByIdx(g_pGameLevel->ObjectSpace.GetStaticTris()[result.element].material)->m_Name;
		const bool			is_bare		= strstr(ground, "earth") || strstr(ground, "dirt") || strstr(ground, "sand") || strstr(ground, "gravel") || strstr(ground, "asphalt");
		if (!is_bare || GetSpeed(place) < from)
			continue;
		Dust				puff;
		puff.size			= ::Random.randF(1.f, 2.6f);
		puff.P.set			(place.x, place.y + puff.size * .3f, place.z);
		puff.speed.set		(0.f, .35f, 0.f);
		puff.color.set		(.66f, .60f, .51f);
		puff.spread			= puff.size * .5f;
		puff.drag			= 0.f;
		puff.drift			= .55f;
		puff.alpha			= .42f;
		puff.age			= 0.f;
		puff.life			= ::Random.randF(1.6f, 3.4f);
		puff.come			= puff.life * .5f;
		puff.turn			= ::Random.randF(0.f, PI_MUL_2);
		dust.push_back		(puff);
	}
}

//////////////////////////////////////////////////////////////////////////
// The smoke that stays

// Three numbers in one, so all cells are equally far from the next one on the same side.
u64 CEffect_Wind::GetCell(const Fvector& place)
{
	const int				middle	= 1 << 20;
	return					u64(iFloor(place.x / smoke_cell) + middle) | u64(iFloor(place.y / smoke_cell) + middle) << 21 | u64(iFloor(place.z / smoke_cell) + middle) << 42;
}

float CEffect_Wind::GetThickness(const Smoke& in)
{
	const float				most	= .6f;		// a hand is seen through any smoke
	return					most * (1.f - expf(-ps_smoke_amount * in.amount / most));
}

float CEffect_Wind::GetClear(const Fvector& from, const Fvector& to) const
{
	if (smoke.empty())
		return				1.f;
	const float				length		= from.distance_to(to);
	const u32				steps		= iCeil(length / smoke_cell * 2.f);
	float					thickness	= 0.f;
	for (u32 i = 0; i < steps; ++i) {
		const xr_map<u64, Smoke>::const_iterator	in	= smoke.find(GetCell(Fvector().lerp(from, to, (float(i) + .5f) / float(steps))));
		if (in != smoke.end())
			thickness		+= GetThickness(in->second) * length / float(steps);
	}
	return					expf(-thickness);
}

void CEffect_Wind::AddSmoke(const Fvector& place, float shots, float time)
{
	if (time > 0.f) {
		const Source		source	= { place, shots / time, time };
		sources.push_back	(source);
		return;
	}
	const u64				cell	= GetCell(place);
	xr_map<u64, Smoke>::iterator	in	= smoke.find(cell);
	if (in == smoke.end()) {
		if (smoke.size() >= max_smoke)
			return;
		const Smoke			fresh	= { place, 0.f, 0.f, 0, 0, IsOpen(place) };
		in					= smoke.insert(std::make_pair(cell, fresh)).first;
	}
	in->second.amount		+= shots * .13f;
}

// The cell on that side, a new one if enough flows there, or NULL. A ray asks for the wall between two cells once in their life.
CEffect_Wind::Smoke* CEffect_Wind::FindNext(u64 cell, Smoke& from, u32 side, float flow, int& rays)
{
	const u8				there	= u8(1 << side), back = u8(1 << (side ^ 1));
	const xr_map<u64, Smoke>::iterator	next	= smoke.find(cell + sides[side].step);
	const bool				is_new	= next == smoke.end();
	if (!is_new && (from.asked & there))
		return				&next->second;
	if (rays <= 0 || (is_new && (smoke.size() >= max_smoke * 9 / 10 || flow < (from.is_open ? .02f : .002f))))
		return				NULL;

	from.asked				|= there;
	--rays;
	float					distance;
	if (!is_new) {
		Smoke&				other	= next->second;
		Fvector				way		= Fvector().sub(other.P, from.P);
		const float			length	= way.magnitude();
		other.asked			|= back;
		if (!RayPick(from.P, way.div(length), length, distance))
			return			&other;
		other.walls			|= back;
		from.walls			|= there;
		return				NULL;
	}
	// straight on as far as there is room
	const float				gap		= .3f;		// before a wall
	const float				room	= RayPick(from.P, sides[side].way, smoke_cell + gap, distance) ? distance - gap : smoke_cell;
	const Fvector			place	= Fvector().mad(from.P, sides[side].way, room);
	if (GetCell(place) != cell + sides[side].step) {
		from.walls			|= there;
		return				NULL;
	}
	--rays;
	const Smoke				fresh	= { place, 0.f, 0.f, back, 0, IsOpen(place) };
	return					&smoke.insert(std::make_pair(cell + sides[side].step, fresh)).first->second;
}

// Under a roof it goes evenly to all sides, under the sky with the wind and soon there is nothing left of it.
void CEffect_Wind::SpreadSmoke()
{
	int						rays	= 64;
	for (xr_map<u64, Smoke>::iterator it = smoke.begin(); it != smoke.end(); ++it) {
		Smoke&				in		= it->second;
		const float			wind	= in.is_open ? _min(GetSpeed(in.P) * .5f / smoke_cell, 1.4f) : 0.f;
		for (u32 side = 0; side < SIDES && in.amount > 0.f; ++side) {
			if (in.walls & (1 << side))
				continue;
			const float		flow	= in.amount * smoke_step * (.28f + wind * _max(m_direction.dotproduct(sides[side].way), 0.f));
			Smoke* const	next	= FindNext(it->first, in, side, flow, rays);
			if (next)
				next->gain	+= flow;
			if (next || (in.is_open && !(in.walls & (1 << side))))
				in.gain		-= flow;
		}
	}
	for (xr_map<u64, Smoke>::iterator it = smoke.begin(); it != smoke.end(); ) {
		Smoke&				in		= it->second;
		in.amount			= _max(in.amount + in.gain, 0.f) / (1.f + smoke_step * (.02f + .03f * in.amount + (in.is_open ? .2f : 0.f)));
		in.gain				= 0.f;
		if (in.amount < .001f)
			smoke.erase		(it++);
		else
			++it;
	}
}

// As large puffs, most of them near the camera and before it: what is farther is hidden by them.
void CEffect_Wind::ShowSmoke()
{
	const float				most		= 130.f;	// puffs
	const float				life		= 6.5f;
	const float				picture		= .26f * 2.f / PI;		// share of a puff that covers, on the average of its texture and of its life
	const Fvector&			eye			= Device.vCameraPosition;
	const auto				GetWeight	= [&eye](const Smoke& in) {
		const Fvector		to			= { in.P.x - eye.x, (in.P.y - eye.y) * 3.f, in.P.z - eye.z };
		const float			thickness	= GetThickness(in);
		if (thickness < .01f || to.square_magnitude() > _sqr(45.f))
			return			0.f;
		const bool			is_before	= to.x * Device.vCameraDirection.x + to.z * Device.vCameraDirection.z > -2.f;
		return				thickness * (is_before ? 1.f : .35f) / (1.f + _sqr(to.square_magnitude() / _sqr(10.f)));
	};
	float					sum			= 0.f;
	for (xr_map<u64, Smoke>::const_iterator it = smoke.begin(); it != smoke.end(); ++it)
		sum					+= GetWeight(it->second);
	for (xr_map<u64, Smoke>::const_iterator it = smoke.begin(); it != smoke.end() && dust.size() < max_dust; ++it) {
		const Smoke&		in			= it->second;
		const float			weight		= GetWeight(in);
		if (!weight)
			continue;
		// the fewer there are of them, the more each of them covers; thin smoke needs only a few
		const bool			is_at_wall	= !!(in.walls & (1 | 2 | 16 | 32));		// on the other side of it they would be seen too
		const float			size		= _min(2.4f + .12f * in.P.distance_to(eye), is_at_wall ? 3.f : 4.f);
		const float			covers		= GetThickness(in) * _sqr(smoke_cell) * smoke_cell / (_sqr(2.f * size) * picture);
		const float			count		= _min(_min(most * weight / sum, 3.f), covers / .1f);
		if (::Random.randF() > count * smoke_step / life)
			continue;
		Dust				puff;
		puff.P				= in.P;
		for (u32 i = 0; i < 3; ++i)
			puff.P[i]		+= ::Random.randF(in.walls & (2 << i * 2) ? 0.f : -.5f, in.walls & (1 << i * 2) ? 0.f : .5f) * smoke_cell;
		puff.speed.random_dir	().mul(::Random.randF(.05f, .2f));
		puff.color.set		(.74f, .75f, .78f);
		puff.life			= life * ::Random.randF(.75f, 1.25f);
		puff.spread			= size * .3f / puff.life;
		puff.size			= size * .85f;
		puff.drag			= 0.f;
		puff.drift			= in.is_open ? .5f : 0.f;
		puff.turn			= ::Random.randF(0.f, PI_MUL_2);
		puff.alpha			= _min(covers / count, .7f);
		puff.come			= puff.life * .5f;
		puff.age			= 0.f;
		dust.push_back		(puff);
	}
}

void CEffect_Wind::UpdateSmoke()
{
	if (Device.dwPrecacheFrame || ps_smoke_amount <= 0.f) {		// a level begins, or there shall be none
		smoke.clear			();
		sources.clear		();
		return;
	}
	m_smoke_in				-= Device.fTimeDelta;
	if (m_smoke_in > 0.f)
		return;
	m_smoke_in				= smoke_step;
	for (u32 i = 0; i < sources.size(); ) {
		AddSmoke			(sources[i].P, sources[i].shots * smoke_step);
		sources[i].life		-= smoke_step;
		if (sources[i].life > 0.f)
			++i;
		else {
			sources[i]		= sources.back();
			sources.pop_back	();
		}
	}
	SpreadSmoke				();
	ShowSmoke				();
}

//////////////////////////////////////////////////////////////////////////

void CEffect_Wind::UpdateSound()
{
	const float				speed		= GetSpeed(Device.vCameraPosition) / max_speed;
	if (speed < .1f) {
		if (snd_Ambient._feedback())
			snd_Ambient.stop_deffered	();
		return;
	}
	if (!snd_Ambient._feedback()) {
		snd_Ambient.play	(0, sm_Looped);
		snd_Ambient.set_range	(20.f, 40.f);
	}
	if (snd_Ambient._feedback()) {
		// quieter under a roof, as the rain
		CObject*			viewer		= g_pGameLevel->CurrentViewEntity();
		const float			open		= viewer && viewer->renderable_ROS() ? 1.f - 2.f * (.3f - _min(viewer->renderable_ROS()->get_luminocity_hemi(), .3f)) : 1.f;
		snd_Ambient.set_position	(Fvector().mad(Device.vCameraPosition, m_direction, -8.f).add(Fvector().set(0.f, 8.f, 0.f)));
		snd_Ambient.set_volume		(clampr((speed - .1f) * 1.3f, 0.f, 1.f) * open);
		snd_Ambient.set_frequency	(.85f + .3f * _min(speed, 1.f));
	}
}

void CEffect_Wind::OnFrame()
{
	if (!g_pGameLevel)		return;
	UpdateStrength			();
	UpdateItems				();
	UpdateDust				();
	UpdateSmoke				();
	UpdateSound				();
}

void CEffect_Wind::Render()
{
	if (!g_pGameLevel || items.empty())	return;
	m_pRender->Render		(*this);
}

void CEffect_Wind::RenderDust()
{
	if (!g_pGameLevel || dust.empty())	return;
	m_pRender->RenderDust	(*this);
}
