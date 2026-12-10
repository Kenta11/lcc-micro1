#include <stdarg.h>
#include "check.h"

static int fib(int n)
{
    return n < 2 ? n : fib(n - 1) + fib(n - 2);
}

static int deep(int n)
{
    return n == 0 ? 0 : 1 + deep(n - 1);
}

static int many(int a, int b, int c, int d, int e, int f)
{
    return a * 10000 + b * 1000 + c * 100 + d * 10 + e * 2 + f;
}

static int sum(int n, ...)
{
    va_list ap;
    int s = 0;
    va_start(ap, n);
    while (n--)
        s += va_arg(ap, int);
    va_end(ap);
    return s;
}

static int twice(int x) { return 2 * x; }
static int square(int x) { return x * x; }
static int apply(int (*f)(int), int x) { return f(x); }
static int (*table[])(int) = { twice, square };

static void swap(int *a, int *b)
{
    int t = *a;
    *a = *b;
    *b = t;
}

static int is_odd(int n);
static int is_even(int n) { return n == 0 ? 1 : is_odd(n - 1); }
static int is_odd(int n) { return n == 0 ? 0 : is_even(n - 1); }

static int counter(void)
{
    static int n;
    return ++n;
}

int main(void)
{
    int x = 3, y = 4, i;

    CHECK(fib(15) == 610);
    CHECK(deep(1000) == 1000);
    CHECK(many(1, 2, 3, 4, 5, 6) == 12356);
    CHECK(many(x - 2, fib(3), x, fib(4) + 1, y + 1, fib(6) - 2) == 12356);
    CHECK(sum(4, 1, 2, 3, 4) == 10);
    CHECK(sum(0) == 0);
    CHECK(sum(3, fib(10), fib(11), fib(12)) == 55 + 89 + 144);
    CHECK(apply(twice, 21) == 42);
    CHECK(apply(square, 9) == 81);
    for (i = 0; i < 2; i++)
        CHECK(table[i](6) == (i ? 36 : 12));
    CHECK(table[x - 2](table[0](x)) == 36);
    swap(&x, &y);
    CHECK(x == 4 && y == 3);
    CHECK(is_even(10) && is_odd(7));
    counter();
    counter();
    CHECK(counter() == 3);
    CHECK(fib(5) * fib(6) + fib(7) / fib(4) - fib(8) % fib(5) == 5 * 8 + 4 - 1);
    CHECK(twice(x) + square(y) * twice(square(x)) == 8 + 9 * 32);
    return DONE();
}
