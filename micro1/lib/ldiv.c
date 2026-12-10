#include "long.h"

long __ldiv(long x, long y)
{
    union word n, d, r;
    int negative = 0;

    n.l = x;
    d.l = y;
    if (n.w.hi & 0x8000)
        __negate32(&n), negative = 1;
    if (d.w.hi & 0x8000)
        __negate32(&d), negative ^= 1;
    __udivmod32(&n, &d, &r);
    if (negative)
        __negate32(&n);
    return n.l;
}
