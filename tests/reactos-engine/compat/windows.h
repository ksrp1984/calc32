/*
 * A minimal stand-in for Win32: only what the original ReactOS engine needs,
 * so that it builds on every system. The program itself does not use it.
 */
#ifndef CALC_COMPAT_WINDOWS_H
#define CALC_COMPAT_WINDOWS_H
#include <limits.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "calc_core.h"

/* long is always 32-bit on Win32, but not on 64-bit Linux */
#undef  ULONG_MAX
#define ULONG_MAX 0xffffffffU
#undef  _UI64_MAX
#define _UI64_MAX 0xffffffffffffffffULL

#ifndef _MSC_VER
#define __int64 long long
#endif
typedef long long          INT64;
typedef unsigned long long UINT64;
typedef unsigned int       DWORD, UINT;
typedef unsigned short     WORD;
typedef unsigned char      BYTE;
typedef int                BOOL, HRESULT;
typedef char               CHAR, TCHAR;
typedef wchar_t            WCHAR;
typedef const char        *LPCSTR;
typedef const wchar_t     *LPCWSTR;
typedef intptr_t           INT_PTR, LPARAM;
typedef uintptr_t          WPARAM;
typedef struct { int left, top, right, bottom; } RECT;
typedef void *HWND, *HICON, *HINSTANCE, *HDC, *HTHEME, *HHOOK;
#define WINAPI
#define CALLBACK
#define TRUE  1
#define FALSE 0
#define WM_APP 0x8000
#define _T(x) x
#define _tcschr strchr
#define _finite(x) isfinite(x)
#define _isnan(x)  isnan(x)

/* A double outside the 64-bit range gives this on x86, where golden.txt was recorded; on ARM a plain cast differs */
#define DBL2INT64(x) ((x) >= -9223372036854775808.0 && (x) < 9223372036854775808.0 ? (long long)(x) : LLONG_MIN)

#ifdef __cplusplus
extern "C" {
#endif
int compat_printf(char *dst, size_t size, char **end, const char *fmt, ...);
int compat_scanf(const char *src, const char *fmt, void *out);
#ifdef __cplusplus
}
#endif
#define StringCchPrintf(d, n, ...)            compat_printf(d, n, NULL, __VA_ARGS__)
#define StringCchPrintfEx(d, n, e, r, f, ...) compat_printf(d, n, e, __VA_ARGS__)
#define _stscanf(s, f, p)                     compat_scanf(s, f, p)
/* The only thing the engine asks the window for: the number of items in the statistics list */
#define LB_GETCOUNT 0
#define SendDlgItemMessage(w, id, msg, a, b)  calc_stat_count()
#endif
