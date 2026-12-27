#include "stdafx.h"
#pragma hdrstop

#include "Fog.h"
#include "IGame_Level.h"
#include "IGame_Persistent.h"
#include "Environment.h"
#include "Rain.h"

ENGINE_API int			ps_fog_kind			= -1;

static const float		grid_step			= 22.f;		// metres
enum					EKind				{ kNone, kLow, kThick, kFire, kRain, kStale };

// Its own for every day and every question, from 0 to 1.
static float GetHash(u32 day, u32 question)
{
	u32						n		= day * 374761393u + question * 668265263u + 1013904223u;
	n						= (n ^ (n >> 13)) * 1274126177u;
	n						= (n ^ (n >> 16)) * 2246822519u;
	return					float((n ^ (n >> 13)) & 0xffff) / 65535.f;
}

static float GetStep(float from, float to, float at)
{
	const float				share	= clampr((at - from) / (to - from), 0.f, 1.f);
	return					share * share * (3.f - 2.f * share);
}

CEffect_Fog::CEffect_Fog() : m_floor(0.f), m_open(0.f), m_next(0), m_is_known(false)
{
	m_layer.top				= 0.f;
	m_layer.soft			= 1.f;
	m_layer.thickness		= 0.f;
	m_layer.color.set		(1.f, 1.f, 1.f);
	m_layer.motes			= 0.f;
	m_corner[0]				= m_corner[1] = type_max(int);
}

// One place in a frame. The fog lies in the hollows, so what counts are the lowest of them, and it follows the eye slowly.
void CEffect_Fog::UpdateFloor()
{
	const Fvector&			eye		= Device.vCameraPosition;
	const int				corner[2]	= { iFloor(eye.x / grid_step) - GRID / 2, iFloor(eye.z / grid_step) - GRID / 2 };
	if (corner[0] != m_corner[0] || corner[1] != m_corner[1]) {
		if (_abs(corner[0] - m_corner[0]) > GRID || _abs(corner[1] - m_corner[1]) > GRID)
			m_is_known		= false;
		m_corner[0]			= corner[0];
		m_corner[1]			= corner[1];
		m_next				= 0;
	}
	if (m_next == GRID * GRID)
		return;

	// where nothing is known yet the fog may not hang in the air
	do {
		const Fvector		from	= { (corner[0] + int(m_next % GRID)) * grid_step, eye.y + 60.f, (corner[1] + int(m_next / GRID)) * grid_step };
		collide::rq_result	result;
		m_heights[m_next]	= g_pGameLevel->ObjectSpace.RayPick(from, Fvector().set(0.f, -1.f, 0.f), 160.f, collide::rqtStatic, result, NULL) ? from.y - result.range : flt_max;
	} while (++m_next < GRID * GRID && !m_is_known);
}

// A cellar or a laboratory has no weather, a house has windows.
void CEffect_Fog::UpdateOpen()
{
	const u32				count	= m_is_known ? 3 : 200;
	u32						open	= 0;
	for (u32 i = 0; i < count; ++i) {
		Fvector				up;
		up.random_dir		();
		up.y				= _abs(up.y);
		collide::rq_result	result;
		open				+= !g_pGameLevel->ObjectSpace.RayPick(Device.vCameraPosition, up, 300.f, collide::rqtStatic, result, NULL);
	}
	m_open					= m_is_known ? m_open + (float(open) / float(count) - m_open) * (1.f - expf(-Device.fTimeDelta / 2.5f)) : float(open) / float(count);
}

void CEffect_Fog::OnFrame(u32 day, float time)
{
	m_layer.thickness		= 0.f;
	m_layer.motes			= 0.f;
	if (!g_pGameLevel)
		return;

	CEnvDescriptorMixer&	env		= *g_pGamePersistent->Environment().CurrentEnv;
	const float				hour	= time / 3600.f;
	const float				sun		= _max(env.sun_color.x, _max(env.sun_color.y, env.sun_color.z));
	const float				own		= GetHash(day, 2);		// how thick, how high
	const float				chance	= GetHash(day, 1);
	EKind					kind;
	float					much;
	if (ps_fog_kind >= 0) {
		kind				= EKind(ps_fog_kind);
		much				= 1.f;
	}
	else if (hour < 11.f) {
		kind				= chance < .3f ? kNone : chance < .75f ? kLow : kThick;
		much				= GetStep(3.f, 5.f, hour) * (1.f - GetStep(8.5f, 10.5f, hour)) * (1.f - GetStep(.15f, .5f, sun)) * (1.f - clampr(env.rain_density * 3.f, 0.f, 1.f));
	}
	else {
		kind				= GetHash(day, 3) < .3f ? kFire : kNone;
		much				= GetStep(11.f, 15.f, hour) * (1.f - GetStep(19.f, 21.f, hour)) * GetStep(.5f, .8f, sun);
	}
	// it pours now more and now less, sheets of water go over the land
	const float				pours	= env.rain_density * env.rain_density * (.8f + .3f * _sin(Device.fTimeGlobal * .21f) + .2f * _sin(Device.fTimeGlobal * .57f + 1.f));
	if (ps_fog_kind < 0 && pours > much) {
		kind				= kRain;
		much				= pours;
	}
	UpdateFloor				();
	UpdateOpen				();

	float					heights	[GRID * GRID];
	CopyMemory				(heights, m_heights, sizeof(heights));
	const u32				low		= GRID * GRID / 8;		// the very lowest may be a well
	std::nth_element		(heights, heights + low, heights + GRID * GRID);
	if (heights[low] == flt_max)
		return;
	// who stands in the lowest place of all has it up to his knees or to his belt, and not over his head
	collide::rq_result		under;
	const float				own_floor	= g_pGameLevel->ObjectSpace.RayPick(Device.vCameraPosition, Fvector().set(0.f, -1.f, 0.f), 6.f, collide::rqtStatic, under, NULL) ? Device.vCameraPosition.y - under.range : flt_max;
	const float				floor	= _min(heights[low], own_floor);
	m_floor					= m_is_known ? m_floor + (floor - m_floor) * (1.f - expf(-Device.fTimeDelta / 6.f)) : floor;
	m_is_known				= true;
	const float				sky		= GetStep(.003f, .02f, m_open);
	if (ps_fog_kind < 0 && sky < .5f) {
		kind				= kStale;
		much				= 1.f - 2.f * sky;
	}
	else if (kind != kStale)
		much				*= _max(2.f * sky - 1.f, 0.f);
	if (kind == kNone || much <= .001f)
		return;

	switch (kind) {
	case kLow:
		m_layer.top			= m_floor + (.25f + .9f * own) * much;
		m_layer.soft		= .2f;
		m_layer.thickness	= (.16f + .24f * GetHash(day, 4)) * much;
		m_layer.color.set	(.50f, .51f, .48f);		// lighter than the clouds over it, it would be snow
		break;
	case kThick:
		m_layer.top			= m_floor + 14.f;
		m_layer.soft		= 9.f;
		m_layer.thickness	= (.06f + .1f * own) * much;
		m_layer.color.set	(.62f, .63f, .60f);
		break;
	case kFire:
		m_layer.top			= m_floor + 25.f;
		m_layer.soft		= 30.f;
		m_layer.thickness	= (.008f + .016f * own) * much;
		m_layer.color.set	(.58f, .53f, .45f);
		// the sun is a dull disc in it, and all the light that is left is yellow
		env.sun_color.mul	(Fvector().lerp(Fvector().set(1.f, 1.f, 1.f), Fvector().set(.84f, .71f, .55f), much));
		env.sky_color.mul	(Fvector().lerp(Fvector().set(1.f, 1.f, 1.f), Fvector().set(.90f, .82f, .70f), much));
		env.fog_color.mul	(Fvector().lerp(Fvector().set(1.f, 1.f, 1.f), Fvector().set(.98f, .89f, .76f), much));
		break;
	case kRain:
		m_layer.top			= m_floor + 60.f;
		m_layer.soft		= 20.f;
		m_layer.thickness	= .045f * much;
		m_layer.color.set	(.66f, .69f, .70f);
		break;
	case kStale:			// it is thickest at the floor, and a lamp has a cone of dust under it
		m_layer.top			= own_floor + .5f;
		m_layer.soft		= 1.8f;
		m_layer.thickness	= .055f * much;
		m_layer.color.set	(.50f, .49f, .34f);		// damp, dust and old smoke
		m_layer.motes		= .22f * much;
		break;
	default:				NODEFAULT;
	}
}

float CEffect_Fog::GetClear(const Fvector& from, const Fvector& to) const
{
	if (m_layer.thickness <= 0.f)
		return				1.f;
	// what lies between the top and that height
	const auto				sum		= [&](float height) { const float above = height - m_layer.top; return above < 0.f ? above : m_layer.soft * (1.f - expf(-above / m_layer.soft)); };
	const float				up		= to.y - from.y;
	const float				share	= _abs(up) > .01f ? (sum(to.y) - sum(from.y)) / up : expf(-_max(from.y - m_layer.top, 0.f) / m_layer.soft);
	return					expf(-m_layer.thickness * share * from.distance_to(to));
}
