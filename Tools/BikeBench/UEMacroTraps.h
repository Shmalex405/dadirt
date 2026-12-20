// Force-included by bench.py into every standalone bench build. Inside the
// game the bike library is compiled with Unreal's shared PCH force-included,
// which defines these global macros; a library identifier with one of these
// names compiles fine standalone and then breaks the game build. Defining them
// here makes the standalone build fail the same way, early.
#pragma once
#define PI (3.1415926535897932f)
#define HALF_PI (1.57079632679f)
#define TWO_PI (6.28318530718f)
#define SMALL_NUMBER (1.e-8f)
#define KINDA_SMALL_NUMBER (1.e-4f)
#define BIG_NUMBER (3.4e+38f)
#define DELTA (0.00001f)
#define INDEX_NONE (-1)
#define check(expr) ((void)(expr))
#define checkf(expr, ...) ((void)(expr))
#define verify(expr) ((void)(expr))
#define ensure(expr) (!!(expr))
#define TEXT(x) L##x
#define UE_LOG(...)
#define FORCEINLINE __forceinline
#define TCHAR wchar_t
#define MAX_flt (3.402823466e+38F)
#define MIN_flt (1.175494351e-38F)
#define MAX_int32 (2147483647)
#define EULERS_NUMBER (2.71828182845904523536f)
#define FLOAT_NORMAL_THRESH (0.0001f)
#define THRESH_POINT_ON_PLANE (0.10f)
#define UE_PI (3.1415926535897932f)
#define UE_SMALL_NUMBER (1.e-8f)
#define UE_KINDA_SMALL_NUMBER (1.e-4f)
