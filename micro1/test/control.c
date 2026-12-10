#include "check.h"

static int pick(int x)
{
    switch (x) {
    case 0: return 10;
    case 1: return 11;
    case 2: return 12;
    case 3: return 13;
    case 4: return 14;
    case 5: return 15;
    case 100: return 16;
    case -7: return 17;
    default: return -1;
    }
}

static int collatz(int n)
{
    int steps = 0;
    while (n != 1) {
        if (n & 1)
            n = 3 * n + 1;
        else
            n /= 2;
        steps++;
    }
    return steps;
}

int main(void)
{
    int i, j, s = 0;

    for (i = 0; i < 100; i++) {
        if (i % 2)
            continue;
        if (i > 80)
            break;
        s += i;
    }
    CHECK(s == 1640);
    i = 0;
    do
        i++;
    while (i < 10);
    CHECK(i == 10);
    for (i = s = 0; i < 10; i++)
        for (j = 0; j <= i; j++)
            s += j;
    CHECK(s == 165);
    CHECK(pick(0) == 10 && pick(3) == 13 && pick(5) == 15);
    CHECK(pick(100) == 16 && pick(-7) == 17 && pick(6) == -1 && pick(-1) == -1);
    CHECK(collatz(27) == 111);
    i = 0;
again:
    if (++i < 5)
        goto again;
    CHECK(i == 5);
    return DONE();
}
