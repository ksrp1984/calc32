/* A minimal strsafe.h replacement: Wine headers lack these functions. UNICODE only. */
#ifndef CALC_COMPAT_STRSAFE_H
#define CALC_COMPAT_STRSAFE_H
#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#define STRSAFE_FILL_ON_FAILURE       0x00000400
#ifndef STRSAFE_E_INSUFFICIENT_BUFFER
#define STRSAFE_E_INSUFFICIENT_BUFFER ((HRESULT)0x8007007AL)
#endif

static inline HRESULT compat_vprintf(WCHAR *dst, size_t cch, WCHAR **end, size_t *left,
                                     DWORD flags, const WCHAR *fmt, va_list ap)
{
    int n;
    HRESULT hr = S_OK;

    if (!cch) return E_INVALIDARG;
    n = _vsnwprintf(dst, cch, fmt, ap);
    if (n < 0 || (size_t)n >= cch) {
        hr = STRSAFE_E_INSUFFICIENT_BUFFER;
        n = (int)cch - 1;
        if (flags & STRSAFE_FILL_ON_FAILURE) {
            memset(dst, flags & 0xff, cch * sizeof(WCHAR));
            n = (flags & 0xff) ? (int)cch - 1 : 0;
        }
    }
    dst[n] = 0;
    if (end)  *end  = dst + n;
    if (left) *left = cch - n;
    return hr;
}

static inline HRESULT WINAPIV compat_printf(WCHAR *dst, size_t cch, WCHAR **end, size_t *left,
                                    DWORD flags, const WCHAR *fmt, ...)
{
    va_list ap;
    HRESULT hr;
    va_start(ap, fmt);
    hr = compat_vprintf(dst, cch, end, left, flags, fmt, ap);
    va_end(ap);
    return hr;
}

static inline HRESULT compat_cat(WCHAR *dst, size_t cch, const WCHAR *src)
{
    size_t n = lstrlenW(dst);
    if (n >= cch) return E_INVALIDARG;
    return compat_printf(dst + n, cch - n, NULL, NULL, 0, L"%s", src);
}

#define CCH(cb) ((cb) / sizeof(WCHAR))
#define StringCchPrintf(d, n, ...)             compat_printf(d, n, NULL, NULL, 0, __VA_ARGS__)
#define StringCchPrintfEx(d, n, e, r, f, ...)  compat_printf(d, n, e, r, f, __VA_ARGS__)
#define StringCbPrintf(d, n, ...)              compat_printf(d, CCH(n), NULL, NULL, 0, __VA_ARGS__)
#define StringCbPrintfEx(d, n, e, r, f, ...)   compat_printf(d, CCH(n), e, r, f, __VA_ARGS__)
#define StringCbCopy(d, n, s)                  compat_printf(d, CCH(n), NULL, NULL, 0, L"%s", s)
#define StringCbCopyEx(d, n, s, e, r, f)       compat_printf(d, CCH(n), e, r, f, L"%s", s)
#define StringCbCat(d, n, s)                   compat_cat(d, CCH(n), s)
#define StringCchCopy(d, n, s)                 compat_printf(d, n, NULL, NULL, 0, L"%s", s)
#define StringCchCat(d, n, s)                  compat_cat(d, n, s)
#endif
