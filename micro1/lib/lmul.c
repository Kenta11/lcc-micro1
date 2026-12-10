#include "long.h"

long __lmul(long x, long y)
{
    union word a, b, r;

    a.l = x;
    b.l = y;
    r.w.lo = r.w.hi = 0;
    while (b.w.lo | b.w.hi) {
        if (b.w.lo & 1) {
            r.w.lo += a.w.lo;
            r.w.hi += a.w.hi + (r.w.lo < a.w.lo);
        }
        a.w.hi = a.w.hi << 1 | a.w.lo >> 15;
        a.w.lo <<= 1;
        b.w.lo = b.w.lo >> 1 | b.w.hi << 15;
        b.w.hi >>= 1;
    }
    return r.l;
}
