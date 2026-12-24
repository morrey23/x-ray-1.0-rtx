#include "stdafx.h"
#include "Forward.h"
#include "TextureFile.h"
#include "../xrRender/FBasicVisual.h"
#include "../xrRender/ParticleEffect.h"
#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/Environment.h"
#include "../../xrEngine/wind.h"

extern ENGINE_API float	psHUD_FOV;

// frame in forward.h
struct CForward::SParams
{
	Fmatrix				view_project;
	Fmatrix				hands_project;
	Fvector				eye;
	float				mip_bias;
	Fvector2			size;
	float				fog_near;
	float				fog_far;
	Fvector				fog_color;
	float				water_light;
	Fvector4			timers;
	Fvector4			water_wind;
	Fvector4			ambient;
	Fvector4			hemi_color;
	Fvector4			sun_color;
	Fvector4			sun_way;
};

// draw in forward.h
struct CForward::SDraw
{
	u32					first;
	u32					base;
	u32					ripples;
	u32					bend;
	u32					foam;
	u32					mode;
};

enum					{ LIT = 1, IN_HANDS = 2, NO_BACK = 4, NO_FRONT = 8 };	// of particles
enum					{ SOFT = 1 };											// of water

CForward::CForward()
{
	m_views				= 0;
	m_params_frame		= u32(-1);
}

void CForward::Create()
{
	CHECK_OR_EXIT		(CreatePasses(), "DirectX 12 could not prepare the water and the particles, see the log.");
}

void CForward::Destroy()
{
	if (m_root)
		HW12.WaitIdle	();
	*this				= CForward();
}

static D3D12_RENDER_TARGET_BLEND_DESC GetBlend(D3D12_BLEND from, D3D12_BLEND to)
{
	const D3D12_RENDER_TARGET_BLEND_DESC	blend	= {
		TRUE, FALSE, from, to, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP,
		D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE
	};
	return				blend;
}

bool CForward::CreatePasses()
{
	const DXGI_FORMAT	image		= DXGI_FORMAT_R16G16B16A16_FLOAT;
	const DXGI_FORMAT	distortion	= DXGI_FORMAT_R8G8B8A8_UNORM;
	const D3D12_RENDER_TARGET_BLEND_DESC	over	= GetBlend(D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA);
	D3D12_RENDER_TARGET_BLEND_DESC			alone	= over;
	alone.BlendEnable	= FALSE;
	alone.RenderTargetWriteMask	= D3D12_COLOR_WRITE_ENABLE_ALL;
	const struct {
		LPCSTR			name;
		LPCSTR			variant;
		DXGI_FORMAT		format;
		D3D12_RENDER_TARGET_BLEND_DESC	blend;
	}					passes[PASSES]	= {
		{ "particle",	NULL,		image,		over },
		{ "particle",	NULL,		image,		GetBlend(D3D12_BLEND_ONE, D3D12_BLEND_ONE) },
		{ "particle",	NULL,		image,		GetBlend(D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_ONE) },
		{ "particle",	"DISTORT",	distortion,	over },
		{ "water",		NULL,		image,		over },
		{ "water",		"DISTORT",	distortion,	over },
		{ "water",		"WAVES",	image,		alone },
	};
	for (u32 i = 0; i < PASSES; ++i)
		if (!HW12.CreatePass(passes[i].name, passes[i].variant, passes[i].blend, passes[i].format, m_root, m_passes[i]))
			return		false;
	const D3D12_DESCRIPTOR_HEAP_DESC	heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS + MAX_PICTURES, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
	CHECK_DX12			(HW12.pDevice->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
	return				true;
}

//////////////////////////////////////////////////////////////////////////
// What stays

const CForward::STexture& CForward::LoadTexture(const shared_str& name)
{
	const xr_map<shared_str, STexture>::const_iterator	known	= m_textures.find(name);
	if (known != m_textures.end())
		return			known->second;

	STexture			texture		= { m_pictures.size(), 0, 1 };
	xr_vector<shared_str>	pictures;
	string_path			path, base;
	_GetItem			(*name, 0, base);		// some effects name a second one, for the distortion that is not used
	if (FS.exist(path, "$game_textures$", base, ".seq")) {
		// as CTexture::Load: how many in a second, then their names
		string256		line;
		IReader*		reader		= FS.r_open(path);
		reader->r_string	(line, sizeof(line));
		texture.milliseconds	= 1000 / _max(atoi(line), 1);
		while (!reader->eof()) {
			reader->r_string	(line, sizeof(line));
			_Trim		(line);
			if (line[0])
				pictures.push_back	(line);
		}
		FS.r_close		(reader);
	} else
		pictures.push_back	(base);

	const u32			step		= HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	for (u32 i = 0; i < pictures.size(); ++i) {
		CTextureFile	file;
		ComPtr<ID3D12Resource>	picture;
		if (m_pictures.size() == MAX_PICTURES || !file.Open(pictures[i], D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION) || !HW12.CreateTexture(file.levels, file.count, 1, HW12.GetTemporary(), picture)) {
			Msg			("! DX12: the texture %s cannot be read", *pictures[i]);
			continue;
		}
		D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
		descriptor.ptr	+= (VIEWS + m_pictures.size()) * step;
		HW12.pDevice->CreateShaderResourceView	(picture.Get(), NULL, descriptor);
		m_pictures.push_back	(picture);
		++texture.count;
	}
	return				m_textures.insert(std::make_pair(name, texture)).first->second;
}

u32 CForward::GetPicture(const shared_str& name)
{
	const STexture&		texture		= LoadTexture(name);
	return				texture.count ? texture.first + Device.dwTimeContinual / texture.milliseconds % texture.count : u32(-1);
}

void CForward::Load()
{
	CTimer				timer;
	timer.Start			();
	SSprites			sprites;
	HW12.BeginPass		();
	for (PS::PEDIt i = RImplementation.PSLibrary.FirstPED(); i != RImplementation.PSLibrary.LastPED(); ++i)
		if (FindShader((*i)->m_ShaderName, sprites))
			LoadTexture	((*i)->m_TextureName);
	HW12.EndPass		();

	u64					size		= 0;
	for (u32 i = 0; i < m_pictures.size(); ++i) {
		const D3D12_RESOURCE_DESC	desc	= m_pictures[i]->GetDesc();
		size			+= HW12.pDevice->GetResourceAllocationInfo(0, 1, &desc).SizeInBytes;
	}
	Msg					("* DX12: %d textures of the particles, %d MB, in %d ms", m_pictures.size(), u32(size >> 20), timer.GetElapsed_ms());
}

void CForward::LoadWater(dxRender_Visual* visual, const void* vertices, const u16* corners, u32 count)
{
	const SPass&		pass		= *visual->shader->E[SE_R2_NORMAL_HQ]->passes[0];
	const ref_constant	constant	= pass.constants->get("s_base");
	SWater				water;
	for (u32 i = 0; constant && i < pass.T->size(); ++i)
		if ((*pass.T)[i].first == constant->samp.index)
			water.base	= (*pass.T)[i].second->cName;
	water.visual		= visual;
	water.first			= m_water_corners.size() / WATER_CORNER;
	water.count			= count;
	water.is_soft		= !!strstr(*pass.ps->cName, "soft");
	water.distance		= 0.f;
	water.frame			= u32(-1);
	for (u32 i = 0; i < count; ++i) {
		const u8*		corner		= (const u8*)vertices + corners[i] * WATER_CORNER;
		m_water_corners.insert	(m_water_corners.end(), corner, corner + WATER_CORNER);
	}
	m_water_indices[visual]	= m_waters.size();
	m_waters.push_back	(water);
}

void CForward::Unload()
{
	if (m_root)
		HW12.WaitIdle	();
	m_water_indices.clear	();
	m_waters.clear		();
	m_water_corners.clear	();
	m_water_buffer.Reset	();
	m_sprites.clear		();
	m_corners.clear		();
}

//////////////////////////////////////////////////////////////////////////
// What is seen in this frame

bool CForward::AddWater(dxRender_Visual* visual, float distance)
{
	const xr_map<const dxRender_Visual*, u32>::const_iterator	known	= m_water_indices.find(visual);
	if (known == m_water_indices.end())
		return			false;
	m_waters[known->second].distance	= distance;
	m_waters[known->second].frame		= Device.dwFrame;
	return				true;
}

// By the names that the effects give: CBlender_Particle, particles_xadd.s and particles_xdistort.s.
bool CForward::FindShader(const shared_str& name, SSprites& sprites)
{
	const struct {
		LPCSTR			name;
		u32				pass;
		bool			distorts;
	}					shaders[5]	= {
		{ "particles\\blend",		PASS_OVER,		false },	{ "particles\\add",			PASS_ADD,		false },	{ "particles\\alpha_add",	PASS_ALPHA_ADD,	false },
		{ "particles\\xadd",		PASS_ADD,		true },		{ "particles\\xdistort",	PASSES,			true },
	};
	for (u32 i = 0; name.size() && i < 5; ++i)		// not every effect has one
		if (!xr_strcmp(name, shaders[i].name)) {
			sprites.pass		= shaders[i].pass;
			sprites.distorts	= shaders[i].distorts;
			return		true;
		}
	return				false;
}

bool CForward::AddParticles(PS::CParticleEffect& effect, float distance)
{
	const PS::CPEDef*	kind		= effect.GetDefinition();
	SSprites			sprites;
	if (!kind || !FindShader(kind->m_ShaderName, sprites))
		return			false;

	sprites.base		= kind->m_TextureName;
	sprites.distance	= distance;
	sprites.is_strict	= effect.shader && effect.shader->E[SE_R2_NORMAL_HQ] && effect.shader->E[SE_R2_NORMAL_HQ]->flags.bStrictB2F;
	sprites.first		= m_corners.size();
	m_corners.resize	(sprites.first + effect.ParticlesCount() * 4);
	sprites.count		= m_corners.size() == sprites.first ? 0 : effect.FillSprites(&m_corners[sprites.first]);
	m_corners.resize	(sprites.first + sprites.count);
	if (!sprites.count)
		return			true;

	// what does not shine by itself is lit by the rays. Of what is added to the picture only the smoke is such
	const bool			lit			= sprites.pass == PASS_OVER || (sprites.pass == PASS_ALPHA_ADD && strstr(*sprites.base, "smoke"));
	sprites.mode		= lit && RImplementation.Rays.IsSmokeEnabled() ? LIT : 0;
	if (effect.GetHudMode())
		sprites.mode	|= IN_HANDS;
	if (kind->m_Flags.is(PS::CPEDef::dfCulling))
		sprites.mode	|= kind->m_Flags.is(PS::CPEDef::dfCullCCW) ? NO_BACK : NO_FRONT;
	m_sprites.push_back	(sprites);
	return				true;
}

bool CForward::HasDistortion() const
{
	for (u32 i = 0; i < m_waters.size(); ++i)
		if (m_waters[i].frame == Device.dwFrame)
			return		true;
	for (u32 i = 0; i < m_sprites.size(); ++i)
		if (m_sprites[i].distorts)
			return		true;
	return				false;
}

//////////////////////////////////////////////////////////////////////////
// The drawing

bool CForward::BeginDraw(ID3D12Resource* depth, ID3D12Resource* position, ID3D12Resource* mirror, ID3D12Resource* smoke)
{
	ComPtr<ID3D12Resource>&	constants	= m_params[HW12.GetFrame()];
	if (m_params_frame != Device.dwFrame) {
		const CEnvironment&		environment	= g_pGamePersistent->Environment();
		const CEnvDescriptorMixer&	env		= *environment.CurrentEnv;
		const Fvector&	wind		= environment.eff_Wind->GetDirection();
		const float		time		= Device.fTimeGlobal;
		Fmatrix			hands;
		hands.build_projection	(deg2rad(psHUD_FOV * Device.fFOV), Device.fASPECT, VIEWPORT_NEAR, env.far_plane);
		SParams			params;
		params.view_project		= RImplementation.Post.GetJittered(Device.mFullTransform);
		params.hands_project.mul	(hands, Device.mView);
		params.eye				= Device.vCameraPosition;
		params.mip_bias			= RImplementation.Post.GetMipBias();
		params.size.set			(float(HW.m_SceneWidth), float(HW.m_SceneHeight));
		params.fog_near			= env.fog_near;
		params.fog_far			= env.fog_far;
		params.fog_color		= env.fog_color;
		params.water_light		= env.m_fWaterIntensity;
		params.timers.set		(time, time * 10.f, time / 10.f, _sin(time));
		params.water_wind.set	(wind.x, wind.z, environment.wind_strength_factor, time);
		params.ambient.set		(env.ambient.x, env.ambient.y, env.ambient.z, 0.f);
		params.hemi_color.set	(env.hemi_color.x, env.hemi_color.y, env.hemi_color.z, 0.f);
		params.sun_color.set	(env.sun_color.x, env.sun_color.y, env.sun_color.z, 0.f);
		params.sun_way.set		(env.sun_dir.x, env.sun_dir.y, env.sun_dir.z, 0.f);
		if (!HW12.FillUpload(&params, sizeof(params), HW12.GetTemporary(), constants))
			return		false;
		m_params_frame	= Device.dwFrame;
		m_views			= 0;
	}
	if (!m_water_buffer && !m_water_corners.empty() && !HW12.CreateCopy(&m_water_corners.front(), m_water_corners.size(), HW12.GetTemporary(), m_water_buffer))
		return			false;

	D3D12_SHADER_RESOURCE_VIEW_DESC	nothing	= {};
	nothing.Format		= DXGI_FORMAT_R32_FLOAT;
	nothing.ViewDimension	= D3D12_SRV_DIMENSION_TEXTURE2D;
	nothing.Shader4ComponentMapping	= D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	nothing.Texture2D.MipLevels	= 1;
	ID3D12Resource*		inputs[INPUTS]	= { depth, position, RImplementation.Post.GetExposure(), mirror, smoke };
	const u32			step		= HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	const u32			first		= INPUTS * (HW12.GetFrame() * 2 + m_views++);
	D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
	descriptor.ptr		+= first * step;
	for (u32 i = 0; i < INPUTS; ++i, descriptor.ptr += step)
		HW12.pDevice->CreateShaderResourceView	(inputs[i], inputs[i] ? NULL : &nothing, descriptor);

	ID3D12DescriptorHeap*	heap	= m_descriptors.Get();
	D3D12_GPU_DESCRIPTOR_HANDLE	views	= m_descriptors->GetGPUDescriptorHandleForHeapStart();
	HW12.pList->SetDescriptorHeaps		(1, &heap);
	HW12.pList->SetGraphicsRootSignature	(m_root.Get());
	HW12.pList->SetGraphicsRootConstantBufferView	(1, constants->GetGPUVirtualAddress());
	if (m_water_buffer)
		HW12.pList->SetGraphicsRootShaderResourceView	(3, m_water_buffer->GetGPUVirtualAddress());
	views.ptr			+= first * step;
	HW12.pList->SetGraphicsRootDescriptorTable	(4, views);
	views.ptr			+= (VIEWS - first) * step;
	HW12.pList->SetGraphicsRootDescriptorTable	(5, views);
	HW12.pList->IASetPrimitiveTopology	(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	return				true;
}

void CForward::Draw(const SWater& water, u32 pass)
{
	const SDraw			draw		= {
		water.first, GetPicture(water.base), GetPicture("water\\water_normal"), GetPicture("water\\water_dudv"), GetPicture("water\\water_foam"), u32(water.is_soft ? SOFT : 0)
	};
	if (draw.base == u32(-1) || draw.ripples == u32(-1) || draw.bend == u32(-1) || draw.foam == u32(-1))
		return;
	HW12.pList->SetPipelineState	(m_passes[pass].Get());
	HW12.pList->SetGraphicsRoot32BitConstants	(0, sizeof(draw) / 4, &draw, 0);
	HW12.pList->DrawInstanced	(water.count, 1, 0, 0);
}

void CForward::Draw(const SSprites& sprites, u32 pass)
{
	const SDraw			draw		= { sprites.first, GetPicture(sprites.base), 0, 0, 0, sprites.mode };
	if (draw.base == u32(-1))
		return;
	HW12.pList->SetPipelineState	(m_passes[pass].Get());
	HW12.pList->SetGraphicsRoot32BitConstants	(0, sizeof(draw) / 4, &draw, 0);
	HW12.pList->DrawInstanced	(sprites.count / 4 * 6, 1, 0, 0);
}

void CForward::RenderWaves(ID3D12Resource* waves, ID3D12Resource* depth)
{
	const D3D12_RESOURCE_STATES	idle	= D3D12_RESOURCE_STATE_COMMON;
	const D3D12_RESOURCE_STATES	rays	= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;	// they read it afterwards
	const D3D12_RESOURCE_STATES	read	= D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	const D3D12_RESOURCE_STATES	target	= D3D12_RESOURCE_STATE_RENDER_TARGET;
	const D3D12_RESOURCE_BARRIER	before[2]	= { CHW12::GetTransition(waves, rays, target), CHW12::GetTransition(depth, idle, read) };
	const D3D12_RESOURCE_BARRIER	after[2]	= { CHW12::GetTransition(waves, target, rays), CHW12::GetTransition(depth, read, idle) };
	HW12.BeginTime		(CHW12::TIME_FORWARD);
	HW12.pList->ResourceBarrier	(2, before);
	HW12.SetTarget		(waves);
	HW12.ClearTarget	();
	if (!m_waters.empty() && BeginDraw(depth, NULL, NULL, NULL))
		for (u32 i = 0; i < m_waters.size(); ++i) {
			vis_data&	vis			= m_waters[i].visual->vis;
			if (RImplementation.ViewBase.testSphere_dirty(vis.sphere.P, vis.sphere.R))
				Draw	(m_waters[i], PASS_WAVES);
		}
	HW12.pList->ResourceBarrier	(2, after);
	HW12.EndTime		();
}

void CForward::Render(ID3D12Resource* image, ID3D12Resource* distortion, ID3D12Resource* position, ID3D12Resource* depth)
{
	xr_vector<const SWater*>	waters;
	for (u32 i = 0; i < m_waters.size(); ++i)
		if (m_waters[i].frame == Device.dwFrame)
			waters.push_back	(&m_waters[i]);
	std::sort			(waters.begin(), waters.end(), [](const SWater* a, const SWater* b) { return a->distance > b->distance; });
	// the parts of one effect are equally far and keep their order, as in mapSorted
	std::stable_sort	(m_sprites.begin(), m_sprites.end(), [](const SSprites& a, const SSprites& b) { return a.distance > b.distance; });

	ComPtr<ID3D12Resource>&	corners	= m_corners_buffer[HW12.GetFrame()];
	ID3D12Resource*		mirror		= RImplementation.Rays.GetMirror();
	ID3D12Resource*		smoke		= RImplementation.Rays.GetSmoke();
	if (depth && (!waters.empty() || !m_sprites.empty()) && BeginDraw(depth, position, mirror, smoke) &&
		(m_corners.empty() || HW12.FillUpload(&m_corners.front(), m_corners.size() * sizeof(FVF::LIT), HW12.GetTemporary(), corners)))
	{
		const D3D12_RESOURCE_STATES	idle	= D3D12_RESOURCE_STATE_COMMON;
		const D3D12_RESOURCE_STATES	rays	= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;	// they have written it
		const D3D12_RESOURCE_STATES	read	= D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		const D3D12_RESOURCE_STATES	target	= D3D12_RESOURCE_STATE_RENDER_TARGET;
		ID3D12Resource*	exposure	= RImplementation.Post.GetExposure();
		const D3D12_RESOURCE_BARRIER	before[7]	= {
			CHW12::GetTransition(depth, idle, read), CHW12::GetTransition(position, idle, read), CHW12::GetTransition(exposure, idle, read),
			CHW12::GetTransition(mirror, rays, read), CHW12::GetTransition(smoke, rays, read), CHW12::GetTransition(image, idle, target),
			distortion ? CHW12::GetTransition(distortion, idle, target) : D3D12_RESOURCE_BARRIER(),
		};
		const D3D12_RESOURCE_BARRIER	after[7]	= {
			CHW12::GetTransition(depth, read, idle), CHW12::GetTransition(position, read, idle), CHW12::GetTransition(exposure, read, idle),
			CHW12::GetTransition(mirror, read, rays), CHW12::GetTransition(smoke, read, rays), CHW12::GetTransition(image, target, idle),
			distortion ? CHW12::GetTransition(distortion, target, idle) : D3D12_RESOURCE_BARRIER(),
		};
		HW12.BeginTime	(CHW12::TIME_FORWARD);
		HW12.pList->ResourceBarrier	(distortion ? 7 : 6, before);
		if (!m_corners.empty())
			HW12.pList->SetGraphicsRootShaderResourceView	(2, corners->GetGPUVirtualAddress());
		HW12.SetTarget	(image);
		for (u32 i = 0; i < waters.size(); ++i)
			Draw		(*waters[i], PASS_WATER);
		// the fire comes first and the smoke over it, or they would change places as one walks around them
		for (u32 strict = 0; strict < 2; ++strict)
			for (u32 i = 0; i < m_sprites.size(); ++i)
				if (m_sprites[i].pass != PASSES && u32(m_sprites[i].is_strict) == strict)
					Draw	(m_sprites[i], m_sprites[i].pass);
		if (distortion) {
			HW12.SetTarget	(distortion);
			for (u32 i = 0; i < waters.size(); ++i)
				Draw	(*waters[i], PASS_WATER_DISTORT);
			for (u32 i = 0; i < m_sprites.size(); ++i)
				if (m_sprites[i].distorts)
					Draw	(m_sprites[i], PASS_DISTORT);
		}
		HW12.pList->ResourceBarrier	(distortion ? 7 : 6, after);
		HW12.EndTime	();
	}
	m_sprites.clear		();
	m_corners.clear		();
}
