#include "stdafx.h"
#include "PostProcess.h"

#include <DirectXTex.h>

// Two bells over each other, the wide one and a narrow one: 1 to 7 steps away from the middle, and the middle itself.
static void GetWeights(float radius, float sum, Fvector4& near_steps, Fvector4& far_steps)
{
	float				weights	[8]	= {};
	const float			radii	[2]	= { radius, radius / 3.f };
	for (u32 k = 0; k < 2; ++k) {
		float			bell	[8];
		float			total	= 0.f;
		for (u32 i = 0; i < 8; ++i) {
			bell[i]		= expf(-float(i * i) / (2.f * radii[k] * radii[k]));
			total		+= i ? 2.f * bell[i] : bell[i];
		}
		for (u32 i = 0; i < 8; ++i)
			weights[i]	+= sum * bell[i] / total;
	}
	near_steps.set		(weights[1], weights[2], weights[3], weights[4]);
	far_steps.set		(weights[5], weights[6], weights[7], weights[0]);
}

CPostProcess::CPostProcess()
{
	m_image_frame		= u32(-1);
	m_history_frame		= u32(-1);
	m_history_view.identity	();
	m_history_eye.set	(0.f, 0.f, 0.f);
}

void CPostProcess::Create()
{
	m_exposure_texture.create	(r2_RT_luminance_cur);
	CHECK_OR_EXIT		(CreatePasses() && CreateTargets() && LoadNoise(), "DirectX 12 could not prepare the end of the frame, see the log.");
	CreateViews			();
}

void CPostProcess::Destroy()
{
	if (m_root)
		HW12.WaitIdle	();
	if (m_exposure_texture)
		m_exposure_texture->surface_set	(NULL);
	m_exposure_texture.destroy	();
	*this				= CPostProcess();
}

void CPostProcess::Reset()
{
	HW12.WaitIdle		();
	CHECK_OR_EXIT		(CreateTargets(), "DirectX 12 could not prepare the end of the frame for this resolution, see the log.");
	m_depth.Reset		();
	m_motion.Reset		();
	m_position.Reset	();
	CreateViews			();
	m_history_frame		= u32(-1);
}

bool CPostProcess::CreatePasses()
{
	const struct {
		LPCSTR			name;
		LPCSTR			variant;
	}					passes[PASSES]	= { { "post_air" }, { "post_smooth" }, { "post_bright" }, { "post_blur" }, { "post_blur", "DOWN" }, { "post_adapt" }, { "post_adapt", "LAST" }, { "post_mix" } };
	for (u32 i = 0; i < PASSES; ++i)
		if (!HW12.CreatePass(passes[i].name, passes[i].variant, m_root, m_passes[i]))
			return		false;
	const D3D12_DESCRIPTOR_HEAP_DESC	heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS * 2, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
	CHECK_DX12			(HW12.pDevice->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
	return				true;
}

bool CPostProcess::CreateTargets()
{
	const u32			width		= HW.m_SceneWidth, height = HW.m_SceneHeight;
	const DXGI_FORMAT	color		= DXGI_FORMAT_R8G8B8A8_UNORM;		// of rt_Generic_1 and of the screen
	if (!HW12.CreateShared(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, 1, m_image11, m_image) ||
		!HW12.CreateShared(color, width, height, 1, m_bright11, m_bright) ||
		!HW12.CreateShared(color, width, height, 1, m_distortion11, m_distortion) ||
		!HW12.CreateShared(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, 1, m_position11, m_position_shared) ||	// of rt_Position
		!HW12.CreateShared(DXGI_FORMAT_R32_FLOAT, 1, 1, 1, m_exposure11, m_exposure) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, m_rough) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, Device.dwWidth, Device.dwHeight, m_history[0]) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, Device.dwWidth, Device.dwHeight, m_history[1]) ||
		!HW12.CreateTarget(DXGI_FORMAT_R32_FLOAT, width, height, m_history_distance[0]) ||
		!HW12.CreateTarget(DXGI_FORMAT_R32_FLOAT, width, height, m_history_distance[1]) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, BLOOM_size_X, BLOOM_size_Y, m_glow) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, BLOOM_size_X, BLOOM_size_Y, m_glow_between) ||
		!HW12.CreateTarget(DXGI_FORMAT_R32_FLOAT, 8, 8, m_luminance))
		return			false;

	m_finished			= HW12.GetScreen();

	// the eye begins somewhere in the middle
	const float			middle[4]	= { 0.5f, 0.5f, 0.5f, 0.5f };
	ComPtr<ID3D11RenderTargetView>	exposure;
	CHECK_DX12			(HW.pDevice->CreateRenderTargetView(m_exposure11.Get(), NULL, &exposure));
	HW.pContext->ClearRenderTargetView	(exposure.Get(), middle);
	m_exposure_texture->surface_set		(m_exposure11.Get());
	return				true;
}

// The grain of the old film that the game lays over the picture when the player is ill.
bool CPostProcess::LoadNoise()
{
	string_path			path;
	if (!FS.exist(path, "$game_textures$", "fx\\fx_noise2", ".dds")) {
		Msg				("! DX12: no texture fx\\fx_noise2");
		return			false;
	}
	DirectX::ScratchImage	file;
	IReader*			reader	= FS.r_open(path);
	const HRESULT		loaded	= DirectX::LoadFromDDSMemory((const u8*)reader->pointer(), reader->length(), DirectX::DDS_FLAGS_NONE, NULL, file);
	FS.r_close			(reader);
	CHECK_DX12			(loaded);

	HW12.BeginPass		();
	const bool			created	= HW12.CreateTexture(file.GetImages(), file.GetImageCount(), 1, HW12.GetTemporary(), m_noise);
	HW12.EndPass		();
	return				created;
}

// In the order of ROOT in post.h. What one frame gathers, the next one looks into.
void CPostProcess::CreateViews()
{
	D3D12_SHADER_RESOURCE_VIEW_DESC	nothing	= {};		// for what lies with the rays, before there is a level
	nothing.Format		= DXGI_FORMAT_R32_FLOAT;
	nothing.ViewDimension	= D3D12_SRV_DIMENSION_TEXTURE2D;
	nothing.Shader4ComponentMapping	= D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	nothing.Texture2D.MipLevels	= 1;
	const u32			step		= HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
	for (u32 set = 0; set < 2; ++set) {
		ID3D12Resource*	now			= m_history[set].Get();
		ID3D12Resource*	before		= m_history[1 - set].Get();
		ID3D12Resource*	read	[READ]		= { now, m_bright.Get(), m_distortion.Get(), m_position.Get(), m_noise.Get(), m_glow.Get(), m_glow_between.Get(), m_luminance.Get(),
												m_rough.Get(), m_depth.Get(), before, m_history_distance[1 - set].Get(), RImplementation.Rays.GetAir(set), m_image.Get(), m_motion.Get() };
		ID3D12Resource*	written	[WRITTEN]	= { m_glow.Get(), m_glow_between.Get(), m_luminance.Get(), m_exposure.Get(), m_finished.Get(), now, m_history_distance[set].Get(), m_rough.Get() };
		for (u32 i = 0; i < READ; ++i, descriptor.ptr += step)
			HW12.pDevice->CreateShaderResourceView	(read[i], read[i] ? NULL : &nothing, descriptor);
		for (u32 i = 0; i < WRITTEN; ++i, descriptor.ptr += step)
			HW12.pDevice->CreateUnorderedAccessView	(written[i], NULL, NULL, descriptor);
	}
}

CPostProcess::CJitter::CJitter()
{
	RImplementation.m_jitter	= RImplementation.Post.GetJitter();
	RImplementation.rmNormal	();
}

CPostProcess::CJitter::~CJitter()
{
	RImplementation.m_jitter.set	(0.f, 0.f);
	RImplementation.rmNormal	();
}

bool CPostProcess::IsSmoothEnabled() const
{
	return				!!ps_r2_ls_flags_ext.test(R2FLAGEXT_AA);
}

// Halton's points: any few of them one after another lie evenly over the pixel. Never as far as half of it, there the next one begins.
float CPostProcess::GetMipBias() const
{
	// between the pixels there is room for more
	return				ps_r2_tf_Mipbias - (IsSmoothEnabled() ? .5f : 0.f) + log2f(float(HW.m_SceneHeight) / float(Device.dwHeight));
}

Fvector2 CPostProcess::GetJitter() const
{
	Fvector2			jitter	= { 0.f, 0.f };
	if (IsSmoothEnabled())
		for (u32 axis = 0; axis < 2; ++axis) {
			const u32	base	= 2 + axis;
			float		share	= 1.f;
			float		point	= 0.f;
			for (u32 i = Device.dwFrame % 16 + 1; i; i /= base) {
				share	/= float(base);
				point	+= share * float(i % base);
			}
			(axis ? jitter.y : jitter.x)	= point - 0.5f;
		}
	return				jitter;
}

Fmatrix CPostProcess::GetJittered(const Fmatrix& project) const
{
	const Fvector2		jitter	= GetJitter();
	Fmatrix				shift, result;
	shift.translate		(2.f * jitter.x / HW.m_SceneWidth, -2.f * jitter.y / HW.m_SceneHeight, 0.f);
	result.mul			(shift, project);
	return				result;
}

Fmatrix CPostProcess::GetUnproject() const
{
	Fmatrix				view		= Device.mView, project, result;
	view.c.set			(0.f, 0.f, 0.f);
	project.mul			(Device.mProject, view);
	project				= GetJittered(project);
	DirectX::XMStoreFloat4x4	((DirectX::XMFLOAT4X4*)&result, DirectX::XMMatrixInverse(NULL, DirectX::XMLoadFloat4x4((const DirectX::XMFLOAT4X4*)&project)));
	return				result;
}

void CPostProcess::LeaveImage()
{
	HW.pContext->CopyResource	(RImplementation.Target->rt_Generic_0->pSurface, m_image11.Get());
	HW.pContext->CopyResource	(RImplementation.Target->rt_Generic_1->pSurface, m_bright11.Get());
	m_image_frame		= u32(-1);
}

// CBackend::ApplyRTandZB
void LeaveImage(const ID3DRenderTargetView* target)
{
	if (RImplementation.Post.HasImage() && target == RImplementation.Target->rt_Generic_0->pRT)
		RImplementation.Post.LeaveImage	();
}

void CPostProcess::CopyBright(ID3D11Texture2D* bright)
{
	if (!HasImage())
		HW.pContext->CopyResource	(m_bright11.Get(), bright);
}

void CPostProcess::Render(SParams& params, ID3D11Texture2D* image, ID3D11Texture2D* distortion, ID3D11Texture2D* position)
{
	PIX_EVENT			(POST_PROCESS);
	params.size.set		(float(HW.m_SceneWidth), float(HW.m_SceneHeight));
	params.window.set	(float(Device.dwWidth), float(Device.dwHeight));
	const bool			has_distortion	= distortion || (RImplementation.o.distortion_enabled && RImplementation.Forward.HasDistortion());
	params.has_distortion	= has_distortion ? 1.f : 0.f;
	GetWeights			(ps_r2_ls_bloom_kernel_g, ps_r2_ls_bloom_kernel_scale, params.weights[0], params.weights[1]);
	GetWeights			(ps_r2_ls_bloom_kernel_g * params.size.y / params.size.x, ps_r2_ls_bloom_kernel_scale, params.weights[2], params.weights[3]);

	// these two move when the size of the frame changes
	ID3D12Resource*		depth		= RImplementation.Rays.GetDepth();
	ID3D12Resource*		motion		= RImplementation.Deferred.GetMotion();
	ID3D12Resource*		drawn		= RImplementation.Deferred.IsComplete() ? RImplementation.Deferred.GetPosition() : m_position_shared.Get();
	if (m_depth.Get() != depth || m_motion.Get() != motion || m_position.Get() != drawn) {
		HW12.WaitIdle	();
		m_depth			= depth;
		m_motion		= motion;
		m_position		= drawn;
		CreateViews		();
	}
	const bool			smooth		= IsSmoothEnabled() && depth;
	const u32			set			= Device.dwFrame % 2;
	params.unproject	= GetUnproject();
	params.previous		= m_history_view;
	params.eye_previous	= m_history_eye;
	params.eye			= Device.vCameraPosition;
	params.is_fresh		= m_history_frame + 1 != Device.dwFrame;
	params.jitter		= GetJitter();
	params.is_smooth	= smooth;
	params.has_air		= RImplementation.Rays.HasAir();
	params.has_motion	= RImplementation.Deferred.HasMotion();
	params.sharpness	= smooth ? .5f : 0.f;
	m_history_view		= Device.mFullTransform;
	m_history_eye		= Device.vCameraPosition;
	m_history_frame		= Device.dwFrame;

	if (!HasImage())
		HW.pContext->CopyResource	(m_image11.Get(), image);
	if (m_position == m_position_shared)
		HW.pContext->CopyResource	(m_position11.Get(), position);
	if (distortion)
		HW.pContext->CopyResource	(m_distortion11.Get(), distortion);

	HW12.BeginPass		();
	HW12.WaitContext	();
	ComPtr<ID3D12Resource>&	constants	= m_params[HW12.GetFrame()];
	if (!HW12.FillUpload(&params, sizeof(params), HW12.GetTemporary(), constants)) {
		HW12.EndPass	();
		return;
	}
	if (has_distortion && !distortion) {
		const float		even	[4]	= { 127 / 255.f, 127 / 255.f, 0.f, 127 / 255.f };	// as CRenderTarget::phase_combine clears it
		const D3D12_RESOURCE_BARRIER	begin	= CHW12::GetTransition(m_distortion.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_RENDER_TARGET);
		const D3D12_RESOURCE_BARRIER	end		= CHW12::GetTransition(m_distortion.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON);
		HW12.pList->ResourceBarrier	(1, &begin);
		HW12.SetTarget	(m_distortion.Get());
		HW12.ClearTarget	(0, even);
		HW12.pList->ResourceBarrier	(1, &end);
	}
	RImplementation.Forward.Render	(m_image.Get(), has_distortion ? m_distortion.Get() : NULL, m_position.Get(), depth);

	const D3D12_RESOURCE_STATES	idle	= D3D12_RESOURCE_STATE_COMMON;
	const D3D12_RESOURCE_STATES	read	= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	const D3D12_RESOURCE_STATES	write	= D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	ID3D12Resource*		smoothed	= m_history[set].Get();
	ID3D12Resource*		distance	= m_history_distance[set].Get();
	ID3D12Resource*		glow		= m_glow.Get();
	ID3D12Resource*		between		= m_glow_between.Get();
	const D3D12_RESOURCE_BARRIER	before[7]	= {
		CHW12::GetTransition(m_image.Get(), idle, read), CHW12::GetTransition(m_bright.Get(), idle, read), CHW12::GetTransition(m_distortion.Get(), idle, read),
		CHW12::GetTransition(m_position.Get(), idle, read), CHW12::GetTransition(m_exposure.Get(), idle, write), CHW12::GetTransition(m_finished.Get(), idle, write),
		depth ? CHW12::GetTransition(depth, idle, read) : D3D12_RESOURCE_BARRIER(),
	};
	const D3D12_RESOURCE_BARRIER	after[7]	= {
		CHW12::GetTransition(m_image.Get(), read, idle), CHW12::GetTransition(m_bright.Get(), read, idle), CHW12::GetTransition(m_distortion.Get(), read, idle),
		CHW12::GetTransition(m_position.Get(), read, idle), CHW12::GetTransition(m_exposure.Get(), write, idle), CHW12::GetTransition(m_finished.Get(), write, idle),
		depth ? CHW12::GetTransition(depth, read, idle) : D3D12_RESOURCE_BARRIER(),
	};
	const struct {
		u32						pass;
		u32						width;
		u32						height;
		u32						count;
		D3D12_RESOURCE_BARRIER	barriers[3];
	}					steps[PASSES]	= {
		{ PASS_AIR,			HW.m_SceneWidth, HW.m_SceneHeight,	2, { CHW12::GetTransition(m_rough.Get(), read, write), CHW12::GetTransition(distance, read, write) } },
		{ PASS_SMOOTH,		Device.dwWidth, Device.dwHeight,	3, { CHW12::GetTransition(m_rough.Get(), write, read), CHW12::GetTransition(smoothed, read, write), CHW12::GetTransition(distance, write, read) } },
		{ PASS_BRIGHT,		BLOOM_size_X, BLOOM_size_Y,	2, { CHW12::GetTransition(glow, read, write), CHW12::GetTransition(smoothed, write, read) } },
		{ PASS_ADAPT,		8, 8,						2, { CHW12::GetTransition(glow, write, read), CHW12::GetTransition(m_luminance.Get(), read, write) } },
		{ PASS_ADAPT_LAST,	1, 1,						1, { CHW12::GetTransition(m_luminance.Get(), write, read) } },
		{ PASS_BLUR,		BLOOM_size_X, BLOOM_size_Y,	1, { CHW12::GetTransition(between, read, write) } },
		{ PASS_BLUR_DOWN,	BLOOM_size_X, BLOOM_size_Y,	2, { CHW12::GetTransition(between, write, read), CHW12::GetTransition(glow, read, write) } },
		{ PASS_MIX,			Device.dwWidth, Device.dwHeight,	1, { CHW12::GetTransition(glow, write, read) } },
	};
	HW12.BeginTime		(CHW12::TIME_POST);
	ID3D12DescriptorHeap*	heap	= m_descriptors.Get();
	HW12.pList->SetDescriptorHeaps		(1, &heap);
	HW12.pList->SetComputeRootSignature	(m_root.Get());
	HW12.pList->SetComputeRootConstantBufferView	(0, constants->GetGPUVirtualAddress());
	D3D12_GPU_DESCRIPTOR_HANDLE	views	= m_descriptors->GetGPUDescriptorHandleForHeapStart();
	views.ptr			+= set * VIEWS * HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	HW12.pList->SetComputeRootDescriptorTable	(1, views);
	HW12.pList->ResourceBarrier			(depth ? 7 : 6, before);
	for (u32 i = 0; i < PASSES; ++i) {
		HW12.pList->ResourceBarrier		(steps[i].count, steps[i].barriers);
		HW12.pList->SetPipelineState	(m_passes[steps[i].pass].Get());
		HW12.pList->Dispatch			((steps[i].width + 7) / 8, (steps[i].height + 7) / 8, 1);
	}
	HW12.pList->ResourceBarrier			(depth ? 7 : 6, after);
	HW12.EndTime		();
	HW12.EndPass		();
}
