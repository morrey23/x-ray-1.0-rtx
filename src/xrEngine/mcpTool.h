#pragma once

struct cJSON;

// One command the game offers an assistant. A tool puts itself on the list by the line at the bottom of its class,
// so the server is not edited to receive a new one.
class CMcpTool
{
public:
						CMcpTool		();
	virtual				~CMcpTool		()			{}

	virtual LPCSTR		GetName			() const = 0;
	virtual LPCSTR		GetDescription	() const = 0;
	// Adds the arguments to the "properties" of the JSON schema.
	virtual void		DescribeInput	(cJSON* properties) const	{}
	// Runs on the main thread, between frames. False is a refusal, its reason goes into the content.
	virtual bool		Call			(const cJSON* params, cJSON* content) const = 0;
	// Is called when a frame is drawn and not yet shown: afterwards nobody promises that its picture is still there.
	virtual bool		IsRenderTask	() const	{ return false; }

	CMcpTool*			GetNext			() const	{ return m_next; }

	static CMcpTool*	GetFirst		()			{ return m_first; }

protected:
	static void			AddArgument		(cJSON* properties, LPCSTR name, LPCSTR type, LPCSTR description);
	static void			AddText			(cJSON* content, LPCSTR text);
	static void			AddImage		(cJSON* content, const void* data, u32 size, LPCSTR mime_type);

private:
	CMcpTool*			m_next;
	static CMcpTool*	m_first;
};

#define MCP_TOOL_REGISTER(tool_class)	static tool_class g_##tool_class
