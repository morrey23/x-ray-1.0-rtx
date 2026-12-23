#pragma once

#include "pure.h"

struct cJSON;
class CMcpTool;

// Lets an assistant see the game and drive it: MCP, that is JSON-RPC messages posted to http://127.0.0.1:3737/
// (another port: -mcp_port <number>, such a copy may run beside a game that is being played).
// The listener thread only carries messages; a tool is called on the main thread, once per frame.
class CMcpServer :
	public pureFrame,
	public pureRender
{
public:
					CMcpServer		();
	virtual			~CMcpServer		();

	virtual void	OnFrame			();
	virtual void	OnRender		();

private:
	enum			{ PORT = 3737 };
	enum			{ CALL_NONE, CALL_WAITING, CALL_RUNNING };

	// listener thread
	void			Listen			();
	void			AnswerRequest	(UINT_PTR client);
	xr_string		AnswerMessage	(LPCSTR message);
	cJSON*			CallTool		(const cJSON* params);

	// main thread
	void			RunCall			();
	cJSON*			RunTool			(const cJSON* params);

	static const CMcpTool*	FindTool	(const cJSON* params);

	static void		ListenThread	(void* server);

	UINT_PTR		m_listener;
	HANDLE			m_finished;		// the listener thread is over
	volatile bool	m_stop;

	// the call handed over to the main thread
	volatile LONG	m_call;
	const cJSON*	m_call_params;
	cJSON*			m_call_result;
	HANDLE			m_call_done;
	bool			m_call_for_render;	// left for OnRender
};
