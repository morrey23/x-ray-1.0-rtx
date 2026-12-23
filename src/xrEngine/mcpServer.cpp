#include "stdafx.h"
#include <winsock.h>
#include "mcpServer.h"
#include "mcpTool.h"
#include "../3rd party/cJSON/cJSON.h"

#pragma comment(lib, "ws2_32.lib")

static const u32	MAX_REQUEST_SIZE	= 1024 * 1024;
static const u32	CALL_TIMEOUT		= 100 * 1000;	// a level is loaded on the main thread, calls wait for it

CMcpServer::CMcpServer()
{
	m_listener			= INVALID_SOCKET;
	m_finished			= CreateEvent(NULL, TRUE, TRUE, NULL);
	m_stop				= false;
	m_call				= CALL_NONE;
	m_call_params		= NULL;
	m_call_result		= NULL;
	m_call_done			= CreateEvent(NULL, FALSE, FALSE, NULL);

	int					port		= PORT;
	if (LPCSTR given = strstr(Core.Params, "-mcp_port "))
		sscanf			(given, "-mcp_port %d", &port);

	WSADATA				data;
	WSAStartup			(MAKEWORD(2, 2), &data);

	sockaddr_in			address;
	ZeroMemory			(&address, sizeof(address));
	address.sin_family	= AF_INET;
	address.sin_port	= htons((u16)port);
	address.sin_addr.s_addr	= htonl(INADDR_LOOPBACK);

	m_listener			= socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (bind(m_listener, (sockaddr*)&address, sizeof(address)) || listen(m_listener, SOMAXCONN)) {
		Msg				("! MCP: port %d is not available, error %d", port, WSAGetLastError());
		closesocket		(m_listener);
		m_listener		= INVALID_SOCKET;
		return;
	}

	Msg					("* MCP: listening on http://127.0.0.1:%d/", port);
	m_call_for_render	= false;
	Device.seqFrame.Add	(this);
	Device.seqRender.Add	(this, -1000);	// after everything, the cursor is -3
	ResetEvent			(m_finished);
	thread_spawn		(ListenThread, "X-RAY MCP thread", 0, this);
}

CMcpServer::~CMcpServer()
{
	m_stop				= true;
	if (m_listener != INVALID_SOCKET) {
		closesocket		(m_listener);
		WaitForSingleObject	(m_finished, INFINITE);
		Device.seqFrame.Remove	(this);
		Device.seqRender.Remove	(this);
	}
	CloseHandle			(m_finished);
	CloseHandle			(m_call_done);
	WSACleanup			();
}

void CMcpServer::OnFrame()
{
	if (m_call != CALL_WAITING)
		return;
	// when a call left for OnRender is still here a frame later, nothing is being drawn: then it is better now than never
	const CMcpTool*		tool		= FindTool(m_call_params);
	if (tool && tool->IsRenderTask() && !m_call_for_render)
		m_call_for_render	= true;
	else
		RunCall			();
}

void CMcpServer::OnRender()
{
	if (m_call_for_render)
		RunCall			();
}

void CMcpServer::RunCall()
{
	m_call_for_render	= false;
	if (InterlockedCompareExchange(&m_call, CALL_RUNNING, CALL_WAITING) != CALL_WAITING)
		return;
	m_call_result		= RunTool(m_call_params);
	SetEvent			(m_call_done);
}

void CMcpServer::ListenThread(void* server)
{
	((CMcpServer*)server)->Listen();
}

void CMcpServer::Listen()
{
	while (!m_stop) {
		const SOCKET	client		= accept(m_listener, NULL, NULL);
		if (client == INVALID_SOCKET) {
			Sleep		(10);
			continue;
		}
		const DWORD		timeout		= 3000;
		setsockopt		(client, SOL_SOCKET, SO_RCVTIMEO, (LPCSTR)&timeout, sizeof(timeout));
		setsockopt		(client, SOL_SOCKET, SO_SNDTIMEO, (LPCSTR)&timeout, sizeof(timeout));
		AnswerRequest	(client);
		shutdown		(client, 1);	// nothing more to send
		closesocket		(client);
	}
	SetEvent			(m_finished);
}

static void SendResponse(SOCKET client, LPCSTR status, const xr_string& body)
{
	string256			head;
	sprintf_s			(head, "HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %u\r\nConnection: close\r\n\r\n", status, (u32)body.size());
	const xr_string		response	= head + body;
	for (size_t sent = 0; sent < response.size(); ) {
		const int		count		= send(client, response.c_str() + sent, int(response.size() - sent), 0);
		if (count <= 0)
			return;
		sent			+= count;
	}
}

// One HTTP request per connection.
void CMcpServer::AnswerRequest(UINT_PTR client)
{
	xr_string			request, head;
	size_t				body		= 0, length = 0;
	do {
		char			buffer		[4096];
		const int		count		= recv(client, buffer, sizeof(buffer), 0);
		if (count <= 0)
			return;
		request.append	(buffer, count);

		if (!body) {
			const size_t	end		= request.find("\r\n\r\n");
			if (end != xr_string::npos) {
				body		= end + 4;
				head		= request.substr(0, body);
				strlwr		(&head[0]);
				const size_t	field	= head.find("\r\ncontent-length:");
				if (field != xr_string::npos)
					length	= strtoul(head.c_str() + field + 17, NULL, 10);
			}
		}
		if (request.size() > MAX_REQUEST_SIZE || length > MAX_REQUEST_SIZE) {
			SendResponse	(client, "413 Content Too Large", "");
			return;
		}
	} while (!body || request.size() < body + length);

	// A browser always says which page a request comes from, tools do not: no web page may drive the game.
	if (head.find("\r\norigin:") != xr_string::npos)
		SendResponse	(client, "403 Forbidden", "");
	else if (head.compare(0, 5, "post "))
		SendResponse	(client, "405 Method Not Allowed", "");
	else {
		const xr_string	answer		= AnswerMessage(request.substr(body, length).c_str());
		SendResponse	(client, answer.empty() ? "202 Accepted" : "200 OK", answer);
	}
}

static void AddError(cJSON* reply, int code, LPCSTR message)
{
	cJSON*				error		= cJSON_AddObjectToObject(reply, "error");
	cJSON_AddNumberToObject(error, "code", code);
	cJSON_AddStringToObject(error, "message", message);
}

// Empty for a notification: nothing is answered to it.
xr_string CMcpServer::AnswerMessage(LPCSTR text)
{
	cJSON*				message		= cJSON_Parse(text);
	const cJSON*		id			= cJSON_GetObjectItem(message, "id");
	const cJSON*		params		= cJSON_GetObjectItem(message, "params");
	LPCSTR				method		= cJSON_GetStringValue(cJSON_GetObjectItem(message, "method"));
	if (method && !id) {
		cJSON_Delete	(message);
		return			"";
	}

	cJSON*				reply		= cJSON_CreateObject();
	cJSON_AddStringToObject(reply, "jsonrpc", "2.0");
	cJSON_AddItemToObject(reply, "id", id ? cJSON_Duplicate(id, TRUE) : cJSON_CreateNull());

	if (!message)
		AddError		(reply, -32700, "not JSON");
	else if (!method)
		AddError		(reply, -32600, "no method");
	else if (!xr_strcmp(method, "initialize")) {
		LPCSTR			version		= cJSON_GetStringValue(cJSON_GetObjectItem(params, "protocolVersion"));
		cJSON*			result		= cJSON_AddObjectToObject(reply, "result");
		cJSON_AddStringToObject(result, "protocolVersion", version ? version : "2025-06-18");
		cJSON_AddObjectToObject(cJSON_AddObjectToObject(result, "capabilities"), "tools");
		cJSON*			info		= cJSON_AddObjectToObject(result, "serverInfo");
		cJSON_AddStringToObject(info, "name", "x-ray");
		cJSON_AddStringToObject(info, "version", "1.0");
	}
	else if (!xr_strcmp(method, "ping"))
		cJSON_AddObjectToObject(reply, "result");
	else if (!xr_strcmp(method, "tools/list")) {
		cJSON*			tools		= cJSON_AddArrayToObject(cJSON_AddObjectToObject(reply, "result"), "tools");
		for (const CMcpTool* tool = CMcpTool::GetFirst(); tool; tool = tool->GetNext()) {
			cJSON*		item		= cJSON_CreateObject();
			cJSON_AddStringToObject(item, "name", tool->GetName());
			cJSON_AddStringToObject(item, "description", tool->GetDescription());
			cJSON*		schema		= cJSON_AddObjectToObject(item, "inputSchema");
			cJSON_AddStringToObject(schema, "type", "object");
			tool->DescribeInput	(cJSON_AddObjectToObject(schema, "properties"));
			cJSON_AddItemToArray(tools, item);
		}
	}
	else if (!xr_strcmp(method, "tools/call")) {
		if (cJSON* result = CallTool(params))
			cJSON_AddItemToObject(reply, "result", result);
		else
			AddError	(reply, -32000, "the game is busy and did not take the call");
	}
	else
		AddError		(reply, -32601, "no such method");

	char*				printed		= cJSON_PrintUnformatted(reply);
	const xr_string		answer		= printed;
	cJSON_free			(printed);
	cJSON_Delete		(reply);
	cJSON_Delete		(message);
	return				answer;
}

// Hands the call over to the main thread and waits for it. NULL if the main thread never came for it.
cJSON* CMcpServer::CallTool(const cJSON* params)
{
	m_call_params		= params;
	InterlockedExchange	(&m_call, CALL_WAITING);

	const u32			started		= GetTickCount();
	while (WaitForSingleObject(m_call_done, 100) != WAIT_OBJECT_0) {
		if (!m_stop && GetTickCount() - started < CALL_TIMEOUT)
			continue;
		// taken back, unless it is already running
		if (InterlockedCompareExchange(&m_call, CALL_NONE, CALL_WAITING) == CALL_WAITING)
			return		NULL;
	}
	InterlockedExchange	(&m_call, CALL_NONE);
	return				m_call_result;
}

const CMcpTool* CMcpServer::FindTool(const cJSON* params)
{
	LPCSTR				name		= cJSON_GetStringValue(cJSON_GetObjectItem(params, "name"));
	const CMcpTool*		tool		= CMcpTool::GetFirst();
	while (tool && (!name || xr_strcmp(tool->GetName(), name)))
		tool			= tool->GetNext();
	return				tool;
}

cJSON* CMcpServer::RunTool(const cJSON* params)
{
	const CMcpTool*		tool		= FindTool(params);
	cJSON*				result		= cJSON_CreateObject();
	cJSON*				content		= cJSON_AddArrayToObject(result, "content");
	const bool			done		= tool && tool->Call(cJSON_GetObjectItem(params, "arguments"), content);
	if (!tool) {
		cJSON*			item		= cJSON_CreateObject();
		cJSON_AddStringToObject(item, "type", "text");
		cJSON_AddStringToObject(item, "text", "no such tool");
		cJSON_AddItemToArray(content, item);
	}
	cJSON_AddBoolToObject(result, "isError", !done);
	return				result;
}
