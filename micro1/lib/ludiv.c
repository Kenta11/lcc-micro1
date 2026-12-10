#include "long.h"

long __ludiv(long x, long y)
{
    union word n, d, r;

    n.l = x;
    d.l = y;
    __udivmod32(&n, &d, &r);
    return n.l;
}
