#include "stdafx.h"
#include "Deferred.h"
#include "Forward.h"
#include "LevelTriangles.h"
#include "ModelTriangles.h"
#include "TextureFile.h"
#include "../xrRender/FBasicVisual.h"
#include "../xrRender/dxRenderDeviceRender.h"
#include "../xrRender/FTreeVisual.h"
#include "../xrRender/FLOD.h"
#include "../../xrEngine/fmesh.h"

static const float HANDS_DEPTH = .02f; // the hands lie before it, all the rest behind: HUD in the shaders

// frame in deferred.h, as far from each other as a view of the constants wants it
struct alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) CDeferred::SParams
{
    Fmatrix view_project;
    Fmatrix view;
    float mip_bias;
    float height;
    float relief;
    float moment;
    Fvector4 wave;
    Fvector2 wind;
    Fvector2 jitter;
    Fvector2 size;
    Fvector2 to_depth;
    Fmatrix before;
    Fvector eye_before;
    float unused3;
    Fvector eye;
    float unused4;
    Fvector ahead;
};

// tree in deferred.h
struct CDeferred::STree
{
    Fvector4 to_world[3];
    Fvector2 hemi;
    Fvector2 lean;
    float ground;
    Fvector unused;
};

// tufts in deferred.h
struct CDeferred::STufts
{
    Fvector4 wave;
    Fvector2 wind;
    u32 first;
    u32 unused;
};

// A corner of a tuft, as deferred.vs reads it.
struct CDeferred::SBlade
{
    Fvector P;
    Fvector2 place;
    float height; // from 0 at the ground to 1
};

static const float NONE[4] = { 0.f, 0.f, 0.f, 0.f };
static const float FAR_AWAY[4] = { 1.f, 1.f, 1.f, 1.f }; // the depth where there is nothing

enum
{
    BUMP = 1,
    DETAIL = 2,
    DETAIL_BUMP = 4,
    LIGHT_MAP = 8,
    PARALLAX = 16,
    SWAYS = 32,
    RELIEF = 64,
    PAINTED = 128
}; // mode of SDraw

CDeferred::CDeferred()
{
    m_loading = 0;
    m_motion_frame = u32(-1);
}

void CDeferred::Create()
{
    const DXGI_FORMAT formats[4] = { DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R32_FLOAT,
        DXGI_FORMAT_R16G16B16A16_FLOAT }; // rt_Position, rt_Color, the depth, the motion
    const D3D12_DESCRIPTOR_HEAP_DESC heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, MAX_PICTURES,
        D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
    const D3D12_RENDER_TARGET_BLEND_DESC doubled = CHW12::GetBlend(D3D12_BLEND_DEST_COLOR, D3D12_BLEND_SRC_COLOR),
                                         over = CHW12::GetBlend(D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA);
    D3D12_RENDER_TARGET_BLEND_DESC covers =
        CHW12::GetBlend(D3D12_BLEND_ONE, D3D12_BLEND_SRC1_COLOR); // and it is wet: the gloss lies in alpha
    covers.DestBlendAlpha = D3D12_BLEND_SRC1_ALPHA;
    covers.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    D3D12_RENDER_TARGET_BLEND_DESC alone = covers;
    alone.BlendEnable = FALSE;
    const bool created = HW12.CreatePass("deferred", NULL, formats, 4, m_root, m_passes[PASS_SOLID]) &&
        HW12.CreatePass("deferred", "GROUND", formats, 4, m_root, m_passes[PASS_GROUND]) &&
        HW12.CreatePass("deferred", "HOLES", formats, 4, m_root, m_passes[PASS_HOLES]) &&
        HW12.CreatePass("deferred", "TREE", formats, 4, m_root, m_passes[PASS_TREE]) &&
        HW12.CreatePass("deferred", "TREE_HOLES", formats, 4, m_root, m_passes[PASS_TREE_HOLES]) &&
        HW12.CreatePass("deferred", "MODEL", formats, 4, m_root, m_passes[PASS_MODEL]) &&
        HW12.CreatePass("deferred", "MODEL_HOLES", formats, 4, m_root, m_passes[PASS_MODEL_HOLES]) &&
        HW12.CreatePass("deferred", "GRASS", formats, 4, m_root, m_passes[PASS_GRASS], D3D12_CULL_MODE_NONE) &&
        HW12.CreatePass("deferred", "LOD", formats, 4, m_root, m_passes[PASS_LOD], D3D12_CULL_MODE_NONE) &&
        HW12.CreatePass("deferred", "SPRITES", formats, 4, m_root, m_passes[PASS_SPRITES], D3D12_CULL_MODE_NONE) &&
        HW12.CreatePass("marks", "LEVEL", doubled, formats[1], m_root, m_passes[PASS_LEVEL_MARK], DXGI_FORMAT_D32_FLOAT,
            D3D12_CULL_MODE_BACK) &&
        HW12.CreatePass("marks", "LEVEL", over, formats[1], m_root, m_passes[PASS_LEVEL_MARK_OVER],
            DXGI_FORMAT_D32_FLOAT, D3D12_CULL_MODE_BACK) &&
        HW12.CreatePass("marks", NULL, doubled, formats[1], m_root, m_passes[PASS_MARK], DXGI_FORMAT_D32_FLOAT,
            D3D12_CULL_MODE_BACK) &&
        HW12.CreatePass("marks", NULL, doubled, formats[1], m_root, m_passes[PASS_BODY_MARK], DXGI_FORMAT_D32_FLOAT) &&
        HW12.CreatePass("marks", "BLOOD", covers, formats[1], m_root, m_passes[PASS_BLOOD], DXGI_FORMAT_D32_FLOAT,
            D3D12_CULL_MODE_BACK) &&
        HW12.CreatePass("marks", "BLOOD", covers, formats[1], m_root, m_passes[PASS_BODY_BLOOD], DXGI_FORMAT_D32_FLOAT) &&
        HW12.CreatePass("marks", "SCREEN", over, formats[1], m_root, m_passes[PASS_SCREEN], DXGI_FORMAT_D32_FLOAT) &&
        HW12.CreatePass("deferred", "SHINE", alone, DXGI_FORMAT_R16_FLOAT, m_root, m_passes[PASS_SHINE],
            DXGI_FORMAT_D32_FLOAT, D3D12_CULL_MODE_BACK) &&
        HW12.CreatePass("deferred", "MODEL_SHINE", alone, DXGI_FORMAT_R16_FLOAT, m_root, m_passes[PASS_MODEL_SHINE],
            DXGI_FORMAT_D32_FLOAT, D3D12_CULL_MODE_BACK) &&
        SUCCEEDED(HW12.pDevice->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors))) && CreateTargets();
    CHECK_OR_EXIT(created, "DirectX 12 could not prepare the surfaces of the level, see the log.");
}

void CDeferred::Destroy()
{
    if (m_root)
        HW12.WaitIdle();
    *this = CDeferred();
}

void CDeferred::Reset()
{
    HW12.WaitIdle();
    CHECK_OR_EXIT(CreateTargets(), "DirectX 12 could not prepare the surfaces for this resolution, see the log.");
}

bool CDeferred::CreateTargets()
{
    const u32 width = HW.m_SceneWidth, height = HW.m_SceneHeight;
    return HW12.CreateShared(DXGI_FORMAT_R16_FLOAT, width, height, m_shine) &&
        HW12.CreateShared(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, m_position) &&
        HW12.CreateShared(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, m_color) &&
        HW12.CreateShared(DXGI_FORMAT_R32_FLOAT, width, height, m_depth, FAR_AWAY) &&
        HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, m_motion) &&
        HW12.CreateTarget(DXGI_FORMAT_D32_FLOAT, width, height, m_depth_buffer);
}

//////////////////////////////////////////////////////////////////////////
// The level

void CDeferred::AddVertices(const void* data, u32 size)
{
    ComPtr<ID3D12Resource> buffer;
    HW12.BeginPass();
    HW12.CreateCopy(data, size, HW12.GetTemporary(), buffer);
    HW12.EndPass();
    m_vertices.push_back(buffer);
}

bool CDeferred::CreateIndices(const void* data, u32 size, ComPtr<ID3D12Resource>& buffer)
{
    if (!HW12.CreateCopy(data, size, HW12.GetTemporary(), buffer))
        return false;
    const D3D12_RESOURCE_BARRIER readable = CHW12::GetTransition(buffer.Get(),
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_INDEX_BUFFER);
    HW12.pList->ResourceBarrier(1, &readable);
    return true;
}

void CDeferred::AddIndices(const void* data, u32 size)
{
    ComPtr<ID3D12Resource> buffer;
    HW12.BeginPass();
    CreateIndices(data, size, buffer);
    HW12.EndPass();
    m_indices.push_back(buffer);
}

u32 CDeferred::LoadTexture(const shared_str& name)
{
    const xr_map<shared_str, u32>::const_iterator known = m_textures.find(name);
    if (known != m_textures.end())
        return known->second;

    u32 index = u32(-1);
    CTextureFile file;
    ComPtr<ID3D12Resource> picture;
    if (name.size() && m_pictures.size() < MAX_PICTURES && file.Open(name, D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION) &&
        HW12.CreateTexture(file.levels, file.count, 1, HW12.GetTemporary(), picture))
    {
        D3D12_CPU_DESCRIPTOR_HANDLE descriptor = m_descriptors->GetCPUDescriptorHandleForHeapStart();
        descriptor.ptr +=
            m_pictures.size() * HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        HW12.pDevice->CreateShaderResourceView(picture.Get(), NULL, descriptor);
        index = m_pictures.size();
        m_pictures.push_back(picture);
        for (u32 i = 0; i < file.count; ++i)
            m_loading += file.levels[i].slicePitch;
        if (m_loading > (128 << 20))
        {
            // or the copies of all of them would lie in the memory at once
            HW12.EndPass();
            HW12.WaitIdle();
            HW12.GetTemporary().clear();
            HW12.BeginPass();
            m_loading = 0;
        }
    }
    m_textures[name] = index;
    return index;
}

const Fvector2& CDeferred::GetHeights(const shared_str& name, u32 mode)
{
    const xr_map<shared_str, Fvector2>::const_iterator known = m_heights.find(name);
    if (known != m_heights.end())
        return known->second;

    // a few points may lie as they like, the rest tells
    Fvector2 heights = { 0.f, 0.f };
    CTextureFile file;
    DirectX::ScratchImage plain;
    if (file.Open(name, 128) && SUCCEEDED(CTextureFile::Unpack(file.levels[0], plain)))
    {
        const DirectX::Image& image = *plain.GetImage(0, 0, 0);
        const u32 few = u32(image.width * image.height / 40);
        u32 found[256] = {};
        for (size_t y = 0; y < image.height; ++y)
            for (size_t x = 0; x < image.width; ++x)
            {
                const u8* pixel = image.pixels + y * image.rowPitch + x * 4;
                ++found[mode & PAINTED ? (pixel[0] + pixel[1] + pixel[2]) / 3 : pixel[3]];
            }
        u32 low = 0, high = 255;
        for (u32 sum = found[low]; sum <= few && low < 255; sum += found[++low])
            ;
        for (u32 sum = found[high]; sum <= few && high > low; sum += found[--high])
            ;
        heights.set(low / 255.f, high / 255.f);
    }
    return m_heights.insert(std::make_pair(name, heights)).first->second;
}

bool CDeferred::FindLook(const ShaderElement* element, SLook& look)
{
    look.pass = PASSES;
    if (!element || element->passes.size() != 1 || element->flags.iPriority / 2 || element->flags.bStrictB2F ||
        element->flags.bDistort)
        return false;
    // deffer_base[_lmh][_aref]_flat|_bump|_steep[_d|_db][-hq], as uber_deffer puts it together; of the ground
    // deffer_impl_flat[_d]; and some that stand alone
    const SPass& pass = *element->passes[0];
    const LPCSTR name = pass.ps ? *pass.ps->cName : NULL;
    const bool is_ground = name && !strncmp(name, "deffer_impl_flat", 16);
    const bool is_lod = name && !strcmp(name, "lod"), is_sprite = name && !strcmp(name, "deffer_wind");
    const bool is_level_mark = name && element->flags.bWmark && !strcmp(name, "simple");
    const bool is_mark = name && !strcmp(name, "stub_default_ma"), is_blood = name && !strcmp(name, "wallmark_blood"),
               is_screen = name && !strcmp(name, "hud3d");
    if (!name || !!element->flags.bWmark != is_level_mark ||
        (strncmp(name, "deffer_base_", 12) && !is_ground && !is_lod && !is_sprite && !is_level_mark && !is_mark &&
            !is_blood && !is_screen) ||
        strstr(name, "_steep") || strstr(name, "_atoc") || strchr(name, '('))
        return false;
    const LPCSTR corners = *pass.vs->cName;
    const bool is_model = !strncmp(corners, "deffer_model_", 13), has_holes = !!strstr(name, "_aref");
    const LPCSTR detail = strstr(name, "_d");
    const bool has_detail = detail && (detail[2] == 0 || detail[2] == '-' || detail[2] == 'b');
    SDraw& draw = look.draw;
    ZeroMemory(&draw, sizeof(draw));
    draw.mode = (strstr(name, "_bump") ? BUMP : 0) | (has_detail ? DETAIL : 0) |
        (has_detail && detail[2] == 'b' ? DETAIL_BUMP : 0) | (strstr(name, "_lmh") ? LIGHT_MAP : 0);
    if (draw.mode & BUMP && strstr(name, "-hq"))
    {
        draw.mode |= PARALLAX;
        // on a body it would swim, and every new one would stop the game for a moment; and what has holes is a thin
        // sheet: the look would catch a bar of a grate in one frame and miss it in the next one
        if (!is_model && !has_holes)
            draw.heights = GetHeights(CTextureFile::GetName(pass, "s_bumpX"), draw.mode);
        if (draw.heights.y - draw.heights.x > 0.08f) // else it is flat, and only the packing trembles
            draw.mode |= RELIEF;
    }

    const shared_str base = CTextureFile::GetName(pass, "s_base");
    draw.base = LoadTexture(base);
    draw.bump = draw.mode & BUMP ? LoadTexture(CTextureFile::GetName(pass, "s_bump")) :
        is_lod                   ? LoadTexture(CTextureFile::GetName(pass, "s_hemi")) :
                                   0;
    draw.bump_rest = draw.mode & BUMP ? LoadTexture(CTextureFile::GetName(pass, "s_bumpX")) : 0;
    if (!strncmp(name, "deffer_base_", 12) && !(draw.mode & BUMP) && !strstr(name, "_aref") &&
        !strncmp(corners, "deffer_base_", 12))
    {
        // a house that is only a picture: large walls, windows and all
        draw.heights = GetHeights(base, PAINTED);
        if (draw.heights.y - draw.heights.x > 0.15f)
        {
            draw.mode |= PAINTED | PARALLAX | RELIEF;
            draw.bump_rest = draw.base;
        }
    }
    draw.detail = draw.mode & DETAIL ? LoadTexture(CTextureFile::GetName(pass, is_ground ? "s_mask" : "s_detail")) : 0;
    draw.detail_bump = draw.mode & DETAIL_BUMP ? LoadTexture(CTextureFile::GetName(pass, "s_detailBump")) : 0;
    draw.detail_bump_rest = draw.mode & DETAIL_BUMP ? LoadTexture(CTextureFile::GetName(pass, "s_detailBumpX")) : 0;
    draw.light_map = draw.mode & LIGHT_MAP ? LoadTexture(CTextureFile::GetName(pass, "s_hemi")) : 0;
    for (u32 i = 0; is_ground && draw.mode & DETAIL && i < 4; ++i)
    {
        const char channel = "rgba"[i];
        const char picture[] = { 's', '_', 'd', 't', '_', channel, 0 }, bump[] = { 's', '_', 'd', 'n', '_', channel, 0 };
        draw.grounds[i] = LoadTexture(CTextureFile::GetName(pass, picture));
        draw.ground_bumps[i] = LoadTexture(CTextureFile::GetName(pass, bump));
        if (draw.grounds[i] == u32(-1) || draw.ground_bumps[i] == u32(-1))
            return false;
    }
    if (draw.base == u32(-1) || draw.bump == u32(-1) || draw.bump_rest == u32(-1) || draw.detail == u32(-1) ||
        draw.detail_bump == u32(-1) || draw.detail_bump_rest == u32(-1) || draw.light_map == u32(-1))
        return false;
    const CTextureDescrMngr& about = dxRenderDeviceRender::Instance().Resources->m_textures_description;
    draw.material = is_lod ? 0.f : (about.GetMaterial(base) + .5f) / 4.f; // lod.ps, CRender::apply_lmaterial
    draw.detail_scale = draw.mode & DETAIL ? about.GetDetailScale(base) : 1.f;
    const bool is_tree = !strncmp(corners, "deffer_tree_", 12), is_grass = !strncmp(corners, "deffer_detail_", 14);
    if (is_tree && strncmp(corners, "deffer_tree_s_", 14))
        draw.mode |= SWAYS;
    if (is_lod || is_sprite || is_mark || is_blood || is_screen)
        draw.stride = is_lod ? sizeof(FLOD::_hw) : sizeof(FVF::LIT);
    if (is_level_mark || is_mark || is_blood || is_screen)
    {
        const D3D11_RENDER_TARGET_BLEND_DESC blend = CForward::GetBlend(pass);
        const bool is_doubled = blend.SrcBlend == D3D_BLEND_DEST_COLOR && blend.DestBlend == D3D_BLEND_SRC_COLOR;
        const bool is_over = blend.SrcBlend == D3D_BLEND_SRC_ALPHA && blend.DestBlend == D3D_BLEND_INV_SRC_ALPHA;
        if (!blend.BlendEnable || (is_mark && !is_doubled) || (is_level_mark && !is_doubled && !is_over) ||
            (is_screen && !is_over))
            return false;
        look.pass = is_screen ? PASS_SCREEN :
            is_blood          ? PASS_BLOOD :
            is_mark           ? PASS_MARK :
            is_over           ? PASS_LEVEL_MARK_OVER :
                                PASS_LEVEL_MARK;
        return true;
    }
    if (is_model)
    {
        draw.stride = sizeof(SModelTriangles::SCorner);
        draw.place_offset = offsetof(SModelTriangles::SCorner, place);
    }
    look.pass = is_lod ? PASS_LOD :
        is_sprite      ? PASS_SPRITES :
        is_ground      ? PASS_GROUND :
        is_grass       ? PASS_GRASS :
        is_model       ? (has_holes ? PASS_MODEL_HOLES : PASS_MODEL) :
        is_tree        ? (has_holes ? PASS_TREE_HOLES : PASS_TREE) :
        has_holes      ? PASS_HOLES :
                         PASS_SOLID;
    return true;
}

// The game draws such a surface once more into its light: accum_emissive.ps and accum_emissivel.ps.
float CDeferred::GetShine(const dxRender_Visual* visual, const ShaderElement* element)
{
    if (!element->flags.bEmissive)
        return 0.f;
    const ShaderElement* special = visual->shader->E[4]._get();
    const bool is_weak = special && !special->passes.empty() && special->passes[0]->ps &&
        !strcmp(*special->passes[0]->ps->cName, "accum_emissivel");
    return is_weak ? 1.f : 16.f;
}

void CDeferred::LoadMesh(const dxRender_Visual* visual)
{
    SLevelTriangles triangles;
    const FTreeVisual* tree = dynamic_cast<const FTreeVisual*>(visual);
    if ((visual->Type != MT_NORMAL && visual->Type != MT_PROGRESSIVE && !tree) || !visual->shader ||
        !triangles.Find(visual) || triangles.vb >= m_vertices.size() || triangles.ib >= m_indices.size() ||
        !m_vertices[triangles.vb] || !m_indices[triangles.ib])
        return;

    // float3 P; D3DCOLOR N, T, B: only what lies as deferred.vs reads it
    const D3DVERTEXELEMENT9* places[2] = { NULL, NULL };
    u32 found = 0;
    for (const D3DVERTEXELEMENT9* e = triangles.format; e->Stream != 0xff; ++e)
    {
        found += (e->Usage == D3DDECLUSAGE_POSITION && e->Type == D3DDECLTYPE_FLOAT3 && e->Offset == 0) ||
            (e->Usage == D3DDECLUSAGE_NORMAL && e->Type == D3DDECLTYPE_D3DCOLOR && e->Offset == 12) ||
            (e->Usage == D3DDECLUSAGE_TANGENT && e->Type == D3DDECLTYPE_D3DCOLOR && e->Offset == 16) ||
            (e->Usage == D3DDECLUSAGE_BINORMAL && e->Type == D3DDECLTYPE_D3DCOLOR && e->Offset == 20);
        if (e->Usage == D3DDECLUSAGE_TEXCOORD && e->UsageIndex < 2 &&
            e->Type == (tree ? D3DDECLTYPE_SHORT4 : D3DDECLTYPE_SHORT2))
            places[e->UsageIndex] = e;
    }
    SMesh mesh;
    if (found != 4 || !places[0] || !FindLook(visual->shader->E[SE_R2_NORMAL_HQ]._get(), mesh.looks[0]) ||
        !FindLook(visual->shader->E[SE_R2_NORMAL_LQ]._get(), mesh.looks[1]))
        return;
    for (u32 i = 0; i < 2; ++i)
    {
        SDraw& draw = mesh.looks[i].draw;
        u32& pass = mesh.looks[i].pass;
        if (!tree && pass == PASS_TREE) // two garages of Pripyat have the shader of a tree, but the corners of a wall
            pass = PASS_SOLID;
        const bool fits = tree ? pass == PASS_TREE || pass == PASS_TREE_HOLES :
                                 pass == PASS_SOLID || pass == PASS_GROUND || pass == PASS_HOLES ||
                pass == PASS_LEVEL_MARK || pass == PASS_LEVEL_MARK_OVER;
        if (!fits || (draw.mode & LIGHT_MAP && !places[1]))
            return;
        draw.first = triangles.first_vertex * triangles.stride;
        draw.stride = triangles.stride;
        draw.place_offset = places[0]->Offset;
        draw.light_offset = draw.mode & LIGHT_MAP ? places[1]->Offset : 0;
    }
    mesh.vb = triangles.vb;
    mesh.ib = triangles.ib;
    mesh.first = triangles.first;
    mesh.count = triangles.count;
    mesh.details = triangles.details;
    mesh.tree = tree;
    mesh.shine = GetShine(visual, visual->shader->E[SE_R2_NORMAL_HQ]._get());
    m_meshes[visual] = mesh;
}

void CDeferred::LoadGrass()
{
    const CDetailManager& details = *RImplementation.Details;
    xr_vector<SBlade> blades;
    xr_vector<u16> indices;
    m_grass.resize(details.objects.size());
    HW12.BeginPass();
    for (u32 i = 0; i < m_grass.size(); ++i)
    {
        const CDetail& kind = *details.objects[i];
        SGrass& grass = m_grass[i];
        if (!FindLook(kind.shader->E[SE_R2_NORMAL_HQ]._get(), grass.look) || grass.look.pass != PASS_GRASS ||
            grass.look.draw.mode)
        {
            grass.look.pass = PASSES;
            LeaveOut(kind.shader->E[SE_R2_NORMAL_HQ]._get());
            continue;
        }
        grass.look.draw.first = blades.size() * sizeof(SBlade);
        grass.look.draw.stride = sizeof(SBlade);
        grass.look.draw.place_offset = offsetof(SBlade, place);
        grass.first = indices.size();
        grass.count = kind.number_indices;
        for (u32 k = 0; k < kind.number_vertices; ++k)
        {
            SBlade blade;
            blade.P = kind.vertices[k].P;
            blade.place.set(kind.vertices[k].u, kind.vertices[k].v);
            blade.height = blade.P.y / (kind.bv_bb.max.y - kind.bv_bb.min.y);
            blades.push_back(blade);
        }
        indices.insert(indices.end(), kind.indices, kind.indices + kind.number_indices);
    }
    HW12.EndPass();
    if (blades.empty())
        m_grass.clear();
    else
    {
        AddVertices(&blades.front(), blades.size() * sizeof(SBlade));
        AddIndices(&indices.front(), indices.size() * sizeof(u16));
    }
}

void CDeferred::Load()
{
    CTimer timer;
    timer.Start();
    LoadGrass();
    HW12.BeginPass();
    for (u32 i = 0; i < RImplementation.Visuals.size(); ++i)
        LoadMesh(RImplementation.Visuals[i]);
    HW12.EndPass();
    HW12.WaitIdle();
    m_loading = 0;

    u64 size = 0;
    for (u32 i = 0; i < m_pictures.size(); ++i)
    {
        const D3D12_RESOURCE_DESC desc = m_pictures[i]->GetDesc();
        size += HW12.pDevice->GetResourceAllocationInfo(0, 1, &desc).SizeInBytes;
    }
    u32 deep = 0;
    for (xr_map<const dxRender_Visual*, SMesh>::const_iterator i = m_meshes.begin(); i != m_meshes.end(); ++i)
        deep += i->second.looks[0].draw.mode & RELIEF ? 1 : 0;
    Msg("* DX12: %d meshes of the level out of %d, %d with a relief, %d kinds of grass, %d textures, %d MB, in %d ms",
        m_meshes.size(), RImplementation.Visuals.size(), deep, m_grass.size(), m_pictures.size(), u32(size >> 20),
        timer.GetElapsed_ms());
}

void CDeferred::Unload()
{
    if (m_root)
        HW12.WaitIdle();
    m_batches.clear();
    m_meshes.clear();
    m_grass.clear();
    m_models.clear();
    m_elements.clear();
    m_quads.clear();
    m_quad_corners.clear();
    m_level_marks.clear();
    m_marks.clear();
    m_mark_corners.clear();
    m_bodies.clear();
    m_now = SFrame();
    m_before = SFrame();
    m_textures.clear();
    m_pictures.clear();
    m_heights.clear();
    m_vertices.clear();
    m_indices.clear();
}

//////////////////////////////////////////////////////////////////////////
// The frame

extern float r_ssaGLOD_start, r_ssaGLOD_end;
float ps_r5_relief = 0.03f;

void CDeferred::LeaveOut(const ShaderElement* element)
{
    if (!element || element->passes.empty() || !element->passes[0]->vs || !element->passes[0]->ps)
        return;
    const SPass& pass = *element->passes[0];
    if (std::find(m_left_out.begin(), m_left_out.end(), pass.ps->cName) != m_left_out.end())
        return;
    const D3D11_RENDER_TARGET_BLEND_DESC blend = CForward::GetBlend(pass);
    Msg("! DX12: nobody knows how to draw with %s and %s, blending %d and %d: it is left out", *pass.vs->cName,
        *pass.ps->cName, blend.SrcBlend, blend.DestBlend);
    m_left_out.push_back(pass.ps->cName);
}

void CDeferred::AddMesh(const dxRender_Visual* visual, float area, bool is_near)
{
    const xr_map<const dxRender_Visual*, SMesh>::const_iterator found = m_meshes.find(visual);
    if (found == m_meshes.end())
    {
        LeaveOut(visual->shader->E[is_near ? SE_R2_NORMAL_HQ : SE_R2_NORMAL_LQ]._get());
        return;
    }
    const SMesh& mesh = found->second;
    SBatch batch = { &mesh.looks[is_near ? 0 : 1], m_vertices[mesh.vb].Get(), m_indices[mesh.ib].Get(), area,
        visual->vis.sphere.R, mesh.first, mesh.count, mesh.tree, 0, false, mesh.shine };
    SetDetail(mesh.details, batch);
    const bool is_mark = batch.look->pass == PASS_LEVEL_MARK || batch.look->pass == PASS_LEVEL_MARK_OVER;
    (is_mark ? m_level_marks : m_batches).push_back(batch);
}

void CDeferred::SetDetail(const FSlideWindowItem* details, SBatch& batch)
{
    if (!details)
        return;
    const float fine = _sqrt(clampr((batch.area - r_ssaGLOD_end) / (r_ssaGLOD_start - r_ssaGLOD_end), 0.f, 1.f));
    const FSlideWindow& window = details->sw[iFloor((1.f - fine) * float(details->count - 1) + 0.5f)];
    batch.first += window.offset - details->sw[0].offset;
    batch.count = window.num_tris * 3;
}

//////////////////////////////////////////////////////////////////////////
// The models

const CDeferred::SLook& CDeferred::GetLook(ShaderElement* element)
{
    SElement& known = m_elements[element];
    if (!known.held)
    {
        known.held = element;
        HW12.BeginPass();
        if (!FindLook(element, known.look))
            known.look.pass = PASSES;
        HW12.EndPass();
    }
    return known.look;
}

bool CDeferred::LoadModel(const SModelTriangles& triangles, SModel& model)
{
    xr_vector<SModelTriangles::SCorner> corners;
    triangles.GetCorners(corners);
    return HW12.CreateCopy(&corners.front(), corners.size() * sizeof(corners[0]), HW12.GetTemporary(), model.vertices) &&
        CreateIndices(triangles.indices, triangles.index_count * sizeof(u16), model.indices);
}

void CDeferred::AddModel(const dxRender_Visual* visual, const Fmatrix& transform, float area, ShaderElement* element,
    bool in_hands)
{
    SModelTriangles triangles;
    const SLook& look = GetLook(element);
    if ((look.pass != PASS_MODEL && look.pass != PASS_MODEL_HOLES) || !triangles.Find(visual))
    {
        LeaveOut(element);
        return;
    }
    xr_map<u32, SModel>::iterator known = m_models.find(triangles.key);
    if (known == m_models.end())
    {
        known = m_models.insert(std::make_pair(triangles.key, SModel())).first;
        HW12.BeginPass();
        if (!LoadModel(triangles, known->second))
            known->second.indices.Reset();
        HW12.EndPass();
    }
    const SModel& model = known->second;
    if (!model.indices)
        return;

    SBatch batch = { &look, model.vertices.Get(), model.indices.Get(), area, 0.f, triangles.first, triangles.count,
        NULL, m_bodies.size(), in_hands, GetShine(visual, element) };
    SetDetail(triangles.details, batch);
    m_batches.push_back(batch);

    // CRender::apply_lmaterial
    RImplementation.apply_object(RImplementation.val_pObject);
    const float* sky = RImplementation.o_hemi_cube;
    SBody body;
    body.sky.set(sky[CROS_impl::CUBE_FACE_POS_X], sky[CROS_impl::CUBE_FACE_POS_Y], sky[CROS_impl::CUBE_FACE_POS_Z]);
    body.sky_back.set(sky[CROS_impl::CUBE_FACE_NEG_X], sky[CROS_impl::CUBE_FACE_NEG_Y], sky[CROS_impl::CUBE_FACE_NEG_Z]);
    body.first_bone = m_now.bones.size();
    body.first_bone_before = body.first_bone;
    triangles.GetBones(transform, m_now.bones);
    const xr_map<const dxRender_Visual*, u32>::const_iterator seen = m_before.places.find(visual);
    const u32 count = m_now.bones.size() - body.first_bone;
    if (seen != m_before.places.end() && seen->second + count <= m_before.bones.size())
    {
        body.first_bone_before = m_now.bones.size();
        m_now.bones.insert(m_now.bones.end(), m_before.bones.begin() + seen->second,
            m_before.bones.begin() + seen->second + count);
    }
    m_now.places[visual] = body.first_bone;
    m_bodies.push_back(body);
}

//////////////////////////////////////////////////////////////////////////
// What is built anew in every frame

void CDeferred::AddQuads(const SLook& look, const void* corners, u32 count)
{
    const u32 first = m_quad_corners.size(), size = count * 4 * look.draw.stride;
    m_quad_corners.insert(m_quad_corners.end(), (const u8*)corners, (const u8*)corners + size);
    if (!m_quads.empty() && m_quads.back().look == &look)
        m_quads.back().count += count;
    else
    {
        const SQuads quads = { &look, first, count };
        m_quads.push_back(quads);
    }
}

void CDeferred::AddLod(const FLOD& lod, float ssa)
{
    if (!lod.shader)
        return;
    ShaderElement* element = lod.shader->E[SE_R1_LMODELS]._get();
    const SLook& look = GetLook(element);
    if (look.pass != PASS_LOD)
    {
        LeaveOut(element);
        return;
    }
    FLOD::_hw corners[4];
    lod.GetCorners(ssa, corners);
    AddQuads(look, corners, 1);
}

void CDeferred::AddSprites(const ref_shader& shader, const FVF::LIT* corners, u32 count)
{
    if (!shader)
        return;
    const SLook& look = GetLook(shader->E[0]._get());
    if (look.pass == PASS_SPRITES)
        AddQuads(look, corners, count / 4);
    else
        LeaveOut(shader->E[0]._get());
}

void CDeferred::AddMarks(const ref_shader& shader, const FVF::LIT* corners, u32 count, bool on_body)
{
    if (!shader)
        return;
    const SLook& look = GetLook(shader->E[0]._get());
    if (look.pass != PASS_MARK && look.pass != PASS_BLOOD)
    {
        LeaveOut(shader->E[0]._get());
        return;
    }
    const u32 pass = !on_body ? look.pass : look.pass == PASS_MARK ? PASS_BODY_MARK : PASS_BODY_BLOOD;
    const SMarks marks = { &look, pass, m_mark_corners.size() * sizeof(FVF::LIT), count };
    m_marks.push_back(marks);
    m_mark_corners.insert(m_mark_corners.end(), corners, corners + count);
}

bool CDeferred::AddScreen(Shader* shader, const Fmatrix& transform, const FVF::LIT* corners, u32 count)
{
    if (!shader)
        return false;
    const SLook& look = GetLook(shader->E[0]._get());
    if (look.pass != PASS_SCREEN)
        return false;
    const SMarks marks = { &look, look.pass, m_mark_corners.size() * sizeof(FVF::LIT), count };
    m_marks.push_back(marks);
    for (u32 i = 0; i < count; ++i)
    {
        m_mark_corners.push_back(corners[i]);
        transform.transform_tiny(m_mark_corners.back().p);
    }
    return true;
}

bool CDeferred::HasMotion() const
{
    return m_motion_frame == Device.dwFrame;
}

//////////////////////////////////////////////////////////////////////////
// The picture

// The hands have a projection of their own and lie before all the rest, as with CRender::rmNear of R4.
void CDeferred::SetView(ID3D12Resource* params, u32 view)
{
    const D3D12_VIEWPORT area = { 0.f, 0.f, float(HW.m_SceneWidth), float(HW.m_SceneHeight), 0.f,
        view == VIEW_HANDS ? HANDS_DEPTH : 1.f };
    HW12.pList->RSSetViewports(1, &area);
    HW12.pList->SetGraphicsRootConstantBufferView(1, params->GetGPUVirtualAddress() + view * sizeof(SParams));
}

void CDeferred::Draw()
{
    ComPtr<ID3D12Resource>& constants = m_params[HW12.GetFrame()];
    SParams params[VIEWS]; // SetView
    params[0].view_project = RImplementation.Post.GetJittered(Device.mFullTransform);
    params[0].view = Device.mView;
    params[0].mip_bias = RImplementation.Post.GetMipBias();
    params[0].height = ps_r2_df_parallax_h;
    params[0].relief = ps_r5_relief;
    params[0].moment = RImplementation.Post.IsSmoothEnabled() ? float(Device.dwFrame % 64) : -1.f;
    FTreeVisual::GetWave(params[0].wave, params[0].wind);
    params[0].jitter = RImplementation.Post.GetJitter();
    params[0].size.set(float(HW.m_SceneWidth), float(HW.m_SceneHeight));
    params[0].to_depth.set(Device.mProject._33, Device.mProject._43);
    params[0].before = m_before.view_project[0];
    params[0].eye_before = m_before.eye;
    m_now.view_project[0] = Device.mFullTransform;
    m_now.view_project[1].mul(CRender::get_hud_project(), Device.mView);
    m_now.eye = Device.vCameraPosition;
    params[0].eye = Device.vCameraPosition;
    params[0].ahead = Device.vCameraDirection;
    params[VIEW_HANDS] = params[0];
    params[VIEW_HANDS].view_project = RImplementation.Post.GetJittered(m_now.view_project[1]);
    params[VIEW_HANDS].before = m_before.view_project[1];
    params[VIEW_HANDS].to_depth.set(CRender::get_hud_project()._33, CRender::get_hud_project()._43).mul(HANDS_DEPTH);
    // a mark lies in its surface, so it is taken a little nearer: CWallmarksEngine::Render
    Fmatrix project = Device.mProject, view, both;
    project._43 -= ps_r__WallmarkSHIFT;
    view.build_camera_dir(Fvector().mad(Device.vCameraPosition, Device.vCameraDirection, ps_r__WallmarkSHIFT_V),
        Device.vCameraDirection, Device.vCameraTop);
    both.mul(project, view);
    params[VIEW_MARKS] = params[0];
    params[VIEW_MARKS].view_project = RImplementation.Post.GetJittered(both);
    ComPtr<ID3D12Resource>& bones = m_bones_upload[HW12.GetFrame()];
    if (!HW12.FillUpload(params, sizeof(params), HW12.GetTemporary(), constants) ||
        (!m_now.bones.empty() &&
            !HW12.FillUpload(&m_now.bones.front(), m_now.bones.size() * sizeof(m_now.bones[0]), HW12.GetTemporary(),
                bones)))
        return;

    const D3D12_RESOURCE_STATES target = D3D12_RESOURCE_STATE_RENDER_TARGET;
    ID3D12Resource* targets[4] = { m_position.Get(), m_color.Get(), m_depth.Get(), m_motion.Get() };
    D3D12_RESOURCE_BARRIER before[4], after[4];
    for (u32 i = 0; i < 4; ++i)
    {
        const D3D12_RESOURCE_STATES idle =
            i < 3 ? D3D12_RESOURCE_STATE_COMMON : D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        before[i] = CHW12::GetTransition(targets[i], idle, target);
        after[i] = CHW12::GetTransition(targets[i], target, idle);
    }
    ID3D12DescriptorHeap* heap = m_descriptors.Get();
    HW12.BeginTime(CHW12::TIME_DEFERRED);
    HW12.pList->ResourceBarrier(4, before);
    HW12.SetTarget(targets, 4, m_depth_buffer.Get());
    HW12.ClearDepth();
    HW12.ClearTarget(0, NONE);
    HW12.ClearTarget(1, NONE);
    HW12.ClearTarget(2, FAR_AWAY);
    HW12.ClearTarget(3, NONE);
    HW12.pList->SetDescriptorHeaps(1, &heap);
    HW12.pList->SetGraphicsRootSignature(m_root.Get());
    HW12.pList->SetGraphicsRootDescriptorTable(3, m_descriptors->GetGPUDescriptorHandleForHeapStart());
    if (!m_now.bones.empty())
        HW12.pList->SetGraphicsRootShaderResourceView(5, bones->GetGPUVirtualAddress());
    HW12.pList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // What is large hides the rest; what has holes hides little and comes last. In the level a window may lie right in
    // its wall, and the last of them stays: this must not depend on the place of the eye, or it would flicker with every step.
    std::sort(m_batches.begin(), m_batches.end(),
        [](const SBatch& a, const SBatch& b)
        {
            return a.in_hands != b.in_hands  ? a.in_hands :
                a.look->pass != b.look->pass ? a.look->pass < b.look->pass :
                a.radius != b.radius         ? a.radius > b.radius :
                a.radius > 0.f               ? std::make_pair(a.indices, a.first) < std::make_pair(b.indices, b.first) :
                                               a.area > b.area;
        });
    u32 pass = PASSES;
    ID3D12Resource *vertices = NULL, *indices = NULL;
    for (u32 i = 0; i < m_batches.size(); ++i)
    {
        const SBatch& batch = m_batches[i];
        if (!i || batch.in_hands != m_batches[i - 1].in_hands)
            SetView(constants.Get(), batch.in_hands ? VIEW_HANDS : VIEW_WORLD);
        if (pass != batch.look->pass)
            HW12.pList->SetPipelineState(m_passes[pass = batch.look->pass].Get());
        if (vertices != batch.vertices)
            HW12.pList->SetGraphicsRootShaderResourceView(2, (vertices = batch.vertices)->GetGPUVirtualAddress());
        if (indices != batch.indices)
        {
            indices = batch.indices;
            const D3D12_INDEX_BUFFER_VIEW view = { indices->GetGPUVirtualAddress(), UINT(indices->GetDesc().Width),
                DXGI_FORMAT_R16_UINT };
            HW12.pList->IASetIndexBuffer(&view);
        }
        HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(SDraw) / 4, &batch.look->draw, 0);
        if (pass == PASS_MODEL || pass == PASS_MODEL_HOLES)
            HW12.pList->SetGraphicsRoot32BitConstants(4, sizeof(SBody) / 4, &m_bodies[batch.body], 0);
        if (const FTreeVisual* tree = batch.tree)
        {
            const Fmatrix& m = tree->xform;
            STree constants;
            constants.to_world[0].set(m._11, m._21, m._31, m._41);
            constants.to_world[1].set(m._12, m._22, m._32, m._42);
            constants.to_world[2].set(m._13, m._23, m._33, m._43);
            constants.hemi = tree->GetHemi();
            constants.lean = tree->GetLean();
            constants.ground = tree->m_base;
            HW12.pList->SetGraphicsRoot32BitConstants(4, sizeof(constants) / 4, &constants, 0);
        }
        HW12.pList->DrawIndexedInstanced(batch.count, 1, batch.first, 0, 0);
    }
    SetView(constants.Get(), VIEW_WORLD);
    DrawGrass();
    DrawQuads();
    DrawMarks(constants.Get());
    DrawShine(constants.Get());
    HW12.pList->ResourceBarrier(4, after);
    HW12.EndTime();
    m_motion_frame = Device.dwFrame;
}

// The list and the bindings of Draw are open.
void CDeferred::DrawGrass()
{
    struct SPart
    {
        u32 kind;
        u32 wave; // 0 stands still, as CDetailManager::m_visibles
        u32 first;
        u32 count;
    };
    if (m_grass.empty() || !psDeviceFlags.is(rsDetails))
        return;
    CDetailManager& details = *RImplementation.Details;
    details.MT_SYNC();
    xr_vector<SPart> parts;
    m_tufts.clear();
    for (u32 wave = 0; wave < 3; ++wave)
        for (u32 i = 0; i < m_grass.size(); ++i)
        {
            SPart part = { i, wave, m_tufts.size(), 0 };
            if (m_grass[i].look.pass == PASSES)
            {
                details.m_visibles[wave][i].clear_not_free();
                continue;
            }
            details.hw_GetTufts(wave, i, m_tufts);
            part.count = m_tufts.size() - part.first;
            if (part.count)
                parts.push_back(part);
        }
    details.m_frame_rendered = Device.dwFrame; // else CDetailManager::MT_CALC would not look for those of the next one
    ComPtr<ID3D12Resource>& upload = m_tufts_upload[HW12.GetFrame()];
    if (parts.empty() ||
        !HW12.FillUpload(&m_tufts.front(), m_tufts.size() * sizeof(m_tufts[0]), HW12.GetTemporary(), upload))
        return;

    CDetailManager::SWave waves[2];
    details.hw_GetWaves(waves);
    ID3D12Resource* indices = m_indices.back().Get();
    const D3D12_INDEX_BUFFER_VIEW view = { indices->GetGPUVirtualAddress(), UINT(indices->GetDesc().Width),
        DXGI_FORMAT_R16_UINT };
    HW12.pList->SetPipelineState(m_passes[PASS_GRASS].Get());
    HW12.pList->IASetIndexBuffer(&view);
    HW12.pList->SetGraphicsRootShaderResourceView(2, m_vertices.back()->GetGPUVirtualAddress());
    HW12.pList->SetGraphicsRootShaderResourceView(5, upload->GetGPUVirtualAddress());
    for (u32 i = 0; i < parts.size(); ++i)
    {
        const SPart& part = parts[i];
        const SGrass& grass = m_grass[part.kind];
        SDraw draw = grass.look.draw;
        STufts tufts = {};
        if (part.wave)
        {
            const CDetailManager::SWave& wave = waves[part.wave - 1];
            draw.mode = SWAYS;
            tufts.wave = wave.wave;
            tufts.wind.set(wave.wind.x, wave.wind.z);
        }
        tufts.first = part.first;
        HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
        HW12.pList->SetGraphicsRoot32BitConstants(4, sizeof(tufts) / 4, &tufts, 0);
        HW12.pList->DrawIndexedInstanced(grass.count, part.count, grass.first, 0, 0);
    }
}

// The list and the bindings of Draw are open.
void CDeferred::DrawQuads()
{
    ComPtr<ID3D12Resource>& upload = m_quads_upload[HW12.GetFrame()];
    if (m_quads.empty() || !HW12.FillUpload(&m_quad_corners.front(), m_quad_corners.size(), HW12.GetTemporary(), upload))
        return;
    HW12.pList->SetGraphicsRootShaderResourceView(2, upload->GetGPUVirtualAddress());
    for (u32 i = 0; i < m_quads.size(); ++i)
    {
        const SQuads& quads = m_quads[i];
        SDraw draw = quads.look->draw;
        draw.first = quads.first;
        HW12.pList->SetPipelineState(m_passes[quads.look->pass].Get());
        HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
        HW12.pList->DrawInstanced(6, quads.count, 0, 0);
    }
}

// The list and the bindings of Draw are open. Only the colour changes, and with blood the gloss.
void CDeferred::DrawMarks(ID3D12Resource* params)
{
    ComPtr<ID3D12Resource>& upload = m_marks_upload[HW12.GetFrame()];
    if (!m_mark_corners.empty() &&
        !HW12.FillUpload(&m_mark_corners.front(), m_mark_corners.size() * sizeof(FVF::LIT), HW12.GetTemporary(), upload))
        m_marks.clear();
    if (m_marks.empty() && m_level_marks.empty())
        return;
    ID3D12Resource* color = m_color.Get();
    HW12.SetTarget(&color, 1, m_depth_buffer.Get());
    SetView(params, VIEW_MARKS);
    for (u32 i = 0; i < m_level_marks.size(); ++i)
    {
        const SBatch& batch = m_level_marks[i];
        const D3D12_INDEX_BUFFER_VIEW view = { batch.indices->GetGPUVirtualAddress(),
            UINT(batch.indices->GetDesc().Width), DXGI_FORMAT_R16_UINT };
        HW12.pList->SetPipelineState(m_passes[batch.look->pass].Get());
        HW12.pList->SetGraphicsRootShaderResourceView(2, batch.vertices->GetGPUVirtualAddress());
        HW12.pList->IASetIndexBuffer(&view);
        HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(SDraw) / 4, &batch.look->draw, 0);
        HW12.pList->DrawIndexedInstanced(batch.count, 1, batch.first, 0, 0);
    }
    if (m_marks.empty())
        return;
    HW12.pList->SetGraphicsRootShaderResourceView(2, upload->GetGPUVirtualAddress());
    for (u32 i = 0; i < m_marks.size(); ++i)
    {
        const SMarks& marks = m_marks[i];
        if (i ? marks.pass != m_marks[i - 1].pass : marks.pass == PASS_SCREEN)
            SetView(params, marks.pass == PASS_SCREEN ? VIEW_HANDS : VIEW_MARKS);
        SDraw draw = marks.look->draw;
        draw.first = marks.first;
        HW12.pList->SetPipelineState(m_passes[marks.pass].Get());
        HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
        HW12.pList->DrawInstanced(marks.count, 1, 0, 0);
    }
}

// What shines is drawn once more, only how much.
void CDeferred::DrawShine(ID3D12Resource* params)
{
    ID3D12Resource* shine = m_shine.Get();
    const D3D12_RESOURCE_BARRIER before =
        CHW12::GetTransition(shine, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const D3D12_RESOURCE_BARRIER after =
        CHW12::GetTransition(shine, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);
    HW12.pList->ResourceBarrier(1, &before);
    HW12.SetTarget(&shine, 1, m_depth_buffer.Get());
    HW12.ClearTarget();
    if (!m_now.bones.empty())
        HW12.pList->SetGraphicsRootShaderResourceView(5, m_bones_upload[HW12.GetFrame()]->GetGPUVirtualAddress());
    for (u32 i = 0; i < m_batches.size(); ++i)
    {
        const SBatch& batch = m_batches[i];
        if (batch.shine <= 0.f)
            continue;
        const bool is_model = batch.look->pass == PASS_MODEL || batch.look->pass == PASS_MODEL_HOLES;
        const D3D12_INDEX_BUFFER_VIEW view = { batch.indices->GetGPUVirtualAddress(),
            UINT(batch.indices->GetDesc().Width), DXGI_FORMAT_R16_UINT };
        SDraw draw = batch.look->draw;
        draw.material = batch.shine;
        SetView(params, batch.in_hands ? VIEW_HANDS : VIEW_WORLD);
        HW12.pList->SetPipelineState(m_passes[is_model ? PASS_MODEL_SHINE : PASS_SHINE].Get());
        HW12.pList->SetGraphicsRootShaderResourceView(2, batch.vertices->GetGPUVirtualAddress());
        HW12.pList->IASetIndexBuffer(&view);
        HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
        if (is_model)
            HW12.pList->SetGraphicsRoot32BitConstants(4, sizeof(SBody) / 4, &m_bodies[batch.body], 0);
        HW12.pList->DrawIndexedInstanced(batch.count, 1, batch.first, 0, 0);
    }
    HW12.pList->ResourceBarrier(1, &after);
}

void CDeferred::Render()
{
    PIX_EVENT(DEFERRED_DX12);
    HW12.BeginPass();
    Draw();
    HW12.EndPass();
    m_batches.clear();
    m_bodies.clear();
    m_quads.clear();
    m_quad_corners.clear();
    m_level_marks.clear();
    m_marks.clear();
    m_mark_corners.clear();
    std::swap(m_now, m_before);
    m_now.bones.clear();
    m_now.places.clear();
}
