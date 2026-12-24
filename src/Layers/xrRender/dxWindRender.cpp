#include "stdafx.h"
#include "dxWindRender.h"

#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/environment.h"

// In the order of CEffect_Wind::EKind; with four pictures they stand two by two.
static const struct
{
	LPCSTR					name;
	u32						pictures;
}							textures	[]	=
{
	{ "det\\det_listya", 4 }, { "wm\\wm_papers1", 1 }, { "det\\det_7_trava3", 1 }, { "prop\\prop_musor_02", 4 }, { "trees\\trees_vetkasux2", 1 }
};

dxWindRender::dxWindRender()
{
	for (u32 i = 0; i < CEffect_Wind::KINDS; ++i)
		SH_Kinds[i].create	("effects\\wind", textures[i].name);
	SH_Dust.create			("particles\\blend", "pfx\\pfx_blurry_cloud");
	hGeom.create			(FVF::F_LIT, RCache.Vertex.Buffer(), RCache.QuadIB);
}

void dxWindRender::Copy(IWindRender &_in)
{
	*this = *(dxWindRender*)&_in;
}

// The colour carries the normal, and in alpha how much of the sky is seen from there.
static void AddQuad(FVF::LIT*& vertex, const Fvector& middle, const Fvector& right, const Fvector& up, u32 picture, u32 pictures)
{
	Fvector					normal;
	normal.crossproduct		(up, right).normalize_safe();
	if (normal.dotproduct(Fvector().sub(middle, Device.vCameraPosition)) > 0.f)
		normal.invert		();
	const u32				color	= color_rgba_f(normal.x * .5f + .5f, normal.y * .5f + .5f, normal.z * .5f + .5f, .6f);
	const float				part	= pictures > 1 ? .5f : 1.f;
	const float				u		= pictures > 1 ? float(picture & 1) * part : 0.f, v = pictures > 1 ? float(picture >> 1) * part : 0.f;
	static const float		corners[4][2]	= { { -1.f, -1.f }, { -1.f, 1.f }, { 1.f, -1.f }, { 1.f, 1.f } };
	for (u32 i = 0; i < 4; ++i, ++vertex) {
		Fvector				P;
		P.mad				(middle, right, corners[i][0]).mad(up, corners[i][1]);
		vertex->set			(P, color, u + (corners[i][0] * .5f + .5f) * part, v + (.5f - corners[i][1] * .5f) * part);
	}
}

void dxWindRender::Render(CEffect_Wind &owner)
{
	xr_vector<FVF::LIT>		corners;
	RCache.set_CullMode		(CULL_NONE);
	RCache.set_xform_world	(Fidentity);
	for (u32 kind = 0; kind < CEffect_Wind::KINDS; ++kind) {
		corners.resize		(owner.items.size() * (kind == CEffect_Wind::kTwig ? 12 : 4) + 1);
		FVF::LIT*			vertex	= &corners.front();
		for (u32 i = 0; i < owner.items.size(); ++i) {
			const CEffect_Wind::Item&	item	= owner.items[i];
			if (item.kind != kind || !::Render->ViewBase.testSphere_dirty(Fvector(item.P), item.size * 1.5f))
				continue;
			// it grows in and shrinks away instead of popping up
			const float		size	= item.size * _min(1.f, _min(item.age, item.life - item.age) * 3.f);
			Fmatrix			turned;
			turned.rotation	(item.axis, item.angle);
			Fvector			right	= { _cos(item.turn) * size, 0.f, _sin(item.turn) * size };
			Fvector			ahead	= { -_sin(item.turn) * size, 0.f, _cos(item.turn) * size };
			Fvector			up		= { 0.f, size, 0.f };
			turned.transform_dir	(right);
			turned.transform_dir	(ahead);
			turned.transform_dir	(up);
			AddQuad			(vertex, item.P, right, ahead, item.picture, textures[kind].pictures);
			if (kind == CEffect_Wind::kTwig) {
				AddQuad		(vertex, item.P, right, up, 0, 1);
				AddQuad		(vertex, item.P, ahead, up, 0, 1);
			}
		}
		const u32			count	= u32(vertex - &corners.front());
		if (!count)
			continue;
#ifdef USE_DXR
		if (RImplementation.Deferred.AddSprites(SH_Kinds[kind], &corners.front(), count))
			continue;
#endif
		u32					offset;
		CopyMemory			(RCache.Vertex.Lock(count, hGeom->vb_stride, offset), &corners.front(), count * sizeof(FVF::LIT));
		RCache.Vertex.Unlock	(count, hGeom->vb_stride);
		RCache.set_Shader	(SH_Kinds[kind]);
		RCache.set_Geometry	(hGeom);
		RImplementation.apply_lmaterial	();
		RCache.Render		(D3DPT_TRIANGLELIST, offset, 0, count, 0, count / 2);
	}
	RCache.set_CullMode		(CULL_CCW);
}

// Lit by hand: the puffs are drawn over the finished light.
void dxWindRender::RenderDust(CEffect_Wind &owner)
{
#ifdef USE_DXR
	const Fvector			light	= { 1.f, 1.f, 1.f };		// the rays bring it
	xr_vector<FVF::LIT>		corners	(owner.dust.size() * 4 + 1);
	FVF::LIT*				vertex	= &corners.front();
#else
	const CEnvDescriptor&	env		= *g_pGamePersistent->Environment().CurrentEnv;
	Fvector					light;
	for (u32 i = 0; i < 3; ++i)
		light[i]			= env.sun_color[i] * .85f + env.hemi_color[i] * 1.4f + env.ambient[i];

	u32						offset;
	FVF::LIT*				vertex	= (FVF::LIT*)RCache.Vertex.Lock(owner.dust.size() * 4, hGeom->vb_stride, offset);
#endif
	FVF::LIT* const			start	= vertex;
	for (u32 i = 0; i < owner.dust.size(); ++i) {
		CEffect_Wind::Dust&	puff	= owner.dust[i];
		const float			size	= puff.size;
		if (!::Render->ViewBase.testSphere_dirty(puff.P, size))
			continue;
		// it comes, spreads and goes; right before the eye it would only blind
		const float			away	= puff.P.distance_to(Device.vCameraPosition);
		const float			share	= _min(puff.age / puff.come, (puff.life - puff.age) / (puff.life - puff.come));
		const float			alpha	= puff.alpha * _sin(PI_DIV_2 * share) * clampr((away - size * .5f) / (size * 1.6f), 0.f, 1.f);
		const Fvector		color	= { _min(1.f, light.x * puff.color.x), _min(1.f, light.y * puff.color.y), _min(1.f, light.z * puff.color.z) };
		const u32			lit		= color_rgba_f(color.x, color.y, color.z, alpha);
		const float			cosine	= _cos(puff.turn) * size, sine = _sin(puff.turn) * size;
		Fvector				right, up;
		right.mul			(Device.vCameraRight, cosine).mad(Device.vCameraTop, sine);
		up.mul				(Device.vCameraTop, cosine).mad(Device.vCameraRight, -sine);
		Fvector				P;
		P.sub(puff.P, right).sub(up);	vertex->set(P, lit, 0.f, 1.f);	++vertex;
		P.sub(puff.P, right).add(up);	vertex->set(P, lit, 0.f, 0.f);	++vertex;
		P.add(puff.P, right).sub(up);	vertex->set(P, lit, 1.f, 1.f);	++vertex;
		P.add(puff.P, right).add(up);	vertex->set(P, lit, 1.f, 0.f);	++vertex;
	}
	const u32				count	= u32(vertex - start);
#ifdef USE_DXR
	RImplementation.Forward.AddSprites	(SH_Dust, start, count, CForward::ORDER_LAST, CForward::LIT);
#else
	RCache.Vertex.Unlock	(count, hGeom->vb_stride);
	if (!count)
		return;
	RCache.set_CullMode		(CULL_NONE);
	RCache.set_xform_world	(Fidentity);
	RCache.set_Shader		(SH_Dust);
	RCache.set_Geometry		(hGeom);
	RCache.Render			(D3DPT_TRIANGLELIST, offset, 0, count, 0, count / 2);
	RCache.set_CullMode		(CULL_CCW);
#endif
}
