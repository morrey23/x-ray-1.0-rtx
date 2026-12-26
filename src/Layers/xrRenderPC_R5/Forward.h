#pragma once

#include "HW12.h"
#include "Pictures.h"
#include "Layers/xrRender/FVF.h"
#include "Layers/xrRender/SkeletonXVertRender.h"

class dxRender_Visual;
namespace PS
{
class CParticleEffect;
}

// What one can look through, drawn by HW12 over the lit scene: water, glass, fences, particles, the rain, the sun. The
// renderer hands them over instead of sorting them.
class CForward
{
public:
    // When it comes in the frame. Only those of ORDER_STRICT are sorted by the distance. ORDER_DROPS is the rain: it is
    // somewhere else in every frame, and comes only over the finished smooth picture.
    enum EOrder
    {
        ORDER_SUN,
        ORDER_FIRST,
        ORDER_STRICT,
        ORDER_LAST,
        ORDER_DROPS,
        ORDERS
    };
    // How it is drawn, as in forward.h.
    enum
    {
        LIT = 1,
        IN_HANDS = 2,
        NO_BACK = 4,
        NO_FRONT = 8,
        HARD = 16,
        TRIANGLES = 32,
        FADES = 64,
        FOGGED = 128,
        GLASS = 256,
        FARTHEST = 512,
        NEAREST = 1024,
        PLAIN = 2048,
        COLORLESS = 4096,
        ADDED = 8192
    };

    CForward();

    void Create();
    void Destroy();

    // The textures of all the particles there are, or the first smoke would stop the game for a moment.
    void Load();
    // If it comes after the light, this is what draws it. So it does with all that CDeferred does not take: what mixes
    // with the picture behind it, though it does not say that it comes late.
    static bool IsLate(const dxRender_Visual& visual);
    static D3D11_RENDER_TARGET_BLEND_DESC GetBlend(const SPass& pass);
    // If the game draws nothing there: the panes of the lamps that are a part of the level.
    static bool IsNothing(const dxRender_Visual& visual);
    // A mesh of the level that is late, or that CDeferred has not taken: corners tells the vertices of its triangles.
    void LoadMesh(dxRender_Visual* visual, const D3DVERTEXELEMENT9* format, u32 stride, const u8* vertices,
        const u16* corners, u32 count);
    bool HasMeshes() const { return !m_meshes.empty(); }
    void Unload();

    // Nobody draws it: the log tells that once.
    static void LeaveOut(const ref_shader& shader);

    // For this frame. False if it is nothing for HW12.
    bool AddMesh(dxRender_Visual* visual, float distance);
    bool AddModel(dxRender_Visual* visual, const Fmatrix& transform, float distance, bool in_hands);
    bool AddParticles(PS::CParticleEffect& effect, float distance);
    // What the game builds anew in every frame. Four corners make a sprite, in the order that the particles have, or
    // with TRIANGLES in mode three of them a triangle.
    void AddSprites(const ref_shader& shader, const FVF::LIT* corners, u32 count, EOrder order, u32 mode);
    // A particle effect of a blast that smoke_view.cs draws itself, near CEffect_Wind::HasBlast.
    static bool IsBlast(LPCSTR name);
    void AddTriangles(const ref_shader& shader, const FVF::LIT* vertices, const u16* indices, u32 count, EOrder order,
        u32 mode);
    bool HasDistortion() const;
    bool HasDrops() const;

    // For the rays, before the scene is lit: the normal of the water with its waves, and how far it is from the eye.
    void RenderWaves(ID3D12Resource* waves, ID3D12Resource* depth);
    // Into the frame, into the mask of the distortion if there is one, and the rain, if it falls, into a picture of its
    // own. The list is open, and all that is shared lies in the common state.
    void Render(ID3D12Resource* image, ID3D12Resource* distortion, ID3D12Resource* drops, ID3D12Resource* position,
        ID3D12Resource* depth);

private:
    template <class T>
    using ComPtr = CHW12::ComPtr<T>;

    enum
    {
        PASS_OVER,
        PASS_ADD,
        PASS_ALPHA_ADD,
        PASS_DISTORT,
        PASS_DROPS,
        PASS_WATER,
        PASS_WATER_DISTORT,
        PASS_WAVES,
        PASS_GLASS_WAVES,
        PASSES // and behind them those of FindPass
    };
    static constexpr u32 NO_PASS = u32(-1);
    enum
    {
        INPUTS = 5,
        VIEWS = INPUTS * 2 * CHW12::FRAMES,
        MAX_PICTURES = 512
    }; // descriptors: of the frame, twice in each, and the textures

    struct SParams;
    struct SDraw;
    struct SWater
    {
        dxRender_Visual* visual;
        shared_str base;
        u32 first;
        u32 count;
        bool is_soft;
        float distance;
        u32 frame; // Device.dwFrame that it was seen in
    };
    // All the rest is quads and triangles with a colour and a texture, but for the fog.
    struct SBatch
    {
        shared_str base;
        shared_str bend; // the texture that tells how it distorts what is behind it, empty if it does not
        float distance;
        u32 first; // corner, or the number of the fog
        u32 count;
        u32 pass; // NO_PASS if it only distorts
        EOrder order;
        u32 mode;
        bool is_level; // its corners stay in m_level_corners
    };

    bool CreatePasses();
    // The one of the particles that mixes like this with what is there; made if nobody has asked for it yet. NO_PASS if
    // it cannot be.
    u32 FindPass(D3D12_BLEND from, D3D12_BLEND to);
    // What DX11 would do with it. False if HW12 cannot.
    bool FindLook(const SPass& pass, SBatch& batch);
    bool FindLook(const ref_shader& shader, SBatch& batch); // and with the distortion
    bool FindLook(const dxRender_Visual& visual, SBatch& batch); // of a mesh, without what CDeferred draws of it
    void LoadWater(dxRender_Visual* visual, const u8* vertices, const u16* corners, u32 count);
    bool BeginDraw(ID3D12Resource* depth, ID3D12Resource* position, ID3D12Resource* mirror, ID3D12Resource* smoke);
    void Draw(const SWater& water, u32 pass);
    void Draw(const SBatch& batch, u32 pass);

    ComPtr<ID3D12RootSignature> m_root;
    xr_vector<ComPtr<ID3D12PipelineState>> m_passes;
    xr_map<std::pair<D3D12_BLEND, D3D12_BLEND>, u32> m_mixes; // which of them mixes like this: FindPass
    ComPtr<ID3D12DescriptorHeap> m_descriptors;
    u32 m_views; // the next ones of the frame
    ComPtr<ID3D12Resource> m_params[CHW12::FRAMES];
    u32 m_params_frame; // Device.dwFrame that they were filled for

    CPictures m_pictures;

    xr_map<const dxRender_Visual*, u32> m_water_indices;
    xr_vector<SWater> m_waters;
    xr_vector<u8> m_water_corners;
    ComPtr<ID3D12Resource> m_water_buffer;

    xr_map<const dxRender_Visual*, SBatch> m_meshes;
    xr_vector<FVF::LIT> m_level_corners;
    ComPtr<ID3D12Resource> m_level_buffer;

    xr_vector<SBatch> m_batches; // of this frame
    xr_vector<FVF::LIT> m_corners;
    ComPtr<ID3D12Resource> m_corners_buffer[CHW12::FRAMES];
    xr_vector<vertRender> m_bent; // a model, while it is being added
};
