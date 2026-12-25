#pragma once

#include "HW12.h"
#include "Pictures.h"
#include "../xrRender/FVF.h"

class CTexture;

// What lies over the picture, drawn by HW12 straight into the screen: the menu, the indicators, the letters, the
// console, the loading screen. It is collected in the order that the game draws it in, until somebody needs the screen:
// the end of the frame, or a screenshot.
class CInterface
{
public:
    // SPRITES have four corners each, in the order of RCache.QuadIB.
    enum EKind
    {
        TRIANGLES,
        STRIP,
        LINES,
        LINE_STRIP,
        SPRITES
    };
    // Where it goes. The menu has two windows of its own, the second one bends the first: AddMenu.
    enum ETarget
    {
        SCREEN,
        MENU,
        BEND,
        TARGETS
    };

    CInterface();

    void Create();
    void Destroy();

    // Over all that was added before.
    void Add(Shader* shader, const FVF::TL* corners, u32 count, EKind kind);
    // Something of the world that the game draws over the finished picture, tracers: what stands before it hides it.
    void Add(Shader* shader, const Fmatrix& transform, const FVF::LIT* corners, u32 count, EKind kind);
    // The menu, with what is in its two windows, over the screen. All that comes after it goes there again.
    void AddMenu();
    // Of all that is added from now on.
    void SetTarget(ETarget target);
    void SetScissor(const Irect* rect); // NULL lets all of it through
    void Render();

    // What a shader of the interface draws, NULL if it draws only colours. It is loaded, so its size is known, and a film can be started.
    static CTexture* GetTexture(const Shader* shader);

private:
    template <class T>
    using ComPtr = CHW12::ComPtr<T>;

    enum
    {
        PASS_SET,
        PASS_OVER,
        PASS_ADD,
        PASS_ALPHA_ADD,
        PASS_MUL,
        PASS_MUL_2X,
        PASS_LINES,
        PASS_MENU,
        PASSES
    };
    // How it is drawn, as in interface.h.
    enum
    {
        LETTERS = 1,
        INVERTED = 2,
        FADED = 4,
        PLAIN = 8,
        FILM = 16,
        CLAMPED = 32,
        BENT = 64,
        DOUBLED = 128,
        FOURFOLD = 256,
        IN_WORLD = 512
    };
    enum
    {
        WINDOWS = 2,
        FILMS = 16,
        FILM_VIEWS = CHW12::FRAMES + 1,
        FIRST_DEPTH = WINDOWS + FILMS * FILM_VIEWS,
        FIRST_PICTURE = FIRST_DEPTH + CHW12::FRAMES,
        MAX_PICTURES = 1024
    }; // descriptors, in this order

    struct SDraw;
    struct SBatch
    {
        ETarget target;
        u32 pass;
        u32 base; // descriptor of the texture
        u32 mode;
        Irect scissor;
        u32 first; // corner
        u32 count;
    };
    // A film that plays in this texture.
    struct SFilm
    {
        ComPtr<ID3D12Resource> picture; // the last one
        u32 first; // of its descriptors, the frames that the GPU is busy with still look at the last ones
        u32 shown; // pictures so far
        u32 frame; // Device.dwFrame that it was drawn in
    };

    ID3D12Resource* GetTarget(ETarget target) const;
    bool FindLook(const Shader* shader, bool is_lines, SBatch& batch); // false if HW12 cannot draw it
    u32 GetFilm(CTexture& texture); // the picture to show now, u32(-1) if there is none yet
    bool CreateWindows();
    void AddCorners(const FVF::TL* corners, u32 count, EKind kind);
    void AddBatch(SBatch& batch, u32 first); // with the corners from there on
    void Draw(const SBatch& batch);

    ComPtr<ID3D12RootSignature> m_root;
    ComPtr<ID3D12PipelineState> m_passes[PASSES];
    ComPtr<ID3D12DescriptorHeap> m_descriptors;
    CPictures m_pictures;
    xr_map<const CTexture*, SFilm> m_films;
    ComPtr<ID3D12Resource> m_windows[WINDOWS]; // MENU and BEND

    ETarget m_target;
    Irect m_scissor;
    xr_vector<SBatch> m_batches;
    xr_vector<FVF::TL> m_corners; // triangles, and pairs of the lines
};
