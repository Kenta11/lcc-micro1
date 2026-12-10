#include "long.h"

void __udivmod32(union word *n, union word *d, union word *r)
{
    unsigned qlo = n->w.lo, qhi = n->w.hi, rlo = 0, rhi = 0, carry;
    int i;

    for (i = 0; i < 32; i++) {
        carry = rhi >> 15;
        rhi = rhi << 1 | rlo >> 15;
        rlo = rlo << 1 | qhi >> 15;
        qhi = qhi << 1 | qlo >> 15;
        qlo <<= 1;
        if (carry || rhi > d->w.hi || rhi == d->w.hi && rlo >= d->w.lo) {
            rhi -= d->w.hi + (rlo < d->w.lo);
            rlo -= d->w.lo;
            qlo |= 1;
        }
    }
    n->w.lo = qlo;
    n->w.hi = qhi;
    r->w.lo = rlo;
    r->w.hi = rhi;
}
