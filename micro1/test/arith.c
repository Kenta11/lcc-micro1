#include <limits.h>
#include "check.h"

volatile int a = 1234, b = -56, zero, one = 1, big = 30000, small = -30000;
volatile unsigned u = 50000u, v = 7, w = 40000u;

int main(void)
{
    CHECK(sizeof(int) == 1 && sizeof(char) == 1 && sizeof(int *) == 1);
    CHECK(CHAR_BIT == 16);
    CHECK(a + b == 1178);
    CHECK(a - b == 1290);
    CHECK(b - a == -1290);
    CHECK(a * 3 == 3702);
    CHECK(a * b == -3568);
    CHECK(a / b == -22);
    CHECK(a % b == 2);
    CHECK(b / 5 == -11);
    CHECK(b % 5 == -1);
    CHECK(u / v == 7142);
    CHECK(u % v == 6);
    CHECK(u / w == 1);
    CHECK(u % w == 10000);
    CHECK(w / u == 0);
    CHECK(w % u == 40000u);
    CHECK(u / 2 == 25000);
    CHECK((u & 0xff) == 0x50);
    CHECK((u | v) == 50007u);
    CHECK((u ^ 0xffff) == 15535);
    CHECK(~a == -1235);
    CHECK(-a == -1234);
    CHECK(a << 3 == 9872);
    CHECK(b >> 2 == -14);
    CHECK(u >> 3 == 6250);
    CHECK(one << v == 128);
    CHECK(b >> v == -1);
    CHECK(u >> v == 390);
    CHECK((a << zero) == 1234);

    CHECK(big > small);
    CHECK(small < big);
    CHECK(!(big < small));
    CHECK(big >= big && big <= big);
    CHECK(u > w && w < u);
    CHECK(b < 0 && b <= 0 && !(b > 0) && !(b >= 0));
    CHECK(a > 0 && a >= 0 && !(a < 0));
    CHECK(zero >= 0 && zero <= 0 && !(zero > 0));
    CHECK(u > 0 && !(u <= 0));
    CHECK(a > 1233 && a < 1235 && b < -55 && b > -57);
    CHECK(a == 1234 && a != b);

    {
        int x = a;
        x += 6;
        x -= 40;
        x *= 3;
        x /= 4;
        x %= 100;
        x <<= 4;
        x >>= 1;
        CHECK(x == 0);
        x = 10;
        CHECK(x++ == 10 && x == 11);
        CHECK(++x == 12);
        CHECK(x-- == 12 && --x == 10);
        CHECK((x > 5 ? x : -x) == 10);
        CHECK((x, x + 1) == 11);
        CHECK((!x) == 0 && (!zero) == 1);
        CHECK((x && zero) == 0 && (x || zero) == 1);
    }
    return DONE();
}
