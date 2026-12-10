#include "long.h"

long __lumod(long x, long y)
{
    union word n, d, r;

    n.l = x;
    d.l = y;
    __udivmod32(&n, &d, &r);
    return r.l;
}
