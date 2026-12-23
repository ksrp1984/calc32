#define _GNU_SOURCE
#include <locale.h>
#include <stdarg.h>
#include "windows.h"

static locale_t c_locale(void)
{
    static locale_t loc;
    if (!loc) loc = newlocale(LC_ALL_MASK, "C", (locale_t)0);
    return loc;
}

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
    locale_t old = uselocale(c_locale());
    int      n;

    fix_format(f, sizeof(f), fmt);
    va_start(ap, fmt);
    n = vsnprintf(dst, size, f, ap);
    va_end(ap);
    uselocale(old);
    if (n < 0) { n = 0; dst[0] = '\0'; }
    if ((size_t)n >= size) n = (int)size - 1;
    if (end) *end = dst + n;
    return n;
}

int compat_scanf(const char *src, const char *fmt, void *out)
{
    char     f[64];
    locale_t old = uselocale(c_locale());
    int      n;

    fix_format(f, sizeof(f), fmt);
    n = sscanf(src, f, out);
    uselocale(old);
    return n;
}
