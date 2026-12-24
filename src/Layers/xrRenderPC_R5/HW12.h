#pragma once

#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <dxcapi.h>
#include <wrl/client.h>

namespace DirectX { struct Image; }

// Logs what failed and leaves the calling function with false.
#define CHECK_DX12(expression)																\
	do {																					\
		const HRESULT	result	= (expression);												\
		if (FAILED(result)) {																\
			Msg			("! DX12: 0x%08x at %s(%d): %s", result, __FUNCTION__, __LINE__, #expression);	\
			return		false;																\
		}																					\
	} while (0)

// A DX12 device beside HW, on the same GPU: the renderer moves to it part by part. What the two hand to each other lies in
// textures that both of them see, and a shared fence keeps them in order.
class CHW12
{
public:
	template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;
	typedef xr_vector<ComPtr<ID3D12Resource> >	resources;

	enum					{ FRAMES = 3 };		// that the GPU may be busy with
	enum ETime				{ TIME_DEFERRED, TIME_SCENE, TIME_SUN, TIME_LIGHTS, TIME_BOUNCE, TIME_MIRROR, TIME_AIR, TIME_SMOKE, TIME_COMBINE, TIME_FORWARD, TIME_POST, TIMES };

							CHW12				();

	// False if this GPU cannot trace rays from compute shaders.
	bool					CreateDevice		();
	void					DestroyDevice		();

	// The way to the window. If that is larger than the picture, the system stretches it: a full screen is a window without a frame.
	bool					CreateSwapChain		(const DXGI_SWAP_CHAIN_DESC& description);
	bool					ResizeSwapChain		(u32 width, u32 height);
	IDXGISwapChain*			GetSwapChain		() const	{ return m_swap_chain.Get(); }
	// The picture that both devices draw, in the place of the buffer of the window.
	bool					CreateScreen		(u32 width, u32 height);
	ID3D11Texture2D*		GetScreen11			() const	{ return m_screen11.Get(); }
	ID3D12Resource*			GetScreen			() const	{ return m_screen.Get(); }		// common between the passes
	// Shows it when both devices are done with it.
	void					Present				();

	// Opens pList; the first pass in a frame waits until the GPU is done with the oldest one.
	void					BeginPass			();
	// The pass starts after all that DX11 was told up to now.
	void					WaitContext			();
	// Sends the list off; DX11 goes on when it is done.
	void					EndPass				();
	void					WaitIdle			();

	// As D3DCompile, for the models from 6.0 on that it does not know: by dxcompiler.dll.
	HRESULT					CompileShader		(ID3DBlob* text, LPCSTR entry, LPCSTR target, ID3DBlob** code, ID3DBlob** errors);
	// A pass by the compute shader name.cs of gamedata\shaders\r5; if it comes in variants, the word tells which. The root signature
	// is taken from it unless there is one already.
	bool					CreatePass			(LPCSTR name, LPCSTR variant, ComPtr<ID3D12RootSignature>& root, ComPtr<ID3D12PipelineState>& pass);
	// One that draws triangles into a picture of this format, by name.vs and name.ps. The first of them fetches the corners itself, and
	// there is no depth buffer: the second one has to compare. With the format of one, what is nearer in it hides them, and it stays as it is.
	bool					CreatePass			(LPCSTR name, LPCSTR variant, const D3D12_RENDER_TARGET_BLEND_DESC& blend, DXGI_FORMAT format, ComPtr<ID3D12RootSignature>& root, ComPtr<ID3D12PipelineState>& pass, DXGI_FORMAT depth = DXGI_FORMAT_UNKNOWN, D3D12_CULL_MODE cull = D3D12_CULL_MODE_NONE,
												D3D12_PRIMITIVE_TOPOLOGY_TYPE topology = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
	// The same into some pictures at once, with a depth buffer: only what is nearest stays, and of the triangles those that face the eye.
	bool					CreatePass			(LPCSTR name, LPCSTR variant, const DXGI_FORMAT* formats, u32 count, ComPtr<ID3D12RootSignature>& root, ComPtr<ID3D12PipelineState>& pass, D3D12_CULL_MODE cull = D3D12_CULL_MODE_BACK);
	// The triangles go there from now on, all over it. It has to be in the state of a target.
	void					SetTarget			(ID3D12Resource* target);
	void					SetTarget			(ID3D12Resource* const* targets, u32 count, ID3D12Resource* depth);
	void					ClearTarget			();		// the last one, to 0
	void					ClearTarget			(u32 number, const float (&color)[4]);		// one of the last ones
	void					ClearDepth			();

	// Which of FRAMES this one is, and what has to live until the GPU is done with it.
	u32						GetFrame			() const	{ return m_frame % FRAMES; }
	resources&				GetTemporary		()			{ return m_frames[GetFrame()].temporary; }

	bool					CreateBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, ComPtr<ID3D12Resource>& buffer);
	bool					CreateUpload		(const void* data, u64 size, ComPtr<ID3D12Resource>& buffer);
	// The data in the memory of the GPU, for the shaders and the structures, once the list is executed.
	bool					CreateCopy			(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	// The images are the levels of one texture, or with layers, its layers. They may lie in a file, nothing of them is kept.
	bool					CreateTexture		(const DirectX::Image* images, u32 count, u32 layers, resources& temporary, ComPtr<ID3D12Resource>& texture);
	// One that only DX12 sees, for its shaders to write and for triangles, or a depth buffer.
	bool					CreateTarget		(DXGI_FORMAT format, u32 width, u32 height, ComPtr<ID3D12Resource>& texture, const float* color = NULL);	// that ClearTarget will give it, NULL is 0
	// One that both devices see. Between the passes DX12 has to leave it in the common state.
	bool					CreateShared		(DXGI_FORMAT format, u32 width, u32 height, u32 layers, ComPtr<ID3D11Texture2D>& texture11, ComPtr<ID3D12Resource>& texture);
	// Keeps the buffer if it is big enough. The old one stays among the temporary: the GPU may still be reading it.
	bool					ReserveBuffer		(u64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, resources& temporary, ComPtr<ID3D12Resource>& buffer);
	// As CreateUpload, but into the buffer of an earlier frame that the GPU is done with.
	bool					FillUpload			(const void* data, u64 size, resources& temporary, ComPtr<ID3D12Resource>& buffer);

	// Milliseconds of the GPU for every frame, averaged over the last ones.
	void					BeginTime			(ETime of);
	void					EndTime				();
	float					GetTime				(ETime of) const	{ return m_time[of]; }

	static D3D12_RENDER_TARGET_BLEND_DESC	GetBlend	(D3D12_BLEND from, D3D12_BLEND to);		// of the colour, alpha stays
	static D3D12_RESOURCE_BARRIER	GetTransition	(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

	ComPtr<ID3D12Device5>				pDevice;		// empty if there is none
	ComPtr<ID3D12GraphicsCommandList4>	pList;

private:
	enum					{ MAX_SPANS = 12, MAX_TARGETS = 4 };	// of time measured in a frame; of pictures drawn into at once

	struct SFrame
	{
		ComPtr<ID3D12CommandAllocator>	allocator;
		resources				temporary;
		u64						used;			// fence value after which it is free again
		ETime					spans	[MAX_SPANS];	// what was measured
		u32						span_count;
	};

	bool					LoadShader			(LPCSTR name, LPCSTR extension, LPCSTR variant, ComPtr<ID3DBlob>& code);
	bool					DoCreatePass		(LPCSTR name, LPCSTR variant, D3D12_GRAPHICS_PIPELINE_STATE_DESC& pipeline, ComPtr<ID3D12RootSignature>& root, ComPtr<ID3D12PipelineState>& pass);
	void					ReadTime			();

	ComPtr<ID3D12CommandQueue>			m_queue;
	ComPtr<IDXGISwapChain3>				m_swap_chain;
	ComPtr<ID3D11Texture2D>				m_screen11;
	ComPtr<ID3D12Resource>				m_screen;
	ComPtr<IDxcCompiler3>				m_compiler;		// only if something had to be compiled
	SFrame								m_frames		[FRAMES];
	u32									m_frame;
	u32									m_opened;		// Device.dwFrame that m_frame belongs to
	ComPtr<ID3D12Fence>					m_fence;
	ComPtr<ID3D11Fence>					m_fence11;
	u64									m_fence_value;
	ComPtr<ID3D11DeviceContext4>		m_context11;
	ComPtr<ID3D12DescriptorHeap>		m_target;		// what SetTarget needs for a moment
	ComPtr<ID3D12DescriptorHeap>		m_target_depth;
	ComPtr<ID3D12QueryHeap>				m_times;
	ComPtr<ID3D12Resource>				m_times_read;
	float								m_time			[TIMES];
};

extern CHW12				HW12;
