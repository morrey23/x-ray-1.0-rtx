#include "stdafx.h"
#include "Forward.h"
#include "TextureFile.h"
#include "../xrRender/FBasicVisual.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"
#include "../xrRender/ParticleEffect.h"
#include "../xrRender/SkeletonX.h"
#include "../xrRender/skinw.h"
#include "../xrRenderDX10/dx10StateUtils.h"
#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/Environment.h"
#include "../../xrEngine/wind.h"

void fix_texture_name(LPSTR fn);

// frame in forward.h
struct CForward::SParams
{
    Fmatrix view_project;
    Fmatrix hands_project;
    Fvector eye;
    float mip_bias;
    Fvector2 size;
    float fog_near;
    float fog_far;
    Fvector fog_color;
    float water_light;
    Fvector4 timers;
    Fvector4 water_wind;
    Fvector4 ambient;
    Fvector4 hemi_color;
    Fvector4 sun_color;
    Fvector4 sun_way;
};

// draw in forward.h
struct CForward::SDraw
{
    u32 first;
    u32 base;
    u32 ripples;
    u32 bend;
    u32 foam;
    u32 mode;
};

enum
{
    SOFT = 1
}; // mode of water
enum
{
    WATER_CORNER = 32
}; // bytes, as in water.vs

CForward::CForward()
{
    m_views = 0;
    m_params_frame = u32(-1);
}

void CForward::Create()
{
    CHECK_OR_EXIT(CreatePasses(), "DirectX 12 could not prepare the water and the particles, see the log.");
}

void CForward::Destroy()
{
    if (m_root)
        HW12.WaitIdle();
    *this = CForward();
}

// How a pass of DX11 mixes with what is there. DX12 has the same numbers for it.
D3D11_RENDER_TARGET_BLEND_DESC CForward::GetBlend(const SPass& pass)
{
    D3D_BLEND_DESC blend;
    dx10StateUtils::ResetDescription(blend);
    pass.state->state_code.UpdateDesc(blend);
    return blend.RenderTarget[0];
}

bool CForward::CreatePasses()
{
    const DXGI_FORMAT image = DXGI_FORMAT_R16G16B16A16_FLOAT;
    const DXGI_FORMAT distortion = DXGI_FORMAT_R8G8B8A8_UNORM;
    const D3D12_RENDER_TARGET_BLEND_DESC over = CHW12::GetBlend(D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA);
    D3D12_RENDER_TARGET_BLEND_DESC alone = over;
    alone.BlendEnable = FALSE;
    alone.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    const struct
    {
        LPCSTR name;
        LPCSTR variant;
        DXGI_FORMAT format;
        D3D12_RENDER_TARGET_BLEND_DESC blend;
    } passes[PASSES] = {
        { "particle", NULL, image, over },
        { "particle", NULL, image, CHW12::GetBlend(D3D12_BLEND_ONE, D3D12_BLEND_ONE) },
        { "particle", NULL, image, CHW12::GetBlend(D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_ONE) },
        { "particle", "DISTORT", distortion, over },
        { "water", NULL, image, over },
        { "water", "DISTORT", distortion, over },
        { "water", "WAVES", image, alone },
        { "particle", "WAVES", image, alone },
    };
    for (u32 i = 0; i < PASSES; ++i)
        if (!HW12.CreatePass(passes[i].name, passes[i].variant, passes[i].blend, passes[i].format, m_root, m_passes[i]))
            return false;
    const D3D12_DESCRIPTOR_HEAP_DESC heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS + MAX_PICTURES,
        D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
    CHECK_DX12(HW12.pDevice->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
    m_pictures.Create(m_descriptors.Get(), VIEWS, MAX_PICTURES);
    return true;
}

//////////////////////////////////////////////////////////////////////////
// What stays

void CForward::Load()
{
    CTimer timer;
    timer.Start();
    string_path name;
    HW12.BeginPass();
    for (PS::PEDIt i = RImplementation.PSLibrary.FirstPED(); i != RImplementation.PSLibrary.LastPED(); ++i)
        if ((*i)->m_TextureName.size())
        {
            _GetItem(*(*i)->m_TextureName, 0, name); // some name a second one, for the distortion that is not used
            fix_texture_name(name);
            m_pictures.Load(name);
        }
    HW12.EndPass();

    Msg("* DX12: %d textures of the particles, %d MB, in %d ms", m_pictures.GetCount(), u32(m_pictures.GetSize() >> 20),
        timer.GetElapsed_ms());
}

void CForward::LoadWater(dxRender_Visual* visual, const u8* vertices, const u16* corners, u32 count)
{
    const SPass& pass = *visual->shader->E[SE_R2_NORMAL_HQ]->passes[0];
    SWater water;
    water.base = CTextureFile::GetName(pass, "s_base");
    water.visual = visual;
    water.first = m_water_corners.size() / WATER_CORNER;
    water.count = count;
    water.is_soft = !!strstr(*pass.ps->cName, "soft");
    water.distance = 0.f;
    water.frame = u32(-1);
    for (u32 i = 0; i < count; ++i)
    {
        const u8* corner = vertices + corners[i] * WATER_CORNER;
        m_water_corners.insert(m_water_corners.end(), corner, corner + WATER_CORNER);
    }
    m_water_indices[visual] = m_waters.size();
    m_waters.push_back(water);
}

bool CForward::IsLate(const dxRender_Visual& visual)
{
    const ShaderElement* drawn = visual.shader ? visual.shader->E[SE_R2_NORMAL_HQ]._get() : NULL;
    const ShaderElement* bent = visual.shader ? visual.shader->E[4]._get() : NULL;
    return (drawn && drawn->flags.iPriority / 2 == 1) || (bent && bent->flags.bDistort);
}

static LPCSTR GetShaderName(const ref_shader& shader, u32 element, bool of_vertices)
{
    const ShaderElement* drawn = shader->E[element]._get();
    if (!drawn || drawn->passes.empty() || !drawn->passes[0]->ps || !drawn->passes[0]->vs)
        return "";
    const SPass& pass = *drawn->passes[0];
    return of_vertices ? *pass.vs->cName : *pass.ps->cName;
}

// By the name of the shader of the pixels. False if there is nothing like it here. The game draws wire and nets as it
// draws glass, only the texture tells them apart.
static bool GetMeshMode(LPCSTR name, const shared_str& texture, u32& mode)
{
    mode = CForward::HARD | CForward::TRIANGLES;
    if (!xr_strcmp(name, "lmapE") || !xr_strcmp(name, "model_env_lq"))
        mode |= CForward::LIT | CForward::FOGGED | (strstr(*texture, "glas") ? CForward::GLASS : 0);
    else if (!xr_strcmp(name, "vert") || !xr_strcmp(name, "model_def_lq"))
        mode |= CForward::LIT | CForward::FOGGED;
    else if (xr_strcmp(name, "base_lplanes") && xr_strcmp(name, "particle_hard"))
        return false;
    return true;
}

void CForward::LoadMesh(dxRender_Visual* visual, const D3DVERTEXELEMENT9* format, u32 stride, const u8* vertices,
    const u16* corners, u32 count)
{
    const LPCSTR name = GetShaderName(visual->shader, SE_R2_NORMAL_HQ, false);
    if (strstr(name, "water") && stride == WATER_CORNER)
    {
        LoadWater(visual, vertices, corners, count);
        return;
    }

    const D3DVERTEXELEMENT9 *uv = NULL, *tangent = NULL, *binormal = NULL;
    for (const D3DVERTEXELEMENT9* e = format; e->Stream != 0xff; ++e)
    {
        if (e->Usage == D3DDECLUSAGE_TEXCOORD && !e->UsageIndex &&
            (e->Type == D3DDECLTYPE_SHORT2 || e->Type == D3DDECLTYPE_SHORT4))
            uv = e;
        if (e->Usage == D3DDECLUSAGE_TANGENT && e->Type == D3DDECLTYPE_D3DCOLOR)
            tangent = e;
        if (e->Usage == D3DDECLUSAGE_BINORMAL && e->Type == D3DDECLTYPE_D3DCOLOR)
            binormal = e;
    }
    SBatch mesh;
    const bool is_nothing = !xr_strcmp(name, "dumb");
    if (!is_nothing &&
        (!uv || !tangent || !binormal || !FindLook(visual->shader, mesh) || mesh.bend.size() ||
            !GetMeshMode(name, mesh.base, mesh.mode)))
    {
        RImplementation.Deferred.LeaveOut(visual->shader->E[SE_R2_NORMAL_HQ]._get());
        return;
    }
    if (!xr_strcmp(name, "base_lplanes"))
        mesh.mode |= FADES;
    mesh.is_level = true;
    mesh.first = m_level_corners.size();
    mesh.count = is_nothing ? 0 : count;
    for (u32 i = 0; i < mesh.count; ++i)
    {
        const u8* vertex = vertices + corners[i] * stride;
        const s16* place = (const s16*)(vertex + uv->Offset);
        const float rest_u = vertex[tangent->Offset + 3] / 255.f,
                    rest_v = vertex[binormal->Offset + 3] / 255.f; // unpack_tc_base
        FVF::LIT corner;
        corner.set(*(const Fvector*)vertex, u32(-1), (place[0] + rest_u) * 32.f / 32768.f,
            (place[1] + rest_v) * 32.f / 32768.f);
        m_level_corners.push_back(corner);
    }
    if (mesh.count)
        m_pictures.Load(mesh.base);
    m_meshes[visual] = mesh;
}

void CForward::Unload()
{
    if (m_root)
        HW12.WaitIdle();
    m_water_indices.clear();
    m_waters.clear();
    m_water_corners.clear();
    m_water_buffer.Reset();
    m_meshes.clear();
    m_level_corners.clear();
    m_level_buffer.Reset();
    m_batches.clear();
    m_corners.clear();
}

//////////////////////////////////////////////////////////////////////////
// What is seen in this frame

bool CForward::AddMesh(dxRender_Visual* visual, float distance)
{
    const xr_map<const dxRender_Visual*, u32>::const_iterator water = m_water_indices.find(visual);
    if (water != m_water_indices.end())
    {
        m_waters[water->second].distance = distance;
        m_waters[water->second].frame = Device.dwFrame;
        return true;
    }
    const xr_map<const dxRender_Visual*, SBatch>::const_iterator mesh = m_meshes.find(visual);
    if (mesh == m_meshes.end())
        return false;
    if (mesh->second.count)
    {
        m_batches.push_back(mesh->second);
        m_batches.back().distance = distance;
    }
    return true;
}

bool CForward::FindLook(const ref_shader& shader, SBatch& batch)
{
    const ShaderElement* drawn = shader ? shader->E[SE_R2_NORMAL_HQ]._get() : NULL;
    const ShaderElement* bent = shader ? shader->E[4]._get() : NULL;
    batch.pass = PASSES;
    batch.order = ORDER_FIRST;
    batch.mode = 0;
    batch.is_level = false;
    batch.distance = 0.f;
    if (drawn && !drawn->passes.empty())
    {
        const SPass& pass = *drawn->passes[0];
        const D3D11_RENDER_TARGET_BLEND_DESC blend = GetBlend(pass);
        const D3D_BLEND from = blend.SrcBlend, to = blend.DestBlend;
        if (from == D3D_BLEND_SRC_ALPHA && to == D3D_BLEND_INV_SRC_ALPHA)
            batch.pass = PASS_OVER;
        else if (from == D3D_BLEND_ONE && to == D3D_BLEND_ONE)
            batch.pass = PASS_ADD;
        else if (from == D3D_BLEND_SRC_ALPHA && to == D3D_BLEND_ONE)
            batch.pass = PASS_ALPHA_ADD;
        batch.base = CTextureFile::GetName(pass, "s_base");
        if (pass.ps && !xr_strcmp(pass.ps->cName, "portal"))
            batch.mode = PLAIN;
        if (batch.pass == PASSES || !blend.BlendEnable || (!batch.base.size() && !(batch.mode & PLAIN)))
            return false;
        if (drawn->flags.bStrictB2F)
            batch.order = ORDER_STRICT;
    }
    if (bent && bent->flags.bDistort && !bent->passes.empty())
        batch.bend = CTextureFile::GetName(*bent->passes[0], "s_distort");
    return batch.pass != PASSES || batch.bend.size();
}

// How a model gets lost by its shader, from the side or in the middle: this and that much of how it faces the eye.
static Fvector2 GetFade(LPCSTR name)
{
    const Fvector2 facing = { 0.f, 1.f }, glass = { 0.f, 0.9f }, ghost = { 1.3f, -1.3f }, edge = { 1.f, -1.f },
                   none = { 1.f, 0.f };
    return strstr(name, "lplanes") || strstr(name, "distort_inv") ? facing :
        strstr(name, "distort4glass")                             ? glass :
        strstr(name, "distort4ghost")                             ? ghost :
        strstr(name, "model_distort")                             ? edge :
                                                                    none;
}

bool CForward::AddModel(dxRender_Visual* visual, const Fmatrix& transform, float distance, bool in_hands)
{
    if (!IsLate(*visual))
        return false;
    const CSkeletonX* skeleton = dynamic_cast<const CSkeletonX*>(visual);
    const Fvisual* usual = dynamic_cast<const Fvisual*>(visual);
    SBatch batch;
    u32 mode = HARD | TRIANGLES;
    if (!skeleton || !usual || !usual->vCount || !FindLook(visual->shader, batch) ||
        (batch.pass != PASSES && !GetMeshMode(GetShaderName(visual->shader, SE_R2_NORMAL_HQ, false), batch.base, mode)))
        return false;

    m_bent.resize(usual->vCount);
    CBoneInstance* bones = &skeleton->Parent->LL_GetBoneInstance(0);
    switch (skeleton->RenderMode)
    {
    case CSkeletonX::RM_SINGLE:
    case CSkeletonX::RM_SKINNING_1B: skin1W(&m_bent.front(), *skeleton->Vertices1W, usual->vCount, bones); break;
    case CSkeletonX::RM_SKINNING_2B: skin2W(&m_bent.front(), *skeleton->Vertices2W, usual->vCount, bones); break;
    case CSkeletonX::RM_SKINNING_3B: skin3W(&m_bent.front(), *skeleton->Vertices3W, usual->vCount, bones); break;
    case CSkeletonX::RM_SKINNING_4B: skin4W(&m_bent.front(), *skeleton->Vertices4W, usual->vCount, bones); break;
    default: return false;
    }
    u32 first = 0, count = usual->dwPrimitives * 3;
    if (const FProgressive* progressive = dynamic_cast<const FProgressive*>(usual))
    {
        first = progressive->nSWI.sw[0].offset;
        count = progressive->nSWI.sw[0].num_tris * 3;
    }

    // once with the colours, and once more for the distortion if there is one: it fades in its own way
    const SBatch look = batch;
    for (u32 bends = 0; bends < 2; ++bends)
    {
        if (bends ? !look.bend.size() : look.pass == PASSES)
            continue;
        const Fvector2 fade = GetFade(GetShaderName(visual->shader, bends ? 4 : SE_R2_NORMAL_HQ, true));
        const bool only_alpha =
            !bends && !xr_strcmp(GetShaderName(visual->shader, SE_R2_NORMAL_HQ, false), "base_lplanes");
        batch = look;
        batch.distance = distance;
        batch.first = m_corners.size();
        batch.count = count;
        batch.mode = (bends ? HARD | TRIANGLES : mode) | (in_hands ? IN_HANDS : 0);
        if (bends)
            batch.pass = PASSES;
        else
            batch.bend = shared_str();
        for (u32 i = 0; i < count; ++i)
        {
            const vertRender& from = m_bent[skeleton->m_Indices[first + i]];
            Fvector position, normal, look_at;
            transform.transform_tiny(position, from.P);
            transform.transform_dir(normal, from.N);
            look_at.sub(position, Device.vCameraPosition);
            const float facing = _abs(normal.normalize_safe().dotproduct(look_at.normalize_safe()));
            const float alpha = clampr(fade.x + fade.y * facing, 0.f, 1.f), rest = only_alpha ? 1.f : alpha;
            FVF::LIT corner;
            corner.set(position, color_rgba_f(rest, rest, rest, alpha), from.u, from.v);
            m_corners.push_back(corner);
        }
        m_batches.push_back(batch);
    }
    return true;
}

bool CForward::AddParticles(PS::CParticleEffect& effect, float distance)
{
    const PS::CPEDef* kind = effect.GetDefinition();
    SBatch batch;
    if (!kind || !IsLate(effect) || !FindLook(effect.shader, batch))
        return false;

    batch.distance = distance;
    batch.first = m_corners.size();
    m_corners.resize(batch.first + effect.ParticlesCount() * 4);
    batch.count = m_corners.size() == batch.first ? 0 : effect.FillSprites(&m_corners[batch.first]);
    m_corners.resize(batch.first + batch.count);
    if (!batch.count)
        return true;

    // what does not shine by itself is lit by the rays. Of what is added to the picture only the smoke is such
    if (batch.pass == PASS_OVER || (batch.pass == PASS_ALPHA_ADD && strstr(*batch.base, "smoke")))
        batch.mode |= LIT;
    if (effect.GetHudMode())
        batch.mode |= IN_HANDS;
    if (kind->m_Flags.is(PS::CPEDef::dfCulling))
        batch.mode |= kind->m_Flags.is(PS::CPEDef::dfCullCCW) ? NO_BACK : NO_FRONT;
    m_batches.push_back(batch);
    return true;
}

void CForward::AddSprites(const ref_shader& shader, const FVF::LIT* corners, u32 count, EOrder order, u32 mode)
{
    SBatch batch;
    if (!count || !shader)
        return;
    if (!FindLook(shader, batch))
    {
        RImplementation.Deferred.LeaveOut(shader->E[0]._get());
        return;
    }
    batch.first = m_corners.size();
    batch.count = count;
    batch.order = order;
    batch.mode |= mode;
    m_corners.insert(m_corners.end(), corners, corners + count);
    m_batches.push_back(batch);
}

void CForward::AddTriangles(const ref_shader& shader, const FVF::LIT* vertices, const u16* indices, u32 count,
    EOrder order, u32 mode)
{
    SBatch batch;
    if (!count || !shader)
        return;
    if (!FindLook(shader, batch))
    {
        RImplementation.Deferred.LeaveOut(shader->E[0]._get());
        return;
    }
    batch.first = m_corners.size();
    batch.count = count;
    batch.order = order;
    batch.mode |= mode | TRIANGLES;
    for (u32 i = 0; i < count; ++i)
        m_corners.push_back(vertices[indices[i]]);
    m_batches.push_back(batch);
}

bool CForward::HasDistortion() const
{
    for (u32 i = 0; i < m_waters.size(); ++i)
        if (m_waters[i].frame == Device.dwFrame)
            return true;
    for (u32 i = 0; i < m_batches.size(); ++i)
        if (m_batches[i].bend.size())
            return true;
    return false;
}

//////////////////////////////////////////////////////////////////////////
// The drawing

bool CForward::BeginDraw(ID3D12Resource* depth, ID3D12Resource* position, ID3D12Resource* mirror, ID3D12Resource* smoke)
{
    ComPtr<ID3D12Resource>& constants = m_params[HW12.GetFrame()];
    if (m_params_frame != Device.dwFrame)
    {
        const CEnvironment& environment = g_pGamePersistent->Environment();
        const CEnvDescriptorMixer& env = *environment.CurrentEnv;
        const Fvector& wind = environment.eff_Wind->GetDirection();
        const float time = Device.fTimeGlobal;
        SParams params;
        params.view_project = RImplementation.Post.GetJittered(Device.mFullTransform);
        params.hands_project.mul(CRender::get_hud_project(), Device.mView);
        params.hands_project = RImplementation.Post.GetJittered(params.hands_project);
        params.eye = Device.vCameraPosition;
        params.mip_bias = RImplementation.Post.GetMipBias();
        params.size.set(float(HW.m_SceneWidth), float(HW.m_SceneHeight));
        params.fog_near = env.fog_near;
        params.fog_far = env.fog_far;
        params.fog_color = env.fog_color;
        params.water_light = env.m_fWaterIntensity;
        params.timers.set(time, time * 10.f, time / 10.f, _sin(time));
        params.water_wind.set(wind.x, wind.z, environment.wind_strength_factor, time);
        params.ambient.set(env.ambient.x, env.ambient.y, env.ambient.z, 0.f);
        params.hemi_color.set(env.hemi_color.x, env.hemi_color.y, env.hemi_color.z, 0.f);
        params.sun_color.set(env.sun_color.x, env.sun_color.y, env.sun_color.z, 0.f);
        params.sun_way.set(env.sun_dir.x, env.sun_dir.y, env.sun_dir.z, 0.f);
        if (!HW12.FillUpload(&params, sizeof(params), HW12.GetTemporary(), constants))
            return false;
        m_params_frame = Device.dwFrame;
        m_views = 0;
    }
    if (!m_water_buffer && !m_water_corners.empty() &&
        !HW12.CreateCopy(&m_water_corners.front(), m_water_corners.size(), HW12.GetTemporary(), m_water_buffer))
        return false;
    if (!m_level_buffer && !m_level_corners.empty() &&
        !HW12.CreateCopy(&m_level_corners.front(), m_level_corners.size() * sizeof(FVF::LIT), HW12.GetTemporary(),
            m_level_buffer))
        return false;

    D3D12_SHADER_RESOURCE_VIEW_DESC nothing = {};
    nothing.Format = DXGI_FORMAT_R32_FLOAT;
    nothing.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    nothing.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    nothing.Texture2D.MipLevels = 1;
    ID3D12Resource* inputs[INPUTS] = { depth, position, RImplementation.Post.GetExposure(), mirror, smoke };
    const u32 step = HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    const u32 first = INPUTS * (HW12.GetFrame() * 2 + m_views++);
    D3D12_CPU_DESCRIPTOR_HANDLE descriptor = m_descriptors->GetCPUDescriptorHandleForHeapStart();
    descriptor.ptr += first * step;
    for (u32 i = 0; i < INPUTS; ++i, descriptor.ptr += step)
        HW12.pDevice->CreateShaderResourceView(inputs[i], inputs[i] ? NULL : &nothing, descriptor);

    ID3D12DescriptorHeap* heap = m_descriptors.Get();
    D3D12_GPU_DESCRIPTOR_HANDLE views = m_descriptors->GetGPUDescriptorHandleForHeapStart();
    HW12.pList->SetDescriptorHeaps(1, &heap);
    HW12.pList->SetGraphicsRootSignature(m_root.Get());
    HW12.pList->SetGraphicsRootConstantBufferView(1, constants->GetGPUVirtualAddress());
    if (m_water_buffer)
        HW12.pList->SetGraphicsRootShaderResourceView(3, m_water_buffer->GetGPUVirtualAddress());
    views.ptr += first * step;
    HW12.pList->SetGraphicsRootDescriptorTable(4, views);
    views.ptr += (VIEWS - first) * step;
    HW12.pList->SetGraphicsRootDescriptorTable(5, views);
    HW12.pList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    return true;
}

void CForward::Draw(const SWater& water, u32 pass)
{
    const SDraw draw = { water.first, m_pictures.Get(water.base), m_pictures.Get("water\\water_normal"),
        m_pictures.Get("water\\water_dudv"), m_pictures.Get("water\\water_foam"), u32(water.is_soft ? SOFT : 0) };
    if (draw.base == u32(-1) || draw.ripples == u32(-1) || draw.bend == u32(-1) || draw.foam == u32(-1))
        return;
    HW12.pList->SetPipelineState(m_passes[pass].Get());
    HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
    HW12.pList->DrawInstanced(water.count, 1, 0, 0);
}

void CForward::Draw(const SBatch& batch, u32 pass)
{
    const bool is_lit = RImplementation.Rays.IsSmokeEnabled();
    const u32 picture = batch.mode & PLAIN ? 0 : m_pictures.Get(pass == PASS_DISTORT ? batch.bend : batch.base);
    const SDraw draw = { batch.first, picture, 0, 0, 0, is_lit ? batch.mode : batch.mode & ~LIT };
    ID3D12Resource* corners = batch.is_level ? m_level_buffer.Get() : m_corners_buffer[HW12.GetFrame()].Get();
    if (draw.base == u32(-1))
        return;
    HW12.pList->SetGraphicsRootShaderResourceView(2, corners->GetGPUVirtualAddress());
    HW12.pList->SetPipelineState(m_passes[pass].Get());
    HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
    HW12.pList->DrawInstanced(batch.mode & TRIANGLES ? batch.count : batch.count / 4 * 6, 1, 0, 0);
}

void CForward::RenderWaves(ID3D12Resource* waves, ID3D12Resource* depth)
{
    const D3D12_RESOURCE_STATES idle = D3D12_RESOURCE_STATE_COMMON;
    const D3D12_RESOURCE_STATES rays = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE; // they read it afterwards
    const D3D12_RESOURCE_STATES read = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    const D3D12_RESOURCE_STATES target = D3D12_RESOURCE_STATE_RENDER_TARGET;
    const D3D12_RESOURCE_BARRIER before[2] = { CHW12::GetTransition(waves, rays, target),
        CHW12::GetTransition(depth, idle, read) };
    const D3D12_RESOURCE_BARRIER after[2] = { CHW12::GetTransition(waves, target, rays),
        CHW12::GetTransition(depth, read, idle) };
    HW12.BeginTime(CHW12::TIME_FORWARD);
    HW12.pList->ResourceBarrier(2, before);
    HW12.SetTarget(waves);
    HW12.ClearTarget();
    if ((!m_waters.empty() || !m_meshes.empty()) && BeginDraw(depth, NULL, NULL, NULL))
    {
        for (u32 i = 0; i < m_waters.size(); ++i)
        {
            vis_data& vis = m_waters[i].visual->vis;
            if (RImplementation.ViewBase.testSphere_dirty(vis.sphere.P, vis.sphere.R))
                Draw(m_waters[i], PASS_WAVES);
        }
        for (xr_map<const dxRender_Visual*, SBatch>::const_iterator mesh = m_meshes.begin(); mesh != m_meshes.end();
            ++mesh)
        {
            const vis_data& vis = mesh->first->vis;
            if ((mesh->second.mode & GLASS) && mesh->second.count &&
                RImplementation.ViewBase.testSphere_dirty(Fvector(vis.sphere.P), vis.sphere.R))
                Draw(mesh->second, PASS_GLASS_WAVES);
        }
    }
    HW12.pList->ResourceBarrier(2, after);
    HW12.EndTime();
}

void CForward::Render(ID3D12Resource* image, ID3D12Resource* distortion, ID3D12Resource* position, ID3D12Resource* depth)
{
    xr_vector<const SWater*> waters;
    for (u32 i = 0; i < m_waters.size(); ++i)
        if (m_waters[i].frame == Device.dwFrame)
            waters.push_back(&m_waters[i]);
    std::sort(waters.begin(), waters.end(),
        [](const SWater* a, const SWater* b)
        {
            return a->distance > b->distance;
        });
    // the parts of one effect are equally far and keep their order, as in mapSorted
    std::stable_sort(m_batches.begin(), m_batches.end(),
        [](const SBatch& a, const SBatch& b)
        {
            return a.distance > b.distance;
        });

    ComPtr<ID3D12Resource>& corners = m_corners_buffer[HW12.GetFrame()];
    ID3D12Resource* mirror = RImplementation.Rays.GetMirror();
    ID3D12Resource* smoke = RImplementation.Rays.GetSmoke();
    if (depth && (!waters.empty() || !m_batches.empty()) && BeginDraw(depth, position, mirror, smoke) &&
        (m_corners.empty() ||
            HW12.FillUpload(&m_corners.front(), m_corners.size() * sizeof(FVF::LIT), HW12.GetTemporary(), corners)))
    {
        const D3D12_RESOURCE_STATES idle = D3D12_RESOURCE_STATE_COMMON;
        const D3D12_RESOURCE_STATES rays = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE; // they have written it
        const D3D12_RESOURCE_STATES read = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        const D3D12_RESOURCE_STATES target = D3D12_RESOURCE_STATE_RENDER_TARGET;
        ID3D12Resource* exposure = RImplementation.Post.GetExposure();
        const D3D12_RESOURCE_BARRIER before[7] = {
            CHW12::GetTransition(depth, idle, read),
            CHW12::GetTransition(position, idle, read),
            CHW12::GetTransition(exposure, idle, read),
            CHW12::GetTransition(mirror, rays, read),
            CHW12::GetTransition(smoke, rays, read),
            CHW12::GetTransition(image, idle, target),
            distortion ? CHW12::GetTransition(distortion, idle, target) : D3D12_RESOURCE_BARRIER(),
        };
        const D3D12_RESOURCE_BARRIER after[7] = {
            CHW12::GetTransition(depth, read, idle),
            CHW12::GetTransition(position, read, idle),
            CHW12::GetTransition(exposure, read, idle),
            CHW12::GetTransition(mirror, read, rays),
            CHW12::GetTransition(smoke, read, rays),
            CHW12::GetTransition(image, target, idle),
            distortion ? CHW12::GetTransition(distortion, target, idle) : D3D12_RESOURCE_BARRIER(),
        };
        HW12.BeginTime(CHW12::TIME_FORWARD);
        HW12.pList->ResourceBarrier(distortion ? 7 : 6, before);
        HW12.SetTarget(image);
        // the fire is among the first and the smoke comes over it, or they would change places as one walks around them
        for (u32 order = 0; order < ORDERS; ++order)
        {
            for (u32 i = 0; order == ORDER_FIRST && i < waters.size(); ++i)
                Draw(*waters[i], PASS_WATER);
            for (u32 i = 0; i < m_batches.size(); ++i)
                if (m_batches[i].pass != PASSES && m_batches[i].order == order)
                    Draw(m_batches[i], m_batches[i].pass);
        }
        if (distortion)
        {
            HW12.SetTarget(distortion);
            for (u32 i = 0; i < waters.size(); ++i)
                Draw(*waters[i], PASS_WATER_DISTORT);
            for (u32 i = 0; i < m_batches.size(); ++i)
                if (m_batches[i].bend.size())
                    Draw(m_batches[i], PASS_DISTORT);
        }
        HW12.pList->ResourceBarrier(distortion ? 7 : 6, after);
        HW12.EndTime();
    }
    m_batches.clear();
    m_corners.clear();
}
