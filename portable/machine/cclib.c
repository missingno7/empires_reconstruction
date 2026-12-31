/* cclib.c -- Turbo C 2.0 CC.LIB memory and numeric formatting operations.  See cclib.h for the mapping
 * rationale and docs/portable/funcs-inventory.md sec 6 for the full
 * call-site table this implements.
 */
#include "cclib.h"

/* ---- movmem / setmem --------------------------------------------------
 * CC.LIB's movmem handles overlap (it is literally memmove under a
 * swapped argument order); setmem is memset with dst/count swapped
 * relative to setmem's own (dst, n, val) order -- already matches memset's
 * (dst, val, n) once val/n are placed correctly below. */
void cc_movmem(const void *src, void *dst, dos_uint n)
{
    memmove(dst, src, n);
}

void cc_setmem(void *dst, dos_uint n, dos_char val)
{
    memset(dst, (unsigned char)val, n);
}

/* ---- itoa/ltoa/ultoa ---------------------------------------------------
 * Turbo C's non-ANSI itoa/ltoa/ultoa: lowercase digits for radix > 10;
 * '-' prefix only for itoa/ltoa's SIGNED negative value in radix 10 (every
 * other radix -- including a negative value in a non-10 radix -- formats
 * the value's raw bit pattern as unsigned, matching Turbo C's behaviour of
 * printing hex/octal/binary as the two's-complement bit pattern rather
 * than a signed magnitude).  ultoa's value is unsigned to begin with, so
 * it always takes the unsigned path.
 */
static const char DIGITS[] = "0123456789abcdefghijklmnopqrstuvwxyz";

static dos_char *format_unsigned(dos_ulong v, dos_char *buf, dos_int radix)
{
    dos_char tmp[34]; /* 32 bits in radix 2, +1 for safety, +1 NUL */
    int i = 0;
    dos_char *p = buf;

    if (v == 0) {
        tmp[i++] = '0';
    } else {
        while (v != 0) {
            tmp[i++] = (dos_char)DIGITS[v % (dos_ulong)radix];
            v /= (dos_ulong)radix;
        }
    }
    while (i > 0) {
        *p++ = tmp[--i];
    }
    *p = 0;
    return buf;
}

dos_char *cc_ultoa(dos_ulong value, dos_char *buf, dos_int radix)
{
    format_unsigned(value, buf, radix);
    return buf;
}

dos_char *cc_ltoa(dos_long value, dos_char *buf, dos_int radix)
{
    dos_char *p = buf;
    if (radix == 10 && value < 0) {
        *p++ = '-';
        /* -value as dos_ulong: safe even at LONG_MIN (magnitude does not
         * fit in a signed dos_long, but does fit in dos_ulong). */
        format_unsigned((dos_ulong)(0UL - (dos_ulong)value), p, radix);
    } else {
        format_unsigned((dos_ulong)value, buf, radix);
    }
    return buf;
}

dos_char *cc_itoa(dos_int value, dos_char *buf, dos_int radix)
{
    dos_char *p = buf;
    if (radix == 10 && value < 0) {
        /* Unsigned wraparound negation at 16 bits gives the correct
         * magnitude even at value == INT16_MIN (whose magnitude, 32768,
         * does not fit back in a signed 16-bit dos_int but does fit in
         * dos_uint) -- same trick used at 32 bits in cc_ltoa above. */
        dos_uint mag = (dos_uint)(0u - (dos_uint)value);
        *p++ = '-';
        format_unsigned((dos_ulong)mag, p, radix);
    } else {
        format_unsigned((dos_ulong)(dos_uint)value, buf, radix);
    }
    return buf;
}
