#include "stdafx.h"
#include "Interface.h"
#include "TextureFile.h"
#include "../../xrEngine/xrTheora_Surface.h"

// draw in interface.h
struct CInterface::SDraw
{
    Fvector2 size;
    u32 first;
    u32 base;
    u32 bend;
    u32 mode;
};

static const Irect EVERYWHERE = { 0, 0, D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION, D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION };

// The passes up to PASS_LINES mix like this with what is there: with blenders\Blender_Screen_SET.cpp and the shaders
// hud\ nothing else comes. DX11 has the same numbers for it.
static const D3D12_BLEND BLENDS[][2] = {
    {        D3D12_BLEND_ONE,          D3D12_BLEND_ZERO },
    {  D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA },
    {        D3D12_BLEND_ONE,           D3D12_BLEND_ONE },
    {  D3D12_BLEND_SRC_ALPHA,           D3D12_BLEND_ONE },
    { D3D12_BLEND_DEST_COLOR,          D3D12_BLEND_ZERO },
    { D3D12_BLEND_DEST_COLOR,     D3D12_BLEND_SRC_COLOR },
};

CInterface::CInterface()
{
    m_target = SCREEN;
    m_scissor = EVERYWHERE;
}

void CInterface::Create()
{
    const DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM; // of the screen, CHW12::CreateScreen
    const D3D12_DESCRIPTOR_HEAP_DESC heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, FIRST_PICTURE + MAX_PICTURES,
        D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
    bool is_ready = SUCCEEDED(HW12.pDevice->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
    for (u32 i = 0; is_ready && i < PASS_LINES; ++i)
        is_ready =
            HW12.CreatePass("interface", NULL, CHW12::GetBlend(BLENDS[i][0], BLENDS[i][1]), format, m_root, m_passes[i]);
    is_ready = is_ready &&
        HW12.CreatePass("interface", NULL, CHW12::GetBlend(BLENDS[PASS_OVER][0], BLENDS[PASS_OVER][1]), format, m_root,
            m_passes[PASS_LINES], DXGI_FORMAT_UNKNOWN, D3D12_CULL_MODE_NONE, D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE) &&
        HW12.CreatePass("interface", "MENU", CHW12::GetBlend(BLENDS[PASS_SET][0], BLENDS[PASS_SET][1]), format, m_root,
            m_passes[PASS_MENU]);
    CHECK_OR_EXIT(is_ready, "DirectX 12 could not prepare the interface, see the log.");
    m_pictures.Create(m_descriptors.Get(), FIRST_PICTURE, MAX_PICTURES);
}

void CInterface::Destroy()
{
    if (m_root)
        HW12.WaitIdle();
    *this = CInterface();
}

//////////////////////////////////////////////////////////////////////////
// What the game draws

CTexture* CInterface::GetTexture(const Shader* shader)
{
    const ShaderElement* element = shader ? shader->E[0]._get() : NULL;
    CTexture* texture =
        element && !element->passes.empty() ? CTextureFile::GetTexture(*element->passes[0], "s_base") : NULL;
    if (texture && !texture->flags.bLoaded)
        texture->Load();
    return texture;
}

bool CInterface::FindLook(const Shader* shader, bool is_lines, SBatch& batch)
{
    const ShaderElement* element = shader ? shader->E[0]._get() : NULL;
    if (!element || element->passes.size() != 1 || !element->passes[0]->ps || !element->passes[0]->vs)
        return false;
    const SPass& pass = *element->passes[0];
    const struct
    {
        LPCSTR name;
        u32 mode;
    }					pixels[]	= { { "stub_default", 0 }, { "stub_default_ma", FADED }, { "hud_font", LETTERS }, { "font2", INVERTED }, { "simple_color", PLAIN }, { "yuv2rgb", FILM } },
						corners[]	= { { "stub_notransform_t", 0 }, { "stub_notransform_t_m2", DOUBLED }, { "stub_notransform_t_m4", FOURFOLD }, { "hud_crosshair", 0 }, { "stub_default", IN_WORLD } };
    const u32 pixels_count = sizeof(pixels) / sizeof(pixels[0]), corners_count = sizeof(corners) / sizeof(corners[0]);
    u32 p = 0, c = 0;
    while (p < pixels_count && xr_strcmp(pass.ps->cName, pixels[p].name))
        ++p;
    while (c < corners_count && xr_strcmp(pass.vs->cName, corners[c].name))
        ++c;

    const D3D11_RENDER_TARGET_BLEND_DESC blend = CForward::GetBlend(pass);
    batch.pass = blend.BlendEnable ? PASS_OVER : PASS_SET;
    while (blend.BlendEnable && batch.pass < PASS_LINES &&
        (blend.SrcBlend != D3D_BLEND(BLENDS[batch.pass][0]) || blend.DestBlend != D3D_BLEND(BLENDS[batch.pass][1])))
        ++batch.pass;
    if (p == pixels_count || c == corners_count || batch.pass == PASS_LINES || (is_lines && batch.pass != PASS_OVER))
    {
        RImplementation.Deferred.LeaveOut(element);
        return false;
    }
    if (is_lines)
        batch.pass = PASS_LINES;
    batch.mode = pixels[p].mode | corners[c].mode;
    batch.base = 0;
    if (batch.mode & PLAIN)
        return true;

    CTexture* texture = GetTexture(shader);
    if (!texture)
        return false;
    const ref_constant sampler = pass.constants->get("smp_base");
    D3D_SAMPLER_DESC samplers[D3D_COMMONSHADER_SAMPLER_SLOT_COUNT] = {};
    bool is_used[D3D_COMMONSHADER_SAMPLER_SLOT_COUNT] = {};
    pass.state->state_code.UpdateDesc(samplers, is_used, 0);
    if (sampler && samplers[sampler->samp.index].AddressU == D3D_TEXTURE_ADDRESS_CLAMP)
        batch.mode |= CLAMPED;
    if (batch.mode & FILM)
    {
        if (!texture->pTheora)
            return false;
        batch.base = GetFilm(*texture);
        return true;
    }
    if (!m_pictures.IsLoaded(texture->cName))
    {
        HW12.BeginPass();
        m_pictures.Load(texture->cName);
        HW12.EndPass();
    }
    batch.base = m_pictures.Get(texture->cName);
    if (batch.base != u32(-1))
        batch.base += FIRST_PICTURE;
    return batch.base != u32(-1);
}

// As CTexture::apply_theora.
u32 CInterface::GetFilm(CTexture& texture)
{
    typedef xr_map<const CTexture*, SFilm> films;
    films::iterator known = m_films.find(&texture);
    if (known == m_films.end())
    {
        SFilm film;
        film.first = WINDOWS + m_films.size() * FILM_VIEWS;
        if (m_films.size() == FILMS)
        { // it takes the place of the one that has ended first
            const films::iterator oldest = std::min_element(m_films.begin(), m_films.end(),
                [](const films::value_type& a, const films::value_type& b)
                {
                    return a.second.frame < b.second.frame;
                });
            film = oldest->second;
            m_films.erase(oldest);
        }
        film.shown = 0;
        known = m_films.insert(std::make_pair(&texture, film)).first;
    }
    SFilm& film = known->second;
    film.frame = Device.dwFrame;
    CTheoraSurface& player = *texture.pTheora;
    if (player.Update(texture.m_play_time != u32(-1) ? texture.m_play_time : Device.dwTimeContinual))
    {
        DirectX::Image image = {};
        image.width = player.Width(false);
        image.height = player.Height(false);
        image.format = DXGI_FORMAT_R8G8B8A8_UNORM;
        image.rowPitch = image.width * sizeof(u32);
        image.slicePitch = image.rowPitch * image.height;
        xr_vector<u32> pixels(image.width * image.height);
        image.pixels = (u8*)&pixels.front();
        int end = 0;
        player.DecompressFrame(&pixels.front(), u32(image.width) - player.Width(true), end);

        ComPtr<ID3D12Resource> picture;
        HW12.BeginPass();
        if (HW12.CreateTexture(&image, 1, 1, HW12.GetTemporary(), picture))
        {
            D3D12_CPU_DESCRIPTOR_HANDLE descriptor = m_descriptors->GetCPUDescriptorHandleForHeapStart();
            descriptor.ptr += (film.first + ++film.shown % FILM_VIEWS) *
                HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            HW12.pDevice->CreateShaderResourceView(picture.Get(), NULL, descriptor);
            if (film.picture)
                HW12.GetTemporary().push_back(film.picture);
            film.picture = picture;
        }
        HW12.EndPass();
    }
    return film.shown ? film.first + film.shown % FILM_VIEWS : u32(-1);
}

void CInterface::AddCorners(const FVF::TL* corners, u32 count, EKind kind)
{
    switch (kind)
    {
    case TRIANGLES:
    case LINES: m_corners.insert(m_corners.end(), corners, corners + count); break;
    case STRIP:
        for (u32 i = 2; i < count; ++i)
        { // every second one is turned round
            const FVF::TL triangle[3] = { corners[i - 2 + i % 2], corners[i - 1 - i % 2], corners[i] };
            m_corners.insert(m_corners.end(), triangle, triangle + 3);
        }
        break;
    case LINE_STRIP:
        for (u32 i = 1; i < count; ++i)
            m_corners.insert(m_corners.end(), corners + i - 1, corners + i + 1);
        break;
    case SPRITES:
        for (u32 i = 0; i + 4 <= count; i += 4)
        {
            const FVF::TL sprite[6] = { corners[i], corners[i + 1], corners[i + 2], corners[i + 3], corners[i + 2],
                corners[i + 1] };
            m_corners.insert(m_corners.end(), sprite, sprite + 6);
        }
        break;
    }
}

void CInterface::Add(Shader* shader, const FVF::TL* corners, u32 count, EKind kind)
{
    SBatch batch;
    if (!FindLook(shader, kind == LINES || kind == LINE_STRIP, batch) || (batch.mode & IN_WORLD) ||
        (m_target != SCREEN && !CreateWindows()))
        return;
    const u32 first = m_corners.size();
    AddCorners(corners, count, kind);
    if (m_corners.size() > first)
        AddBatch(batch, first);
}

void CInterface::Add(Shader* shader, const Fmatrix& transform, const FVF::LIT* corners, u32 count, EKind kind)
{
    SBatch batch;
    if (m_target != SCREEN || !FindLook(shader, kind == LINES || kind == LINE_STRIP, batch) || !(batch.mode & IN_WORLD))
        return;
    Fmatrix full;
    full.mul(Device.mFullTransform, transform);
    xr_vector<FVF::TL> seen(count);
    for (u32 i = 0; i < count; ++i)
    {
        const Fvector& p = corners[i].p;
        full.transform(seen[i].p, Fvector4().set(p.x, p.y, p.z, 1.f));
        seen[i].color = corners[i].color;
        seen[i].uv = corners[i].t;
    }
    const u32 first = m_corners.size();
    if (count)
        AddCorners(&seen.front(), count, kind);
    if (m_corners.size() > first)
        AddBatch(batch, first);
}

void CInterface::AddBatch(SBatch& batch, u32 first)
{
    batch.target = m_target;
    batch.scissor = m_scissor;
    batch.first = first;
    batch.count = m_corners.size() - first;
    if (batch.base == u32(-1) || m_scissor.x1 >= m_scissor.x2 || m_scissor.y1 >= m_scissor.y2)
    { // a film that has not begun, or nothing is let through
        m_corners.resize(first);
        return;
    }
    SBatch* last = m_batches.empty() ? NULL : &m_batches.back();
    if (last && last->target == batch.target && last->pass == batch.pass && last->base == batch.base &&
        last->mode == batch.mode && last->scissor.cmp(batch.scissor) && last->first + last->count == first)
        last->count += batch.count;
    else
        m_batches.push_back(batch);
}

void CInterface::AddMenu()
{
    SBatch batch;
    batch.target = SCREEN;
    batch.pass = PASS_MENU;
    batch.base = 0;
    batch.mode = 0;
    batch.scissor = EVERYWHERE;
    batch.first = 0;
    batch.count = 3;
    for (u32 i = 0; i < m_batches.size(); ++i)
        if (m_batches[i].target == BEND)
            batch.mode = BENT;
    if (CreateWindows())
        m_batches.push_back(batch);
    m_target = SCREEN;
}

void CInterface::SetTarget(ETarget target)
{
    m_target = target;
}

void CInterface::SetScissor(const Irect* rect)
{
    m_scissor = rect ? *rect : EVERYWHERE;
}

//////////////////////////////////////////////////////////////////////////
// The drawing

// As large as the screen, that only changes when the GPU has nothing left to do: CHW12::ResizeSwapChain.
bool CInterface::CreateWindows()
{
    const u32 step = HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_CPU_DESCRIPTOR_HANDLE descriptor = m_descriptors->GetCPUDescriptorHandleForHeapStart();
    for (u32 i = 0; i < WINDOWS; ++i, descriptor.ptr += step)
    {
        if (m_windows[i] && m_windows[i]->GetDesc().Width == Device.dwWidth &&
            m_windows[i]->GetDesc().Height == Device.dwHeight)
            continue;
        if (!HW12.CreateTarget(DXGI_FORMAT_R8G8B8A8_UNORM, Device.dwWidth, Device.dwHeight, m_windows[i],
                i == BEND - MENU ? CHW12::EVEN : NULL))
            return false;
        HW12.pDevice->CreateShaderResourceView(m_windows[i].Get(), NULL, descriptor);
    }
    return true;
}

ID3D12Resource* CInterface::GetTarget(ETarget target) const
{
    return target == SCREEN ? HW12.GetScreen() : m_windows[target - MENU].Get();
}

void CInterface::Draw(const SBatch& batch)
{
    const u32 bend = batch.mode & IN_WORLD ? FIRST_DEPTH + HW12.GetFrame() :
                                             1; // the menu lies in the first descriptor, what bends it in the second
    const D3D12_RESOURCE_DESC desc = GetTarget(batch.target)->GetDesc();
    const D3D12_RECT scissor = { batch.scissor.x1, batch.scissor.y1, batch.scissor.x2, batch.scissor.y2 };
    const SDraw draw = {
        { float(desc.Width), float(desc.Height) },
        batch.first, batch.base, bend, batch.mode
    };
    HW12.pList->SetPipelineState(m_passes[batch.pass].Get());
    HW12.pList->IASetPrimitiveTopology(batch.pass == PASS_LINES ? D3D_PRIMITIVE_TOPOLOGY_LINELIST :
                                                                  D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    HW12.pList->RSSetScissorRects(1, &scissor);
    HW12.pList->SetGraphicsRoot32BitConstants(0, sizeof(draw) / 4, &draw, 0);
    HW12.pList->DrawInstanced(batch.count, 1, 0, 0);
}

void CInterface::Render()
{
    if (m_batches.empty())
        return;
    const D3D12_RESOURCE_STATES drawn = D3D12_RESOURCE_STATE_RENDER_TARGET;
    const D3D12_RESOURCE_STATES read = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    const D3D12_RESOURCE_STATES idle[TARGETS] = { D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE }; // as CHW12 creates them
    const bool has_world = std::find_if(m_batches.begin(), m_batches.end(),
                               [](const SBatch& batch)
                               {
                                   return !!(batch.mode & IN_WORLD);
                               }) != m_batches.end();
    ID3D12Resource* depth = has_world ? RImplementation.Deferred.GetDepth() : NULL;
    ComPtr<ID3D12Resource> corners;
    HW12.BeginPass();
    if (m_corners.empty() || HW12.CreateUpload(&m_corners.front(), m_corners.size() * sizeof(FVF::TL), corners))
    {
        ID3D12DescriptorHeap* heap = m_descriptors.Get();
        HW12.pList->SetDescriptorHeaps(1, &heap);
        HW12.pList->SetGraphicsRootSignature(m_root.Get());
        if (corners)
        {
            HW12.pList->SetGraphicsRootShaderResourceView(1, corners->GetGPUVirtualAddress());
            HW12.GetTemporary().push_back(corners);
        }
        HW12.pList->SetGraphicsRootDescriptorTable(2, m_descriptors->GetGPUDescriptorHandleForHeapStart());
        if (depth)
        {
            D3D12_CPU_DESCRIPTOR_HANDLE descriptor = m_descriptors->GetCPUDescriptorHandleForHeapStart();
            descriptor.ptr += (FIRST_DEPTH + HW12.GetFrame()) *
                HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            HW12.pDevice->CreateShaderResourceView(depth, NULL, descriptor);
            const D3D12_RESOURCE_BARRIER begin = CHW12::GetTransition(depth, D3D12_RESOURCE_STATE_COMMON, read);
            HW12.pList->ResourceBarrier(1, &begin);
        }

        for (u32 i = 0; i < m_batches.size(); ++i)
        {
            const ETarget target = m_batches[i].target;
            if (!i || target != m_batches[i - 1].target)
            {
                const D3D12_RESOURCE_BARRIER begin = CHW12::GetTransition(GetTarget(target), idle[target], drawn);
                HW12.pList->ResourceBarrier(1, &begin);
                HW12.SetTarget(GetTarget(target));
                if (target == MENU)
                    HW12.ClearTarget();
                if (target == BEND)
                    HW12.ClearTarget(0, CHW12::EVEN);
            }
            const D3D12_RESOURCE_BARRIER before[2] = { CHW12::GetTransition(m_windows[0].Get(), idle[MENU], read),
                CHW12::GetTransition(m_windows[1].Get(), idle[BEND], read) };
            const D3D12_RESOURCE_BARRIER after[2] = { CHW12::GetTransition(m_windows[0].Get(), read, idle[MENU]),
                CHW12::GetTransition(m_windows[1].Get(), read, idle[BEND]) };
            if (m_batches[i].pass == PASS_MENU)
                HW12.pList->ResourceBarrier(2, before);
            Draw(m_batches[i]);
            if (m_batches[i].pass == PASS_MENU)
                HW12.pList->ResourceBarrier(2, after);
            if (i + 1 == m_batches.size() || target != m_batches[i + 1].target)
            {
                const D3D12_RESOURCE_BARRIER end = CHW12::GetTransition(GetTarget(target), drawn, idle[target]);
                HW12.pList->ResourceBarrier(1, &end);
            }
        }
        if (depth)
        {
            const D3D12_RESOURCE_BARRIER end = CHW12::GetTransition(depth, read, D3D12_RESOURCE_STATE_COMMON);
            HW12.pList->ResourceBarrier(1, &end);
        }
    }
    HW12.EndPass();
    m_batches.clear();
    m_corners.clear();
}
