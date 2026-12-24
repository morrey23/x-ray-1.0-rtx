#include "stdafx.h"
#include "PostProcess.h"

#include <DirectXTex.h>

// built from the .hlsl files beside this one
#include "post_bright.h"
#include "post_blur.h"
#include "post_blur_down.h"
#include "post_adapt.h"
#include "post_adapt_last.h"
#include "post_mix.h"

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

bool CPostProcess::CreatePasses()
{
	CHECK_DX12			(HW12.pDevice->CreateRootSignature(0, g_post_mix, sizeof(g_post_mix), IID_PPV_ARGS(&m_root)));
	const D3D12_SHADER_BYTECODE	shaders[PASSES] = {
		{ g_post_bright,		sizeof(g_post_bright) },
		{ g_post_blur,			sizeof(g_post_blur) },
		{ g_post_blur_down,		sizeof(g_post_blur_down) },
		{ g_post_adapt,			sizeof(g_post_adapt) },
		{ g_post_adapt_last,	sizeof(g_post_adapt_last) },
		{ g_post_mix,			sizeof(g_post_mix) },
	};
	for (u32 i = 0; i < PASSES; ++i) {
		D3D12_COMPUTE_PIPELINE_STATE_DESC	pipeline = {};
		pipeline.pRootSignature	= m_root.Get();
		pipeline.CS		= shaders[i];
		CHECK_DX12		(HW12.pDevice->CreateComputePipelineState(&pipeline, IID_PPV_ARGS(&m_passes[i])));
	}
	const D3D12_DESCRIPTOR_HEAP_DESC	heap = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, READ + WRITTEN, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
	CHECK_DX12			(HW12.pDevice->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&m_descriptors)));
	return				true;
}

bool CPostProcess::CreateTargets()
{
	const u32			width		= Device.dwWidth, height = Device.dwHeight;
	const DXGI_FORMAT	color		= DXGI_FORMAT_R8G8B8A8_UNORM;		// of rt_Generic_0 and 1, and of the screen
	if (!HW12.CreateShared(color, width, height, 1, m_image11, m_image) ||
		!HW12.CreateShared(color, width, height, 1, m_bright11, m_bright) ||
		!HW12.CreateShared(color, width, height, 1, m_distortion11, m_distortion) ||
		!HW12.CreateShared(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, 1, m_position11, m_position) ||	// of rt_Position
		!HW12.CreateShared(DXGI_FORMAT_R32_FLOAT, 1, 1, 1, m_exposure11, m_exposure) ||
		!HW12.CreateShared(color, width, height, 1, m_finished11, m_finished) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, BLOOM_size_X, BLOOM_size_Y, m_glow) ||
		!HW12.CreateTarget(DXGI_FORMAT_R16G16B16A16_FLOAT, BLOOM_size_X, BLOOM_size_Y, m_glow_between) ||
		!HW12.CreateTarget(DXGI_FORMAT_R32_FLOAT, 8, 8, m_luminance))
		return			false;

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

// In the order of ROOT in post.hlsli.
void CPostProcess::CreateViews()
{
	ID3D12Resource*		read	[READ]		= { m_image.Get(), m_bright.Get(), m_distortion.Get(), m_position.Get(), m_noise.Get(), m_glow.Get(), m_glow_between.Get(), m_luminance.Get() };
	ID3D12Resource*		written	[WRITTEN]	= { m_glow.Get(), m_glow_between.Get(), m_luminance.Get(), m_exposure.Get(), m_finished.Get() };
	const u32			step		= HW12.pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	D3D12_CPU_DESCRIPTOR_HANDLE	descriptor	= m_descriptors->GetCPUDescriptorHandleForHeapStart();
	for (u32 i = 0; i < READ; ++i, descriptor.ptr += step)
		HW12.pDevice->CreateShaderResourceView	(read[i], NULL, descriptor);
	for (u32 i = 0; i < WRITTEN; ++i, descriptor.ptr += step)
		HW12.pDevice->CreateUnorderedAccessView	(written[i], NULL, NULL, descriptor);
}

void CPostProcess::CopyBright(ID3D11Texture2D* bright)
{
	HW.pContext->CopyResource	(m_bright11.Get(), bright);
}

void CPostProcess::Render(SParams& params, ID3D11Texture2D* image, ID3D11Texture2D* distortion, ID3D11Texture2D* position, ID3D11Texture2D* screen)
{
	PIX_EVENT			(POST_PROCESS);
	params.size.set		(float(Device.dwWidth), float(Device.dwHeight));
	params.has_distortion	= distortion ? 1.f : 0.f;
	GetWeights			(ps_r2_ls_bloom_kernel_g, ps_r2_ls_bloom_kernel_scale, params.weights[0], params.weights[1]);
	GetWeights			(ps_r2_ls_bloom_kernel_g * params.size.y / params.size.x, ps_r2_ls_bloom_kernel_scale, params.weights[2], params.weights[3]);

	HW.pContext->CopyResource		(m_image11.Get(), image);
	HW.pContext->CopyResource		(m_position11.Get(), position);
	if (distortion)
		HW.pContext->CopyResource	(m_distortion11.Get(), distortion);

	HW12.BeginPass		();
	HW12.WaitContext	();
	ComPtr<ID3D12Resource>&	constants	= m_params[HW12.GetFrame()];
	if (!HW12.FillUpload(&params, sizeof(params), HW12.GetTemporary(), constants)) {
		HW12.EndPass	();
		return;
	}

	const D3D12_RESOURCE_STATES	idle	= D3D12_RESOURCE_STATE_COMMON;
	const D3D12_RESOURCE_STATES	read	= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
	const D3D12_RESOURCE_STATES	write	= D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	ID3D12Resource*		glow		= m_glow.Get();
	ID3D12Resource*		between		= m_glow_between.Get();
	const D3D12_RESOURCE_BARRIER	before[6]	= {
		CHW12::GetTransition(m_image.Get(), idle, read), CHW12::GetTransition(m_bright.Get(), idle, read), CHW12::GetTransition(m_distortion.Get(), idle, read),
		CHW12::GetTransition(m_position.Get(), idle, read), CHW12::GetTransition(m_exposure.Get(), idle, write), CHW12::GetTransition(m_finished.Get(), idle, write),
	};
	const D3D12_RESOURCE_BARRIER	after[6]	= {
		CHW12::GetTransition(m_image.Get(), read, idle), CHW12::GetTransition(m_bright.Get(), read, idle), CHW12::GetTransition(m_distortion.Get(), read, idle),
		CHW12::GetTransition(m_position.Get(), read, idle), CHW12::GetTransition(m_exposure.Get(), write, idle), CHW12::GetTransition(m_finished.Get(), write, idle),
	};
	const struct {
		u32						pass;
		u32						width;
		u32						height;
		u32						count;
		D3D12_RESOURCE_BARRIER	barriers[2];
	}					steps[PASSES]	= {
		{ PASS_BRIGHT,		BLOOM_size_X, BLOOM_size_Y,	1, { CHW12::GetTransition(glow, read, write) } },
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
	HW12.pList->SetComputeRootDescriptorTable	(1, m_descriptors->GetGPUDescriptorHandleForHeapStart());
	HW12.pList->ResourceBarrier			(6, before);
	for (u32 i = 0; i < PASSES; ++i) {
		HW12.pList->ResourceBarrier		(steps[i].count, steps[i].barriers);
		HW12.pList->SetPipelineState	(m_passes[steps[i].pass].Get());
		HW12.pList->Dispatch			((steps[i].width + 7) / 8, (steps[i].height + 7) / 8, 1);
	}
	HW12.pList->ResourceBarrier			(6, after);
	HW12.EndTime		();
	HW12.EndPass		();

	HW.pContext->CopyResource			(screen, m_finished11.Get());
}
