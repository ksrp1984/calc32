/* printf and scanf with Microsoft formats for the original engine. The test programs run in the "C" locale. */
#define __USE_MINGW_ANSI_STDIO 1
#include <stdarg.h>
#include "windows.h"

/* %I64 -> %ll */
static void fix_format(char *out, size_t size, const char *in)
{
    size_t n = 0;
    while (*in && n + 3 < size) {
        if (!strncmp(in, "I64", 3)) { out[n++] = 'l'; out[n++] = 'l'; in += 3; }
        else out[n++] = *in++;
    }
    out[n] = '\0';
}

int compat_printf(char *dst, size_t size, char **end, const char *fmt, ...)
{
    char     f[64];
    va_list  ap;
    int      n;

    fix_format(f, sizeof(f), fmt);
    va_start(ap, fmt);
    n = vsnprintf(dst, size, f, ap);
    va_end(ap);
    if (n < 0) { n = 0; dst[0] = '\0'; }
    if ((size_t)n >= size) n = (int)size - 1;
    if (end) *end = dst + n;
    return n;
}

int compat_scanf(const char *src, const char *fmt, void *out)
{
    char     f[64];
    int      n;

    fix_format(f, sizeof(f), fmt);
    n = sscanf(src, f, out);
    return n;
}
