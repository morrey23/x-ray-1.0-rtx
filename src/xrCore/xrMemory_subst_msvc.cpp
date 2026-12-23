#include "stdafx.h"
#pragma hdrstop

// The engine used to keep its own pools here, with a one-byte header in front of every block.
// The x64 system heap is 16-byte aligned and faster, and the debugging tools understand it.

#ifdef DEBUG_MEMORY_NAME
#	define	MEMORY_NAME_PARAM	, const char* /*_name*/
#else // DEBUG_MEMORY_NAME
#	define	MEMORY_NAME_PARAM
#endif // DEBUG_MEMORY_NAME

void*	xrMemory::mem_alloc		(size_t size MEMORY_NAME_PARAM)
{
	stat_calls++;
	return	malloc		(size);
}

void	xrMemory::mem_free		(void* P)
{
	stat_calls++;
	free				(P);
}

void*	xrMemory::mem_realloc	(void* P, size_t size MEMORY_NAME_PARAM)
{
	stat_calls++;
	return	realloc		(P,size);
}
