#include "stdafx.h"
#include "mcpTool.h"
#include "igame_level.h"
#include "igame_persistent.h"
#include "environment.h"
#include "wind.h"
#include "render.h"
#include "XR_IOConsole.h"
#include "Xr_input.h"
#include "../3rd party/cJSON/cJSON.h"

// The engine speaks windows-1251, JSON is UTF-8.
static xr_string ConvertText(LPCSTR text, UINT from, UINT to)
{
	const int			wide_size	= MultiByteToWideChar(from, 0, text, -1, NULL, 0);
	xr_vector<wchar_t>	wide		(wide_size + 1);
	MultiByteToWideChar	(from, 0, text, -1, &wide.front(), wide_size);

	const int			size		= WideCharToMultiByte(to, 0, &wide.front(), -1, NULL, 0, NULL, NULL);
	xr_vector<char>		result		(size + 1);
	WideCharToMultiByte	(to, 0, &wide.front(), -1, &result.front(), size, NULL, NULL);
	return				xr_string(&result.front());
}

static bool IsLogLine(u32 index, LPCSTR filter)
{
	LPCSTR				line	= *(*LogFile)[index];
	return				line && (!filter || strstr(line, filter));
}

// Lines of the log from the given one; with a filter, only those that contain it.
static xr_string GetLogLines(u32 from, LPCSTR filter = NULL)
{
	xr_string			result;
	for (u32 i = from; i < LogFile->size(); ++i) {
		if (!IsLogLine(i, filter))
			continue;
		result			+= *(*LogFile)[i];
		result			+= "\n";
	}
	return				result;
}

//////////////////////////////////////////////////////////////////////////

CMcpTool* CMcpTool::m_first = NULL;

CMcpTool::CMcpTool()
{
	m_next				= m_first;
	m_first				= this;
}

void CMcpTool::AddArgument(cJSON* properties, LPCSTR name, LPCSTR type, LPCSTR description)
{
	cJSON*				argument	= cJSON_AddObjectToObject(properties, name);
	cJSON_AddStringToObject(argument, "type", type);
	cJSON_AddStringToObject(argument, "description", description);
}

void CMcpTool::AddText(cJSON* content, LPCSTR text)
{
	cJSON*				item		= cJSON_CreateObject();
	cJSON_AddStringToObject(item, "type", "text");
	cJSON_AddStringToObject(item, "text", ConvertText(text, 1251, CP_UTF8).c_str());
	cJSON_AddItemToArray(content, item);
}

void CMcpTool::AddImage(cJSON* content, const void* data, u32 size, LPCSTR mime_type)
{
	static const char	digits[]	= "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	const u8*			bytes		= (const u8*)data;
	xr_string			base64;
	base64.reserve		((size + 2) / 3 * 4);
	for (u32 i = 0; i < size; i += 3) {
		const u32		left		= size - i;
		const u32		group		= (bytes[i] << 16) | (left > 1 ? bytes[i + 1] << 8 : 0) | (left > 2 ? bytes[i + 2] : 0);
		base64			+= digits[(group >> 18) & 63];
		base64			+= digits[(group >> 12) & 63];
		base64			+= left > 1 ? digits[(group >> 6) & 63] : '=';
		base64			+= left > 2 ? digits[group & 63] : '=';
	}

	cJSON*				item		= cJSON_CreateObject();
	cJSON_AddStringToObject(item, "type", "image");
	cJSON_AddStringToObject(item, "data", base64.c_str());
	cJSON_AddStringToObject(item, "mimeType", mime_type);
	cJSON_AddItemToArray(content, item);
}

//////////////////////////////////////////////////////////////////////////

class CMcpToolConsole : public CMcpTool
{
public:
	virtual LPCSTR		GetName			() const	{ return "console"; }
	virtual LPCSTR		GetDescription	() const
	{
		return "Runs a console command and returns what it printed. "
			"A setting without a value prints its current one; quit closes the game; "
			"run_string <lua> runs a script in the loaded level, what it says with log(text) is in the log a frame later.";
	}

	virtual void		DescribeInput	(cJSON* properties) const
	{
		AddArgument		(properties, "command", "string", "The command as typed into the console, for example: r2_sun off");
	}

	virtual bool		Call			(const cJSON* params, cJSON* content) const
	{
		LPCSTR			command		= cJSON_GetStringValue(cJSON_GetObjectItem(params, "command"));
		if (!command || !*command) {
			AddText		(content, "command is required");
			return		false;
		}
		const u32		from		= LogFile->size();
		Console->Execute(ConvertText(command, CP_UTF8, 1251).c_str());
		const xr_string	printed		= GetLogLines(from);
		AddText			(content, printed.empty() ? "done, nothing printed" : printed.c_str());
		return			true;
	}
};
MCP_TOOL_REGISTER		(CMcpToolConsole);

class CMcpToolLog : public CMcpTool
{
public:
	virtual LPCSTR		GetName			() const	{ return "log"; }
	virtual LPCSTR		GetDescription	() const	{ return "Returns the last lines of the engine log. Errors start with '!', warnings with '~' or '*'."; }

	virtual void		DescribeInput	(cJSON* properties) const
	{
		AddArgument		(properties, "lines", "integer", "How many lines to return at most, 50 by default");
		AddArgument		(properties, "filter", "string", "Only the lines that contain this text, of the whole log");
	}

	virtual bool		Call			(const cJSON* params, cJSON* content) const
	{
		const cJSON*	lines		= cJSON_GetObjectItem(params, "lines");
		LPCSTR			text		= cJSON_GetStringValue(cJSON_GetObjectItem(params, "filter"));
		const xr_string	converted	= text ? ConvertText(text, CP_UTF8, 1251) : xr_string();
		LPCSTR			filter		= text ? converted.c_str() : NULL;
		u32				left		= cJSON_IsNumber(lines) && lines->valueint > 0 ? lines->valueint : 50;
		u32				from		= LogFile->size();
		while (from && left)
			if (IsLogLine(--from, filter))
				--left;
		const xr_string	found		= GetLogLines(from, filter);
		AddText			(content, found.empty() ? "no such lines" : found.c_str());
		return			true;
	}
};
MCP_TOOL_REGISTER		(CMcpToolLog);

class CMcpToolKey : public CMcpTool
{
public:
	virtual LPCSTR		GetName			() const	{ return "key"; }
	virtual LPCSTR		GetDescription	() const	{ return "Presses a key as the player would and lets it go: whoever listens now gets it, the game, a dialog or the menu."; }

	virtual void		DescribeInput	(cJSON* properties) const
	{
		AddArgument		(properties, "code", "integer", "Its DirectInput code: 1 is Esc, 28 Enter, 38 L, 23 I, 57 the space bar, 2 to 11 the digits; 337 to 341 the buttons of the mouse");
	}

	virtual bool		Call			(const cJSON* params, cJSON* content) const
	{
		const cJSON*	code		= cJSON_GetObjectItem(params, "code");
		if (!cJSON_IsNumber(code) || !pInput || !pInput->CurrentIR()) {
			AddText		(content, "code is required, and somebody to listen");
			return		false;
		}
		pInput->CurrentIR()->IR_OnKeyboardPress		(code->valueint);
		if (pInput->CurrentIR())		// the press may have closed what listened
			pInput->CurrentIR()->IR_OnKeyboardRelease	(code->valueint);
		AddText			(content, "done");
		return			true;
	}
};
MCP_TOOL_REGISTER		(CMcpToolKey);

class CMcpToolMouse : public CMcpTool
{
public:
	virtual LPCSTR		GetName			() const	{ return "mouse"; }
	virtual LPCSTR		GetDescription	() const	{ return "Moves the mouse as the player would: the view turns, or the cursor of a dialog or the menu goes there. Its buttons are keys."; }

	virtual void		DescribeInput	(cJSON* properties) const
	{
		AddArgument		(properties, "x", "integer", "How far to the right");
		AddArgument		(properties, "y", "integer", "How far down");
	}

	virtual bool		Call			(const cJSON* params, cJSON* content) const
	{
		const cJSON*	x			= cJSON_GetObjectItem(params, "x");
		const cJSON*	y			= cJSON_GetObjectItem(params, "y");
		if (!pInput || !pInput->CurrentIR()) {
			AddText		(content, "nobody listens");
			return		false;
		}
		pInput->CurrentIR()->IR_OnMouseMove			(cJSON_IsNumber(x) ? x->valueint : 0, cJSON_IsNumber(y) ? y->valueint : 0);
		AddText			(content, "done");
		return			true;
	}
};
MCP_TOOL_REGISTER		(CMcpToolMouse);

class CMcpToolStatistic : public CMcpTool
{
public:
	virtual LPCSTR		GetName			() const	{ return "statistic"; }
	virtual LPCSTR		GetDescription	() const	{ return "Returns the state of the game: level, frame rate, camera, window, pause and memory."; }

	virtual bool		Call			(const cJSON* params, cJSON* content) const
	{
		string1024		text;
		sprintf_s		(text,
			"level: %s\nframe: %u, %.1f fps, loading frames left: %u\ncamera position: %.3f %.3f %.3f\ncamera direction: %.3f %.3f %.3f\n"
			"window: %ux%u, active: %s, paused: %s\nmemory: %u MB",
			g_pGameLevel ? g_pGameLevel->name().c_str() : "none, main menu",
			Device.dwFrame, Device.fTimeDelta > 0.f ? 1.f / Device.fTimeDelta : 0.f, Device.dwPrecacheFrame,
			VPUSH(Device.vCameraPosition), VPUSH(Device.vCameraDirection),
			Device.dwWidth, Device.dwHeight, Device.b_is_Active ? "yes" : "no", Device.Paused() ? "yes" : "no",
			Memory.mem_usage() / (1024 * 1024));
		AddText			(content, text);
		if (g_pGameLevel) {
			const CEnvironment&		environment	= g_pGamePersistent->Environment();
			const CEffect_Wind&		wind		= *environment.eff_Wind;
			sprintf_s	(text, "weather: %s, wind: %.1f m/s, at the camera %.1f, to %.2f %.2f, %u things fly", environment.CurrentWeatherName.c_str(),
				environment.wind_strength_factor * 20.f, wind.GetSpeed(Device.vCameraPosition), wind.GetDirection().x, wind.GetDirection().z, wind.GetItemCount());
			AddText		(content, text);
			sprintf_s	(text, "smoke of the shots: in %u cells, 10 metres before the camera %.0f%% of the sight is left", wind.GetSmokeCount(),
				100.f * wind.GetClear(Device.vCameraPosition, Fvector().mad(Device.vCameraPosition, Device.vCameraDirection, 10.f)));
			AddText		(content, text);
			// the angle is the one that set_actor_direction takes to look there
			const Fvector			to_sun		= Fvector().invert(environment.CurrentEnv->sun_dir);
			sprintf_s	(text, "sun: at angle %.2f, %.0f degrees high, color %.2f %.2f %.2f", atan2f(to_sun.x, to_sun.z), rad2deg(asinf(clampr(to_sun.y, -1.f, 1.f))),
				environment.CurrentEnv->sun_color.x, environment.CurrentEnv->sun_color.y, environment.CurrentEnv->sun_color.z);
			AddText		(content, text);
		}
		return			true;
	}
};
MCP_TOOL_REGISTER		(CMcpToolStatistic);

class CMcpToolScreenshot : public CMcpTool
{
public:
	virtual bool		IsRenderTask	() const	{ return true; }
	virtual LPCSTR		GetName			() const	{ return "screenshot"; }
	virtual LPCSTR		GetDescription	() const	{ return "Returns the last drawn frame as a picture, even when other windows cover the game."; }

	virtual bool		Call			(const cJSON* params, cJSON* content) const
	{
		CMemoryWriter	image;
		::Render->Screenshot(IRender_interface::SM_NORMAL, image);
		if (!image.size()) {
			AddText		(content, "the renderer gave no picture, see the log");
			return		false;
		}
		AddImage		(content, image.pointer(), image.size(), "image/jpeg");
		if (!Device.b_is_Active && !psDeviceFlags.test(rsAlwaysActive))
			AddText		(content, "the window is not active, so this frame is old: rs_always_active on makes the game go on in the background");
		return			true;
	}
};
MCP_TOOL_REGISTER		(CMcpToolScreenshot);
