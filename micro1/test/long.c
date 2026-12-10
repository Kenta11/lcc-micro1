#include <stdarg.h>
#include "check.h"

volatile long a = 100000L, b = -7L, big = 2000000000L, zero;
volatile unsigned long u = 3000000000UL, m = 0xFFFFFFFFUL;
volatile int i = -2, n = 17;
static long table[3] = { 1L, -1L, 123456789L };
struct s { int tag; long value; };
static struct s gs = { 1, 70000L };

static long square(long x) { return x * x; }

static long total(int count, ...)
{
    va_list ap;
    long s = 0;
    va_start(ap, count);
    while (count--)
        s += va_arg(ap, long);
    return s;
}

static long fact(int k)
{
    return k < 2 ? 1L : k * fact(k - 1);
}

int main(void)
{
    long x;
    long *p = table;
    struct s ls;

    CHECK(sizeof(long) == 2);
    CHECK(a + b == 99993L);
    CHECK(a - b == 100007L);
    CHECK(zero - a == -100000L);
    CHECK(a * b == -700000L);
    CHECK(a / b == -14285L);
    CHECK(a % b == 5L);
    CHECK(u / 7 == 428571428UL);
    CHECK(u % 7 == 4UL);
    CHECK(m / u == 1UL);
    CHECK(-a == -100000L);
    CHECK(~a == -100001L);
    CHECK((a & 0xFFFFL) == 34464L);
    CHECK((a | 0x40000000L) == 0x400186A0L);
    CHECK((m ^ u) == 0x4D2FA1FFUL);
    CHECK(a << 5 == 3200000L);
    CHECK(big >> n == 15258L);
    CHECK(b >> 1 == -4L);
    CHECK(u >> 16 == 45776UL);
    CHECK((a << zero) == 100000L);
    CHECK(a > b && b < a && a >= a && a <= a && a != b && a == 100000L);
    CHECK(u > 1UL && u < m && !(m < u));
    CHECK(big > -big && -big < big);
    CHECK(zero == 0 && !zero && a && !(a == 0));
    x = i;
    CHECK(x == -2L);
    CHECK((long)(unsigned)i == 65534L);
    CHECK((int)a == -31072);
    CHECK(x + 65536L == 65534L);
    x = 65535L;
    x++;
    CHECK(x == 65536L);
    x--;
    CHECK(x == 65535L);
    x += a;
    x *= 3;
    x -= 5;
    x /= 2;
    CHECK(x == 248300L);
    CHECK(square(300L) == 90000L);
    CHECK(fact(12) == 479001600L);
    CHECK(total(3, a, b, 70000L) == 169993L);
    CHECK(p[0] == 1L && p[1] == -1L && p[2] == 123456789L && *(p + 2) - *p == 123456788L);
    ls = gs;
    ls.value += 1;
    CHECK(ls.tag == 1 && ls.value == 70001L);
    printf("%ld %ld %lu %lx %08lx\n", a, -2147483647L - 1, m, u, 255L);
    printf("%d %ld %d\n", 1, -1L, 2);
    return DONE();
}
