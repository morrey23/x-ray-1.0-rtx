#include "stdafx.h"
#pragma hdrstop

#include "cpuid.h"


int _cpuid (_processor_info *pinfo)
{
	_processor_info&	P	= *pinfo;
	strcpy_s				(P.v_name,		"AuthenticAMD");
	strcpy_s				(P.model_name,	"AMD64 family");
	P.family			=	8;
	P.model				=	8;
	P.stepping			=	0;
	P.feature			=	_CPU_FEATURE_SSE | _CPU_FEATURE_SSE2;
	P.os_support		=	_CPU_FEATURE_SSE | _CPU_FEATURE_SSE2;
	return P.feature;
}

