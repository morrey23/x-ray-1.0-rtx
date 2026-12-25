#include "stdafx.h"
#include "Pictures.h"
#include "TextureFile.h"

CPictures::CPictures()
{
    m_first = 0;
    m_room = 0;
}

void CPictures::Create(ID3D12DescriptorHeap* heap, u32 first, u32 room)
{
    m_heap = heap;
    m_first = first;
    m_room = room;
}

// The game writes these files anew under the same name.
u32 CPictures::GetAge(const shared_str& name)
{
    string_path path;
    return !FS.exist(path, "$game_textures$", *name, ".dds") && FS.exist(path, "$game_saves$", *name, ".dds") ?
        FS.get_file_age(path) :
        0;
}

bool CPictures::IsLoaded(const shared_str& name) const
{
    const xr_map<shared_str, STexture>::const_iterator known = m_textures.find(name);
    return known != m_textures.end() && (!known->second.age || known->second.age == GetAge(name));
}

void CPictures::Load(const shared_str& name)
{
    if (IsLoaded(name))
        return;

    STexture texture = { m_pictures.size(), 0, 1, GetAge(name), false };
    xr_vector<shared_str> names;
    string_path path;
    if (FS.exist(path, "$game_textures$", *name, ".seq"))
    {
        // as CTexture::Load: how many in a second, then their names
        string256 line;
        IReader* reader = FS.r_open(path);
        reader->r_string(line, sizeof(line));
        texture.cycles = !stricmp(line, "cycled");
        if (texture.cycles)
            reader->r_string(line, sizeof(line));
        texture.milliseconds = 1000 / _max(atoi(line), 1);
        while (!reader->eof())
        {
            reader->r_string(line, sizeof(line));
            _Trim(line);
            if (line[0])
                names.push_back(line);
        }
        FS.r_close(reader);
    }
    else
        names.push_back(name);

    const u32 step = HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    for (u32 i = 0; i < names.size(); ++i)
    {
        CTextureFile file;
        CHW12::ComPtr<ID3D12Resource> picture;
        if (m_pictures.size() == m_room || !file.Open(names[i], D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION) ||
            !HW12.CreateTexture(file.levels, file.count, 1, HW12.GetTemporary(), picture))
        {
            Msg("! DX12: the texture %s cannot be read", *names[i]);
            continue;
        }
        D3D12_CPU_DESCRIPTOR_HANDLE descriptor = m_heap->GetCPUDescriptorHandleForHeapStart();
        descriptor.ptr += (m_first + m_pictures.size()) * step;
        HW12.pDevice->CreateShaderResourceView(picture.Get(), NULL, descriptor);
        m_pictures.push_back(picture);
        ++texture.count;
    }
    m_textures[name] = texture;
}

u32 CPictures::Get(const shared_str& name)
{
    Load(name);
    const STexture& texture = m_textures[name];
    if (!texture.count)
        return u32(-1);
    const u32 frame = Device.dwTimeContinual / texture.milliseconds % (texture.count * (texture.cycles ? 2 : 1));
    return texture.first + (frame < texture.count ? frame : texture.count * 2 - 1 - frame);
}

u64 CPictures::GetSize() const
{
    u64 size = 0;
    for (u32 i = 0; i < m_pictures.size(); ++i)
    {
        const D3D12_RESOURCE_DESC desc = m_pictures[i]->GetDesc();
        size += HW12.pDevice->GetResourceAllocationInfo(0, 1, &desc).SizeInBytes;
    }
    return size;
}
