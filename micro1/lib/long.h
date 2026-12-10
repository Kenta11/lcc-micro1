union word {
    long l;
    struct {
        unsigned lo, hi;
    } w;
};

void __udivmod32(union word *n, union word *d, union word *r);
void __negate32(union word *v);
