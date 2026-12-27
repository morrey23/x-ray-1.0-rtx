#include "stdafx.h"
#include "BodyPiece.h"
#include "entity_alive.h"
#include "Level.h"
#include "../Include/xrRender/RenderVisual.h"
#include "../Include/xrRender/Kinematics.h"
#include "../xrEngine/vis_common.h"
#include "../xrEngine/bone.h"
#include "animation_utils.h"

#define PIECE_GRAVITY			9.81f
#define PIECE_FRICTION			6.f		// metres in a second that a second on the floor takes away
#define PIECE_BOUNCE_SPEED		1.2f	// what strikes slower does not jump off
#define PIECE_MARK_SPEED		1.f		// and leaves no blood
#define PIECE_BLOOD_KEPT		.88f	// of its blood after each mark, by a limb or a head
#define PIECE_BLOOD_KEPT_SMALL	.45f	// by a lump of meat
#define PIECE_BLOOD_LEAST		.12f	// it is dry
#define PIECE_KICK_BLOOD		.6f		// a kick shakes some more out of it
#define PIECE_KICK_PERIOD		100
#define PIECE_KICK_DISTANCE		.45f	// from the middle of him
#define PIECE_KICK_SPEED		1.2f	// who walks slower steps over it
#define PIECE_SMALL				.09f	// half of its length, in metres
#define PIECE_FLOOR				.3f		// what is steeper is a wall
#define PIECE_SINK_TIME			2000	// then it is in the floor
#define PIECE_DROP_TIME			4000	// it has met nothing
#define PIECE_STUMP_MARKS		5		// of blood, where a limb was torn off
#define PIECE_TRAIL_STEP		.3f		// metres between the marks of one that is carried
#define PIECE_JAWS				.16f	// from the head bone of a dog to its teeth

xr_vector<CBodyPiece*>	CBodyPiece::m_Pieces;
u32						CBodyPiece::m_dwLimit = 0;
u32						CBodyPiece::m_dwLifeTime = 0;

void CBodyPiece::Load			(LPCSTR section)
{
	m_dwLimit				= _max(pSettings->r_u32(section, "pieces_limit"), u32(1));
	m_dwLifeTime			= _max(1000*pSettings->r_u32(section, "pieces_time"), u32(PIECE_SINK_TIME));
}

CBodyPiece::CBodyPiece			(IRenderVisual* visual, EKind kind, const Fmatrix& place, const Fvector& velocity, float size, IWallMarkArray* marks, float mark_size) :
	inherited				(true)
{
	m_kind					= kind;
	m_state					= eFlies;
	m_turn					= place;
	m_turn.c.set			(0.f, 0.f, 0.f);
	m_size					= size;
	m_velocity				= velocity;
	m_spin.random_dir		().mul(::Random.randF(4.f, 16.f));
	m_normal.set			(0.f, 1.f, 0.f);
	m_marks					= marks;
	m_mark_size				= mark_size;
	m_blood					= 1.f;
	m_kick_time				= 0;
	m_beast					= u16(-1);
	m_mark_position			= place.c;
	m_iLifeTime				= (eDrop == kind) ? PIECE_DROP_TIME : m_dwLifeTime;

	renderable.visual		= visual;
	PKinematics				(visual)->CalculateBones(TRUE);
	const vis_data& vis		= visual->getVisData();
	vis.box.getcenter		(m_middle);
	place.transform_tiny	(m_position, m_middle);
	m_turn_before.set		(m_turn);
	m_position_before		= m_position;
	m_step_time				= 0.f;
	m_step					= 0.f;
	vis.box.getsize			(m_half);
	m_half.mul				(size*.5f);

	spatial.type			= STYPE_RENDERABLE;
	spatial.sphere.R		= vis.sphere.R*size;
	UpdatePlace				();
	spatial_register		();
	Engine.Sheduler.Register(this, TRUE);

	if (eSolid != kind)
		return;
	m_Pieces.push_back		(this);
	if (m_Pieces.size() > m_dwLimit)
	{
		CBodyPiece& oldest	= *m_Pieces[m_Pieces.size() - 1 - m_dwLimit];
		oldest.m_iLifeTime	= _min(oldest.m_iLifeTime, int(PIECE_SINK_TIME));
	}
}

CBodyPiece* CBodyPiece::TearLimb	(IKinematics& body, const Fmatrix& place, LPCSTR model, u16 bone, const Fvector& velocity, IWallMarkArray* marks, float mark_size)
{
	IRenderVisual* visual	= Render->model_Create(model);
	IKinematics& limb		= *PKinematics(visual);
	u64		visible			= 0;
	for (u16 i = 0; i < body.LL_BoneCount(); ++i)
		if (body.LL_GetBoneVisible(i) && find_in_parents(bone, i, body))
			visible			|= u64(1) << i;
	limb.LL_SetBonesVisible	(visible);

	// what is hidden shrinks into the root, so that is where the joint has to be
	const Fmatrix joint		= body.LL_GetTransform(bone);
	const Fvector root		= limb.LL_GetData(limb.LL_GetBoneRoot()).bind_transform.c;
	Fmatrix	to_limb, limb_place;
	to_limb.invert			(joint);
	to_limb.c.add			(root);
	for (u16 i = 0; i < limb.LL_BoneCount(); ++i)
		if (visible & (u64(1) << i))
		{
			// nothing moves it any more
			CBoneInstance& instance		= limb.LL_GetBoneInstance(i);
			instance.set_callback		(bctCustom, NULL, NULL, TRUE);
			instance.mTransform.mul_43	(to_limb, body.LL_GetTransform(i));
		}
	limb_place.mul_43		(place, joint);
	const Fvector at		= limb_place.c;
	limb_place.transform_tiny	(limb_place.c, Fvector().invert(root));
	CBodyPiece* piece		= xr_new<CBodyPiece>(visual, eSolid, limb_place, velocity, 1.f, marks, mark_size);

	body.LL_SetBoneVisible	(bone, FALSE, TRUE);
	body.CalculateBones_Invalidate	();
	body.CalculateBones		(TRUE);
	StainStump				(body, place, at, marks);
	StainStump				(limb, piece->renderable.xform, at, marks);
	return					piece;
}

void CBodyPiece::Carry			(const CEntityAlive& beast)
{
	m_state					= eCarried;
	m_beast					= beast.ID();
}

bool CBodyPiece::FollowBeast	()
{
	const CEntityAlive* beast	= smart_cast<const CEntityAlive*>(Level().Objects.net_Find(m_beast));
	if (!beast || !beast->IsCarryingLimb())
		return				false;

	IKinematics& body		= *PKinematics(beast->Visual());
	const u16 head			= body.LL_BoneID("bip01_head");
	Fvector	jaws, neck;
	beast->XFORM().transform_tiny	(jaws, body.LL_GetTransform(head).c);
	beast->XFORM().transform_tiny	(neck, body.LL_GetTransform(body.LL_GetData(head).GetParentID()).c);
	const Fvector ahead		= Fvector().sub(jaws, neck).normalize_safe();

	// its longest side lies across, the heavier end hangs
	const Fvector across	= Fvector().mad(beast->XFORM().i, Fvector().set(0.f, -1.f, 0.f), .35f).normalize_safe();
	const Fvector longest	= ((m_half.x > m_half.y) && (m_half.x > m_half.z)) ? m_turn.i : ((m_half.y > m_half.z) ? m_turn.j : m_turn.k);
	Turn					(Fvector().crossproduct(longest, across), acosf(clampr(longest.dotproduct(across), -1.f, 1.f)));
	m_position.mad			(jaws, ahead, PIECE_JAWS);
	return					true;
}

void CBodyPiece::LeaveBlood		(const collide::rq_result& surface, const Fvector& at)
{
	if (m_blood < PIECE_BLOOD_LEAST)
		return;
	CEntityAlive::PlaceBloodWallmark	(surface, at, m_mark_size*m_blood*::Random.randF(.5f, 1.f), m_marks);
	m_blood					*= (m_half.x + m_half.y + m_half.z > 3.f*PIECE_SMALL) ? PIECE_BLOOD_KEPT : PIECE_BLOOD_KEPT_SMALL;
	m_mark_position			= m_position;
}

// A man, a beast or the player who comes along drives it before him
void CBodyPiece::FindKick		()
{
	if ((Device.dwTimeGlobal < m_kick_time) || (Device.vCameraPosition.distance_to_sqr(m_position) > _sqr(40.f)))
		return;
	m_kick_time				= Device.dwTimeGlobal + PIECE_KICK_PERIOD;

	xr_vector<ISpatial*>	nearest;
	g_SpatialSpace->q_sphere	(nearest, 0, STYPE_REACTTOSOUND, m_position, 2.f);
	for (ISpatial* one : nearest)
	{
		const CEntityAlive* walker	= smart_cast<const CEntityAlive*>(one->dcast_CObject());
		const u32 count		= walker && walker->g_Alive() ? walker->ps_Size() : 0;
		if ((count < 2) || (walker->ID() == m_beast) || (walker->Position().distance_to_xz(m_position) > PIECE_KICK_DISTANCE) || (_abs(walker->Position().y - m_position.y) > .6f))
			continue;
		const CObject::SavedPosition before = walker->ps_Element(count - 2), now = walker->ps_Element(count - 1);
		const Fvector way	= Fvector().sub(now.vPosition, before.vPosition);
		const float speed	= way.magnitude()/_max(float(now.dwTime - before.dwTime)*.001f, .001f);
		if ((speed < PIECE_KICK_SPEED) || (speed > 15.f) || (way.dotproduct(Fvector().sub(m_position, walker->Position())) < 0.f))
			continue;

		m_velocity.mul		(Fvector(way).normalize_safe(), speed*1.4f).mad(Fvector().random_dir(), .6f);
		m_velocity.y		= .6f + .25f*speed;
		m_spin.random_dir	().mul(::Random.randF(6.f, 16.f));
		m_state				= eFlies;
		m_blood				= _max(m_blood, PIECE_KICK_BLOOD);
		return;
	}
}

void CBodyPiece::Blow			(const Fvector& place, float radius)
{
	for (CBodyPiece* piece : m_Pieces)
	{
		const Fvector away	= Fvector().sub(piece->m_position, place);
		const float power	= 1.f - away.magnitude()/radius;
		if ((power <= 0.f) || (piece->m_iLifeTime < PIECE_SINK_TIME))
			continue;
		piece->m_velocity.mul	(Fvector(away).normalize_safe(), 9.f*power).mad(Fvector().random_dir(), 3.f*power);
		piece->m_velocity.y	+= 5.f*power;
		piece->m_spin.random_dir	().mul(::Random.randF(8.f, 25.f));
		piece->m_state		= eFlies;
		piece->m_blood		= 1.f;
	}
}

void CBodyPiece::LeaveTrail		()
{
	collide::rq_result		surface;
	const Fvector down		= {0.f, -1.f, 0.f};
	if ((m_position.distance_to(m_mark_position) >= PIECE_TRAIL_STEP) && Level().ObjectSpace.RayPick(m_position, down, 1.5f, collide::rqtStatic, surface, NULL))
	{
		m_mark_position		= m_position;
		CEntityAlive::PlaceBloodWallmark	(surface, Fvector().mad(m_position, down, surface.range), m_mark_size*m_blood*::Random.randF(.25f, .6f), m_marks);
		m_blood				= _max(m_blood*.98f, PIECE_BLOOD_LEAST);
	}
}

void CBodyPiece::StainStump		(IKinematics& body, const Fmatrix& place, const Fvector& joint, IWallMarkArray* marks)
{
	for (u32 i = 0; i < PIECE_STUMP_MARKS; ++i)
	{
		const Fvector dir	= Fvector().random_dir();
		::Render->add_SkeletonWallmark	(&place, &body, marks, Fvector().mad(joint, dir, -.4f), dir, ::Random.randF(.06f, .12f));
	}
}

CBodyPiece::~CBodyPiece			()
{
	const xr_vector<CBodyPiece*>::iterator it = std::find(m_Pieces.begin(), m_Pieces.end(), this);
	if (it != m_Pieces.end())
		m_Pieces.erase		(it);
}

void CBodyPiece::shedule_Update	(u32 dt)
{
	inherited::shedule_Update	(dt);
	if (m_bDead)
		return;

	// after a pause of the game it goes on from where it was
	const float time		= _min(dt*.001f, .1f);
	m_turn_before.set		(m_turn);
	m_position_before		= m_position;
	m_step_time				= Device.fTimeGlobal;
	m_step					= time;
	if (eCarried == m_state)
	{
		if (FollowBeast())
			LeaveTrail		();
		else
		{
			m_state			= eFlies;
			m_velocity.set	(0.f, 0.f, 0.f);
		}
	}
	else if ((eSolid == m_kind) && (m_iLifeTime < PIECE_SINK_TIME))
		m_position.y		-= 2.f*GetExtent(Fvector().set(0.f, 1.f, 0.f))*time*1000.f/PIECE_SINK_TIME;
	else if (eFlies == m_state)
		Fly					(time);
	else if (eRolls == m_state)
		Roll				(time);
	if ((eSolid == m_kind) && ((eRolls == m_state) || (eLies == m_state)) && (m_iLifeTime >= PIECE_SINK_TIME))
		FindKick			();
	if ((eLies == m_state) && (m_iLifeTime >= PIECE_SINK_TIME))
		return;
	UpdatePlace				();
}

void CBodyPiece::renderable_Render	()
{
	if (eCarried == m_state)
	{
		if (FollowBeast())
			UpdateTransform	(m_turn, m_position);
	}
	else if (!m_position.similar(m_position_before, EPS) || (eFlies == m_state) || (eRolls == m_state))
	{
		const float	part	= (m_step > EPS) ? clampr((Device.fTimeGlobal - m_step_time)/m_step, 0.f, 1.f) : 1.f;
		Fquaternion	now, shown;
		Fmatrix	turn;
		now.set				(m_turn);
		turn.rotation		(shown.slerp(m_turn_before, now, part));
		UpdateTransform		(turn, Fvector().lerp(m_position_before, m_position, part));
	}
	::Render->set_Transform	(&renderable.xform);
	::Render->add_Visual	(renderable.visual);
}

void CBodyPiece::Fly			(float time)
{
	m_velocity.y			-= PIECE_GRAVITY*time;
	Fvector	dir				= m_velocity;
	const float speed		= dir.magnitude();
	if (speed < EPS_L)
		return;
	dir.div					(speed);

	if (eDrop == m_kind)
	{
		// the head of a drop is at +z of its model
		m_turn.k			= dir;
		Fvector::generate_orthonormal_basis	(m_turn.k, m_turn.j, m_turn.i);
	}
	else
		Turn				(m_spin, m_spin.magnitude()*time);

	collide::rq_result		surface;
	if (Level().ObjectSpace.RayPick(m_position, dir, speed*time + GetExtent(dir), collide::rqtStatic, surface, NULL))
		Strike				(dir, surface);
	else
		m_position.mad		(dir, speed*time);
}

void CBodyPiece::Strike			(const Fvector& dir, const collide::rq_result& surface)
{
	const Fvector normal	= GetNormal(dir, surface);
	const float speed		= -m_velocity.dotproduct(normal);
	Fvector	at;
	at.mad					(m_position, dir, surface.range);

	if (speed > PIECE_MARK_SPEED)
		LeaveBlood			(surface, at);
	if (eDrop == m_kind)
	{
		PSI_destroy			();
		return;
	}

	const float extent		= GetExtent(normal);
	m_position.mad			(at, normal, extent);
	m_velocity.mad			(normal, speed);
	if ((speed > PIECE_BOUNCE_SPEED) || (normal.y < PIECE_FLOOR))
		m_velocity.mul		(.6f).mad(normal, _max(speed*::Random.randF(.15f, .35f), .3f));
	else
	{
		m_state				= eRolls;
		m_normal			= normal;
	}
	m_spin.crossproduct		(normal, m_velocity).div(_max(extent, .01f));
}

void CBodyPiece::Roll			(float time)
{
	// down the slope, if the floor does not hold it
	m_velocity.y			-= PIECE_GRAVITY*time;
	m_velocity.mad			(m_normal, -m_velocity.dotproduct(m_normal));
	Fvector	dir				= m_velocity;
	const float speed		= _max(dir.magnitude() - PIECE_FRICTION*time, 0.f);
	dir.normalize_safe		();
	m_velocity.mul			(dir, speed);

	collide::rq_result		surface;
	if (speed > 0.f)
	{
		if (Level().ObjectSpace.RayPick(m_position, dir, speed*time + GetExtent(dir), collide::rqtStatic, surface, NULL))
		{
			// a wall or a step
			const Fvector normal	= GetNormal(dir, surface);
			m_velocity.mad	(normal, -1.2f*m_velocity.dotproduct(normal));
		}
		else
			m_position.mad	(dir, speed*time);
	}

	const Fvector down		= {0.f, -1.f, 0.f};
	if (!Level().ObjectSpace.RayPick(m_position, down, 2.f*GetExtent(down) + .05f, collide::rqtStatic, surface, NULL))
	{
		m_state				= eFlies;
		return;
	}
	m_normal				= GetNormal(down, surface);
	if (m_normal.y < PIECE_FLOOR)
	{
		m_state				= eFlies;
		return;
	}

	// so long as it bleeds, it paints its way
	if (m_position.distance_to(m_mark_position) >= PIECE_TRAIL_STEP)
		LeaveBlood			(surface, Fvector().mad(m_position, down, surface.range));

	bool rests				= false;
	if (speed > .5f)
	{
		m_spin.crossproduct	(m_normal, m_velocity).div(_max(GetExtent(m_normal), .01f));
		Turn				(m_spin, m_spin.magnitude()*time);
	}
	else
		rests				= Settle(time) && (speed <= 0.f);
	Fvector	at;
	at.mad					(m_position, down, surface.range);
	m_position.mad			(at, m_normal, GetExtent(m_normal));
	if (rests)
		m_state				= eLies;
}

bool CBodyPiece::Settle			(float time)
{
	Fvector	flat			= m_turn.i;
	float	least			= m_half.x;
	if (m_half.y < least)
	{
		least				= m_half.y;
		flat				= m_turn.j;
	}
	if (m_half.z < least)
		flat				= m_turn.k;
	if (flat.dotproduct(m_normal) < 0.f)
		flat.invert			();

	const float angle		= acosf(clampr(flat.dotproduct(m_normal), -1.f, 1.f));
	Turn					(Fvector().crossproduct(flat, m_normal), _min(angle, 6.f*time));
	return					angle < .02f;
}

// Every axis goes around the given one, so that a wheel with the spin [normal, velocity]/radius rolls and does not slide
void CBodyPiece::Turn			(const Fvector& axis, float angle)
{
	const float length		= axis.magnitude();
	if (length < EPS_S)
		return;
	const Fvector around	= Fvector().div(axis, length);
	const float sa = _sin(angle), ca = _cos(angle);
	Fvector* axes[2]		= {&m_turn.k, &m_turn.j};
	for (u32 i = 0; i < 2; ++i)
	{
		const Fvector from	= *axes[i];
		axes[i]->mul		(from, ca);
		axes[i]->mad		(Fvector().crossproduct(around, from), sa);
		axes[i]->mad		(around, around.dotproduct(from)*(1.f - ca));
	}
	m_turn.k.normalize		();
	m_turn.i.crossproduct	(m_turn.j, m_turn.k).normalize();
	m_turn.j.crossproduct	(m_turn.k, m_turn.i);
}

void CBodyPiece::UpdatePlace	()
{
	UpdateTransform			(m_turn, m_position);
	spatial.sphere.P		= m_position;
	spatial_move			();
}

void CBodyPiece::UpdateTransform	(const Fmatrix& turn, const Fvector& position)
{
	Fmatrix& place			= renderable.xform;
	place					= turn;
	place.i.mul				(m_size);
	place.j.mul				(m_size);
	place.k.mul				(m_size);
	place.transform_dir		(place.c, m_middle);
	place.c.sub				(position, place.c);
}

// as of an ellipsoid
float CBodyPiece::GetExtent		(const Fvector& dir) const
{
	return					_sqrt(_sqr(m_half.x*m_turn.i.dotproduct(dir)) + _sqr(m_half.y*m_turn.j.dotproduct(dir)) + _sqr(m_half.z*m_turn.k.dotproduct(dir)));
}

Fvector CBodyPiece::GetNormal	(const Fvector& dir, const collide::rq_result& surface) const
{
	const CDB::TRI& triangle	= Level().ObjectSpace.GetStaticTris()[surface.element];
	const Fvector* corners	= Level().ObjectSpace.GetStaticVerts();
	Fvector	normal;
	normal.mknormal			(corners[triangle.verts[0]], corners[triangle.verts[1]], corners[triangle.verts[2]]);
	if (normal.dotproduct(dir) > 0.f)
		normal.invert		();
	return					normal;
}
