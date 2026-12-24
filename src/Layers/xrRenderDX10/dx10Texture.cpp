// Texture.cpp: implementation of the CTexture class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma hdrstop

#include <DirectXTex.h>

#include "../xrRender/dxRenderDeviceRender.h"

void fix_texture_name(LPSTR fn)
{
	LPSTR _ext = strext(fn);
	if(  _ext					&&
		(0==stricmp(_ext,".tga")	||
		0==stricmp(_ext,".dds")	||
		0==stricmp(_ext,".bmp")	||
		0==stricmp(_ext,".ogm")	) )
		*_ext = 0;
}

int get_texture_load_lod(LPCSTR fn)
{
	CInifile::Sect& sect	= pSettings->r_section("reduce_lod_texture_list");
	CInifile::SectCIt it_	= sect.Data.begin();
	CInifile::SectCIt it_e_	= sect.Data.end();

	ENGINE_API bool is_enough_address_space_available();
	static bool enough_address_space_available = is_enough_address_space_available();

	CInifile::SectCIt it	= it_;
	CInifile::SectCIt it_e	= it_e_;

	for(;it!=it_e;++it)
	{
		if( strstr(fn, it->first.c_str()) )
		{
			if(psTextureLOD<1) {
				if ( enough_address_space_available )
					return 0;
				else
					return 1;
			}
			else
				if(psTextureLOD<3)
					return 1;
				else
					return 2;
		}
	}

	if(psTextureLOD<2) {
//		if ( enough_address_space_available )
			return 0;
//		else
//			return 1;
	}
	else
		if(psTextureLOD<4)
			return 1;
		else
			return 2;
}

u32 calc_texture_size(int lod, u32 mip_cnt, u32 orig_size)
{
	if(1==mip_cnt)
		return orig_size;

	int _lod		= lod;
	float res		= float(orig_size);

	while(_lod>0){
		--_lod;
		res		-= res/1.333f;
	}
	return iFloor	(res);
}

// The file of a texture: what the level and the saved games have goes before those of the game, and what is missing gets a stand-in.
static const CLocatorAPI::file*	find_texture(LPCSTR fRName, string_path& fn)
{
	const CLocatorAPI::file*	found;
	// validation
	R_ASSERT				(fRName);
	R_ASSERT				(fRName[0]);

	// make file name
	string_path				fname;
	strcpy_s(fname,fRName); //. andy if (strext(fname)) *strext(fname)=0;
	fix_texture_name		(fname);
	if (!FS.exist(fn,"$game_textures$",	fname,	".dds")	&& strstr(fname,"_bump"))
	{
		//Msg			("! auto-generated bump map: %s",fname);
		Msg			("! Fallback to default bump map: %s",fname);
		LPCSTR		dummy	= strstr(fname,"_bump#") ? "ed\\ed_dummy_bump#" : "ed\\ed_dummy_bump";
		found		= FS.exist(fn,"$game_textures$",	dummy,	".dds");
		R_ASSERT2	(found, dummy);
		return		found;
	}
	if ((found = FS.exist(fn,"$level$",			fname,	".dds")))	return found;
	if ((found = FS.exist(fn,"$game_saves$",		fname,	".dds")))	return found;
	if ((found = FS.exist(fn,"$game_textures$",	fname,	".dds")))	return found;

	Msg("! Can't find texture '%s'",fname);
	found	= FS.exist(fn,"$game_textures$",	"ed\\ed_not_existing_texture",".dds");
	R_ASSERT(found);
	return	found;
}

// lower quality: drop the top mips, but keep at least one and keep BC sizes a multiple of 4
static size_t	skip_mips(DirectX::TexMetadata& IMG, int lod)
{
	size_t					mip_skip		= _min(size_t(lod), IMG.mipLevels-1);
	if (DirectX::IsCompressed(IMG.format))
		while (mip_skip && (((IMG.width>>mip_skip)&3) || ((IMG.height>>mip_skip)&3)))
			--mip_skip;

	IMG.width				= _max(IMG.width >>mip_skip, size_t(1));
	IMG.height				= _max(IMG.height>>mip_skip, size_t(1));
	IMG.mipLevels			-= mip_skip;
	return					mip_skip;
}

#ifdef USE_DXR
// DX12 loads the pictures, CTextureFile. Here the engine learns where one lies and how much memory it takes, without opening it,
u32 CRender::texture_find(LPCSTR fRName, string_path& fn)
{
	const CLocatorAPI::file*	found	= find_texture(fRName, fn);
	return					calc_texture_size(get_texture_load_lod(strlwr(fn)), 0, found->size_real);
}

// and the interface how large it is.
void CRender::texture_size(LPCSTR fn, u32& width, u32& height)
{
	IReader*				S			= FS.r_open	(fn);
	R_ASSERT2				(S, fn);
	DirectX::TexMetadata	IMG;
	R_CHK2					(DirectX::GetMetadataFromDDSMemory((const uint8_t*)S->pointer(), S->length(), DirectX::DDS_FLAGS_PERMISSIVE, IMG), fn);
	FS.r_close				(S);
	if (!IMG.IsCubemap())
		skip_mips			(IMG, get_texture_load_lod(fn));
	width					= u32(IMG.width);
	height					= u32(IMG.height);
}
#else
ID3DBaseTexture*	CRender::texture_load(LPCSTR fRName, u32& ret_msize, bool bStaging)
{
	//	Staging control
	static bool bAllowStaging = !strstr(Core.Params,"-no_staging");
	bStaging &= bAllowStaging;

	string_path				fn;
	find_texture			(fRName, fn);
	{
		IReader*				S			= FS.r_open	(fn);
		R_ASSERT2				(S, fn);
#ifdef DEBUG
		Msg						("* Loaded: %s[%d]b",fn,S->length());
#endif // DEBUG
		const u32				img_size	= S->length	();

		// "permissive" lets in the slightly broken headers of the old game files
		DirectX::TexMetadata	IMG;
		DirectX::ScratchImage	image;
		R_CHK2					(DirectX::LoadFromDDSMemory((const uint8_t*)S->pointer(), img_size, DirectX::DDS_FLAGS_PERMISSIVE, &IMG, image), fn);
		FS.r_close				(S);

		const u32				mip_cnt			= u32(IMG.mipLevels);
		int						img_loaded_lod	= 0;
		size_t					mip_skip		= 0;
		if (!IMG.IsCubemap())
		{
			strlwr				(fn);
			img_loaded_lod		= get_texture_load_lod(fn);
			mip_skip			= skip_mips(IMG, img_loaded_lod);
		}

		ID3DBaseTexture*		pTexture		= NULL;
		R_CHK2					(DirectX::CreateTextureEx(
			HW.pDevice, image.GetImages()+mip_skip, image.GetImageCount()-mip_skip, IMG,
			bStaging ? D3D_USAGE_STAGING		: D3D_USAGE_DEFAULT,
			bStaging ? 0						: D3D_BIND_SHADER_RESOURCE,
			bStaging ? D3D_CPU_ACCESS_WRITE		: 0,
			0, DirectX::CREATETEX_DEFAULT, &pTexture), fn);

		ret_msize				= calc_texture_size(img_loaded_lod, mip_cnt, img_size);
		return					pTexture;
	}
}
#endif
