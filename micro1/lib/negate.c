#include "long.h"

void __negate32(union word *v)
{
    v->w.lo = 0u - v->w.lo;
    v->w.hi = ~v->w.hi + (v->w.lo == 0);
}
