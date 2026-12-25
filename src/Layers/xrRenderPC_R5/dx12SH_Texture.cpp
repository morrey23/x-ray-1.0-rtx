#include "stdafx.h"
#pragma hdrstop

#include "Film.h"
#include "../xrRender/ResourceManager.h"
#include "../xrRender/dxRenderDeviceRender.h"
#include "../../xrEngine/tntQAVI.h"
#include "../../xrEngine/xrTheora_Surface.h"

// CTexture of R5, instead of dx10SH_Texture.cpp: the name of a picture and what the game asks about it. The picture itself is loaded by CTextureFile
// for whoever draws it, and if something plays there, CFilm has it.

void resptrcode_texture::create(LPCSTR _name)
{
	_set				(DEV->_CreateTexture(_name));
}

CTexture::CTexture()
{
	pAVI				= NULL;
	pTheora				= NULL;
	pFilm				= NULL;
	m_play_time			= u32(-1);
	m_material			= 1.0f;
	ZeroMemory			(&flags, sizeof(flags));
	ZeroMemory			(&desc, sizeof(desc));
}

CTexture::~CTexture()
{
	Unload				();

	// release external reference
	DEV->_DeleteTexture	(this);
}

void CTexture::Preload()
{
	m_bumpmap			= DEV->m_textures_description.GetBumpName(cName);
	m_material			= DEV->m_textures_description.GetMaterial(cName);
}

void CTexture::Load()
{
	if (flags.bLoaded)
		return;
	flags.bLoaded		= true;
	if (!stricmp(*cName, "$null"))
		return;
	if (strstr(*cName, "$user$")) {
		flags.bUser		= true;
		return;
	}

	Preload				();

	string_path			fn;
	if (FS.exist(fn, "$game_textures$", *cName, ".ogm")) {
		pTheora			= xr_new<CTheoraSurface>();
		if (!pTheora->Load(fn)) {
			xr_delete	(pTheora);
			FATAL		("Can't open video stream");
		}
		m_play_time		= u32(-1);
		pTheora->Play	(TRUE, Device.dwTimeContinual);
		desc.Width		= pTheora->Width(false);
		desc.Height		= pTheora->Height(false);
		flags.MemoryUsage	= pTheora->Width(true) * pTheora->Height(true) * 4;
		pFilm			= xr_new<CFilm>(this);
	} else if (FS.exist(fn, "$game_textures$", *cName, ".avi")) {
		pAVI			= xr_new<CAviPlayerCustom>();
		if (!pAVI->Load(fn)) {
			xr_delete	(pAVI);
			FATAL		("Can't open video stream");
		}
		desc.Width		= pAVI->m_dwWidth;
		desc.Height		= pAVI->m_dwHeight;
		flags.MemoryUsage	= pAVI->m_dwWidth * pAVI->m_dwHeight * 4;
		pFilm			= xr_new<CFilm>(this);
	} else if (FS.exist(fn, "$game_textures$", *cName, ".seq")) {
		// how many in a second, with "cycled" before it if they go there and back; then their names
		string256		line;
		u32				memory		= 0;
		IReader*		reader		= FS.r_open(fn);
		reader->r_string	(line, sizeof(line));
		flags.seqCycles	= !stricmp(line, "cycled");
		if (flags.seqCycles)
			reader->r_string	(line, sizeof(line));
		seqMSPF			= 1000 / _max(atoi(line), 1);
		pFilm			= xr_new<CFilm>(this);
		while (!reader->eof()) {
			reader->r_string	(line, sizeof(line));
			_Trim		(line);
			if (!line[0])
				continue;
			pFilm->AddPicture	(line);
			memory		+= RImplementation.texture_find(line, fn);
			if (!m_file.size())
				m_file	= fn;
		}
		FS.r_close		(reader);
		flags.MemoryUsage	= memory;
	} else {
		flags.MemoryUsage	= RImplementation.texture_find(*cName, fn);
		m_file			= fn;
	}
}

void CTexture::Unload()
{
	flags.bLoaded		= false;
	flags.MemoryUsage	= 0;
	m_file				= NULL;
	ZeroMemory			(&desc, sizeof(desc));
	xr_delete			(pFilm);
	xr_delete			(pAVI);
	xr_delete			(pTheora);
}

// Most textures are never asked for their size, so it is read when somebody does.
void CTexture::desc_update()
{
	if (m_file.size())
		RImplementation.texture_size	(*m_file, desc.Width, desc.Height);
}

void CTexture::video_Play(BOOL looped, u32 _time)
{
	if (pTheora)
		pTheora->Play	(looped, (_time != 0xFFFFFFFF) ? (m_play_time = _time) : Device.dwTimeContinual);
}

void CTexture::video_Pause(BOOL state)
{
	if (pTheora)
		pTheora->Pause	(state);
}

void CTexture::video_Stop()
{
	if (pTheora)
		pTheora->Stop	();
}

BOOL CTexture::video_IsPlaying()
{
	return				pTheora ? pTheora->IsPlaying() : FALSE;
}
