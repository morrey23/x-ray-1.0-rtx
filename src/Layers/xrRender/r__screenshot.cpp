#include "stdafx.h"
//#include "../../xrEngine/xr_effgamma.h"
#include "xr_effgamma.h"
#include "dxRenderDeviceRender.h"
#include "../xrRender/tga.h"
#include "../../xrEngine/xrImage_Resampler.h"

#include <DirectXTex.h>
#include <wincodec.h>

#define	GAMESAVE_SIZE	128

#define SM_FOR_SEND_WIDTH 640
#define SM_FOR_SEND_HEIGHT 480

void CRender::ScreenshotImpl	(ScreenshotMode mode, LPCSTR name, CMemoryWriter* memory_writer)
{
	DirectX::ScratchImage	image;
#ifdef USE_DXR
	Interface.Render	();		// it has to be in the picture as well
	if (!HW12.CaptureTexture(HW12.GetScreen(), image))
		return;
#else
	ID3DResource		*pSrcTexture;
	HW.pBaseRT->GetResource(&pSrcTexture);

	VERIFY(pSrcTexture);

	const HRESULT	captured	= DirectX::CaptureTexture(HW.pDevice, HW.pContext, pSrcTexture, image);
	_RELEASE(pSrcTexture);
	if (FAILED(captured))
	{
		Msg("! Failed to make a screenshot: 0x%08x", captured);
		return;
	}
#endif

	// Save
	switch (mode)
	{
		case IRender_interface::SM_FOR_GAMESAVE:
		case IRender_interface::SM_FOR_MPSENDING:
			{
				const bool				save	= (mode == IRender_interface::SM_FOR_GAMESAVE);
				DirectX::ScratchImage	resized, compressed;
				DirectX::Blob			saved;

				HRESULT hr	= DirectX::Resize(*image.GetImage(0,0,0),
					save ? GAMESAVE_SIZE : SM_FOR_SEND_WIDTH, save ? GAMESAVE_SIZE : SM_FOR_SEND_HEIGHT,
					DirectX::TEX_FILTER_BOX, resized);
				if (SUCCEEDED(hr))
					hr		= DirectX::Compress(*resized.GetImage(0,0,0), DXGI_FORMAT_BC1_UNORM, DirectX::TEX_COMPRESS_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, compressed);
				if (SUCCEEDED(hr))	// the menu reads these files back as plain DX9 DDS
					hr		= DirectX::SaveToDDSMemory(*compressed.GetImage(0,0,0), DirectX::DDS_FLAGS_FORCE_DX9_LEGACY, saved);
				if (FAILED(hr))
				{
					Msg		("! Failed to save a screenshot: 0x%08x", hr);
					break;
				}

				// save (logical & physical)
				if (memory_writer)
					memory_writer->w		(saved.GetBufferPointer(),(u32)saved.GetBufferSize());
				else if (IWriter* fs = FS.w_open(name))
				{
					fs->w					(saved.GetBufferPointer(),(u32)saved.GetBufferSize());
					FS.w_close				(fs);
				}
			}
			break;
		case IRender_interface::SM_NORMAL:
			{
				string64			t_stemp;
				string_path			buf;
				DirectX::Blob		saved;
				sprintf_s			(buf,sizeof(buf),"ss_%s_%s_(%s).jpg",Core.UserName,timestamp(t_stemp),(g_pGameLevel)?g_pGameLevel->name().c_str():"mainmenu");
				if (SUCCEEDED(DirectX::SaveToWICMemory(*image.GetImage(0,0,0), DirectX::WIC_FLAGS_NONE, GUID_ContainerFormatJpeg, saved)))
				{
					if (memory_writer)
					{
						memory_writer->w	(saved.GetBufferPointer(),(u32)saved.GetBufferSize());
						break;
					}
					IWriter*		fs	= FS.w_open	("$screenshots$",buf); R_ASSERT(fs);
					fs->w				(saved.GetBufferPointer(),(u32)saved.GetBufferSize());
					FS.w_close			(fs);
				}

				if (strstr(Core.Params,"-ss_tga"))
				{ // hq
					sprintf_s			(buf,sizeof(buf),"ssq_%s_%s_(%s).tga",Core.UserName,timestamp(t_stemp),(g_pGameLevel)?g_pGameLevel->name().c_str():"mainmenu");
					if (SUCCEEDED(DirectX::SaveToTGAMemory(*image.GetImage(0,0,0), DirectX::TGA_FLAGS_NONE, saved)))
					{
						IWriter*		fs	= FS.w_open	("$screenshots$",buf); R_ASSERT(fs);
						fs->w				(saved.GetBufferPointer(),(u32)saved.GetBufferSize());
						FS.w_close			(fs);
					}
				}
			}
			break;
		case IRender_interface::SM_FOR_LEVELMAP:
		case IRender_interface::SM_FOR_CUBEMAP:
			{
				VERIFY(!"CRender::Screenshot. This screenshot type is not supported for DX10.");
				/*
				string64			t_stemp;
				string_path			buf;
				VERIFY				(name);
				strconcat			(sizeof(buf),buf,"ss_",Core.UserName,"_",timestamp(t_stemp),"_#",name);
				strcat_s				(buf,".tga");
				IWriter*		fs	= FS.w_open	("$screenshots$",buf); R_ASSERT(fs);
				TGAdesc				p;
				p.format			= IMG_24B;

				//	TODO: DX10: This is totally incorrect but mimics 
				//	original behaviour. Fix later.
				hr					= pFB->LockRect(&D,0,D3DLOCK_NOSYSLOCK);
				if(hr!=D3D_OK)		return;
				hr					= pFB->UnlockRect();
				if(hr!=D3D_OK)		goto _end_;

				// save
				u32* data			= (u32*)xr_malloc(Device.dwHeight*Device.dwHeight*4);
				imf_Process			(data,Device.dwHeight,Device.dwHeight,(u32*)D.pBits,Device.dwWidth,Device.dwHeight,imf_lanczos3);
				p.scanlenght		= Device.dwHeight*4;
				p.width				= Device.dwHeight;
				p.height			= Device.dwHeight;
				p.data				= data;
				p.maketga			(*fs);
				xr_free				(data);

				FS.w_close			(fs);
				*/
			}
			break;
	}
}


void CRender::Screenshot(ScreenshotMode mode, LPCSTR name)
{
	ScreenshotImpl(mode, name, NULL);
}

void CRender::Screenshot(ScreenshotMode mode, CMemoryWriter& memory_writer)
{
	if (mode != SM_FOR_MPSENDING && mode != SM_NORMAL)
	{
		Log("~ Not implemented screenshot mode...");
		return;
	} 
	ScreenshotImpl(mode, NULL, &memory_writer);
}

#ifndef USE_DXR		// its textures have no names
// Any texture of the renderer by its name, for example $user$accum: what is in it goes to the log, the picture to $screenshots$.
// Of a texture with layers one is taken, the first or the given: $user$ray_lights:2.
void ScreenshotTarget(LPCSTR args)
{
	string256			name;
	strcpy_s			(name, args);
	u32					layer	= 0;
	if (char* colon = strrchr(name,':'))
	{
		*colon			= 0;
		layer			= atoi(colon+1);
	}
	ref_texture			texture;
	texture.create		(name);
	ID3DBaseTexture*	surface	= texture->surface_get();
	if (!surface)
	{
		Msg				("! %s: no such texture or it is empty", name);
		return;
	}

	DirectX::ScratchImage	captured, image, shown;
	HRESULT hr			= DirectX::CaptureTexture(HW.pDevice, HW.pContext, surface, captured);
	_RELEASE			(surface);
	if (SUCCEEDED(hr) && layer >= captured.GetMetadata().arraySize)
		hr				= E_INVALIDARG;
	if (SUCCEEDED(hr) && DirectX::IsCompressed(captured.GetMetadata().format))		// a texture of the game
	{
		DirectX::ScratchImage	plain;
		hr				= DirectX::Decompress(captured.GetImages(), captured.GetImageCount(), captured.GetMetadata(), DXGI_FORMAT_UNKNOWN, plain);
		captured		= std::move(plain);
	}
	if (SUCCEEDED(hr))
		hr				= captured.GetMetadata().format == DXGI_FORMAT_R32G32B32A32_FLOAT
			? image.InitializeFromImage(*captured.GetImage(0,layer,0))
			: DirectX::Convert(*captured.GetImage(0,layer,0), DXGI_FORMAT_R32G32B32A32_FLOAT, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, image);
	if (FAILED(hr))
	{
		Msg				("! %s: cannot be read, 0x%08x, format %d", name, hr, captured.GetMetadata().format);
		return;
	}

	// the library reads a NaN of half precision as a number above the largest one
	DirectX::Image		pixels	= *image.GetImage(0,0,0);
	if (captured.GetMetadata().format == DXGI_FORMAT_R16G16B16A16_FLOAT || captured.GetMetadata().format == DXGI_FORMAT_R16G16_FLOAT || captured.GetMetadata().format == DXGI_FORMAT_R16_FLOAT)
		for (u32 y=0; y<pixels.height; ++y)
		{
			float*		value	= (float*)(pixels.pixels + y*pixels.rowPitch);
			for (u32 i=0; i<pixels.width*4; ++i)
				if (_abs(value[i]) > 65504.f)	value[i] = flt_max*2.f;
		}
	float				low[4], high[4];
	double				sum[4]	= { 0., 0., 0., 0. };
	u32					bad		= 0, count = 0;
	Ivector2			first_bad	= { -1, -1 };
	for (u32 c=0; c<4; ++c)		{ low[c] = flt_max; high[c] = -flt_max; }
	for (u32 y=0; y<pixels.height; ++y)
	{
		float*			pixel	= (float*)(pixels.pixels + y*pixels.rowPitch);
		for (u32 x=0; x<pixels.width; ++x, pixel+=4)
		{
			if (!_valid(pixel[0]) || !_valid(pixel[1]) || !_valid(pixel[2]) || !_valid(pixel[3]))
			{
				if (!bad++)	first_bad.set(int(x),int(y));
				continue;
			}
			++count;
			for (u32 c=0; c<4; ++c)
			{
				low[c]	= _min(low[c],pixel[c]);
				high[c]	= _max(high[c],pixel[c]);
				sum[c]	+= pixel[c];
			}
		}
	}
	Msg					("- %s, layer %d of %d: %dx%d, format %d, not numbers: %d, the first at %d,%d", name, layer, (int)captured.GetMetadata().arraySize, pixels.width, pixels.height, captured.GetMetadata().format, bad, first_bad.x, first_bad.y);
	for (u32 c=0; c<4 && count; ++c)
		Msg				("-   %c: from %g to %g, average %g", "rgba"[c], low[c], high[c], sum[c]/count);

	// for the eye: from the lowest value to the highest, what is not a number is magenta
	const float			from	= _min(low[0],_min(low[1],low[2]));
	const float			range	= _max(_max(high[0],_max(high[1],high[2]))-from, EPS_S);
	for (u32 y=0; y<pixels.height; ++y)
	{
		float*			pixel	= (float*)(pixels.pixels + y*pixels.rowPitch);
		for (u32 x=0; x<pixels.width; ++x, pixel+=4)
		{
			const bool	valid	= _valid(pixel[0]) && _valid(pixel[1]) && _valid(pixel[2]) && _valid(pixel[3]);
			for (u32 c=0; c<3; ++c)
				pixel[c]	= valid ? (pixel[c]-from)/range : (c==1 ? 0.f : 1.f);
			pixel[3]	= 1.f;
		}
	}
	DirectX::Blob		saved;
	if (SUCCEEDED(DirectX::Convert(pixels, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, shown)) &&
		SUCCEEDED(DirectX::SaveToWICMemory(*shown.GetImage(0,0,0), DirectX::WIC_FLAGS_NONE, GUID_ContainerFormatPng, saved)))
	{
		string_path		file, path;
		sprintf_s		(file, "%s.png", name[0]=='$' ? strrchr(name,'$')+1 : "texture");
		FS.update_path	(path, "$screenshots$", file);
		if (IWriter* fs = FS.w_open(path))
		{
			fs->w		(saved.GetBufferPointer(),(u32)saved.GetBufferSize());
			FS.w_close	(fs);
			Msg			("-   %s", path);
		}
	}
}
#endif

void CRender::ScreenshotAsyncBegin()
{
#ifndef USE_DXR		// HW12 still has the last picture at the end of it
	VERIFY(!m_bMakeAsyncSS);
	m_bMakeAsyncSS = true;
#endif
}


void CRender::ScreenshotAsyncEnd(CMemoryWriter &memory_writer)
{
#ifdef USE_DXR
	DirectX::ScratchImage	image;
	if (!HW12.CaptureTexture(HW12.GetScreen(), image))
		return;
	u8*				pData = image.GetPixels();
#else
	VERIFY(!m_bMakeAsyncSS);

	//	Don't own. No need to release.
	ID3DTexture2D*	pTex = Target->t_ss_async;

	D3D_MAPPED_TEXTURE2D	MappedData;

	HW.pContext->Map(pTex, 0, D3D_MAP_READ, 0, &MappedData);
	void*			pData = MappedData.pData;
#endif

	{

		u32* pPixel		= (u32*)pData;
		u32* pEnd		= pPixel+(Device.dwWidth*Device.dwHeight);

		//	Kill alpha and swap r and b.
		for (;pPixel!=pEnd; pPixel++)	
		{
			u32 p = *pPixel;
			*pPixel = color_xrgb	(
				color_get_B(p),
				color_get_G(p),
				color_get_R(p)
				);
		}

		memory_writer.w( &Device.dwWidth, sizeof(Device.dwWidth) );
		memory_writer.w( &Device.dwHeight, sizeof(Device.dwHeight) );
		memory_writer.w( pData, (Device.dwWidth*Device.dwHeight)*4 );
	}

#ifndef USE_DXR
	HW.pContext->Unmap(pTex, 0);
#endif
}


#ifndef USE_DXR
void DoAsyncScreenshot()
{
	RImplementation.Target->DoAsyncScreenshot();
}
#endif
