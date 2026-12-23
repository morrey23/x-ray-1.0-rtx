#include "stdafx_.h"
#include "BugSlayerUtil.h"
#include <stdio.h>

#define MAX_STACK_TRACE	100

char g_stackTrace[MAX_STACK_TRACE][4096];
int g_stackTraceCount = 0;

void BuildStackTrace (struct _EXCEPTION_POINTERS *g_BlackBoxUIExPtrs)
{
	for (int i = 0; i != MAX_STACK_TRACE; ++i)
		FillMemory(g_stackTrace[i], 4096, 0);

	// the walk changes the context on x64, so it works on a copy
	CONTEXT					context = *g_BlackBoxUIExPtrs->ContextRecord;
	EXCEPTION_POINTERS		ex_ptrs = { g_BlackBoxUIExPtrs->ExceptionRecord, &context };

	const TCHAR* traceDump = GetFirstStackTraceString(GSTSO_MODULE | GSTSO_SYMBOL | GSTSO_SRCLINE, &ex_ptrs);
	g_stackTraceCount = 0;

	int incr = 85;
	while (NULL != traceDump) 
	{
		if (strlen(traceDump) < 4096)
			lstrcpy		(g_stackTrace[g_stackTraceCount], traceDump);
		else 
		{
			memcpy		(g_stackTrace[g_stackTraceCount],traceDump,4092);
			char		*i = g_stackTrace[g_stackTraceCount] + 4092;
			*i++		= '.';
			*i++		= '.';
			*i++		= '.';
			*i			= 0;
		}
	
		g_stackTraceCount++;

		incr += 2;
		traceDump = GetNextStackTraceString(GSTSO_MODULE | GSTSO_SYMBOL | GSTSO_SRCLINE, &ex_ptrs);
	}
}

	extern "C" void * _ReturnAddress(void);

#   pragma intrinsic(_ReturnAddress)

#	pragma auto_inline(off)
	DWORD_PTR program_counter()
	{
		return (DWORD_PTR)_ReturnAddress();
	}
#	pragma auto_inline(on)

void BuildStackTrace	()
{
    CONTEXT					context;
	context.ContextFlags	= CONTEXT_FULL;


	RtlCaptureContext		(&context);

	EXCEPTION_POINTERS		ex_ptrs;
	ex_ptrs.ContextRecord	= &context;
	ex_ptrs.ExceptionRecord	= 0;

	BuildStackTrace			(&ex_ptrs);
}

__declspec(noinline)
void OutputDebugStackTrace	(const char *header)
{
	BuildStackTrace			();		

	if (header) {
		OutputDebugString	(header);
		OutputDebugString	(":\r\n");
	}

	for (int i=2; i<g_stackTraceCount; ++i) {
		OutputDebugString	(g_stackTrace[i]);
		OutputDebugString	("\r\n");
	}
}
