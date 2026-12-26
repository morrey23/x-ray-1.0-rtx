#pragma once
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>
#include <float.h>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <functional>
#define ICN __declspec(noinline)
#define IC inline
#define ICF __forceinline
#define XRCORE_API
#define VERIFY(x) (void)0
#define VERIFY2(x,y) (void)0
#define VERIFY3(x,y,z) (void)0
#define R_ASSERT(x) (void)0
#define _FM_EXT
template <class T> using xr_vector = std::vector<T>;
template <class K, class V> using xr_map = std::map<K,V>;
#pragma warning(disable:4995 4996 4244 4305 4201 4100 4005)
#include "SOURCES/xrCore/vector.h"
typedef std::string shared_str;
struct SDevice { u32 dwTimeGlobal, dwFrame; float fTimeDelta; Fvector vCameraPosition; }; extern SDevice Device;
inline void Msg(char const* f, ...) { va_list a; va_start(a,f); vprintf(f,a); printf("\n"); va_end(a); }
typedef void (*BoneCallback)(class CBoneInstance*);
enum { bctCustom = 1 };
