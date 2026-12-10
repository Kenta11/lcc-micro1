#include <stdio.h>
#include "check.h"

struct v { int a[5]; long b; };

static int table[7] = { 1, 2, 3, 4, 5, 6, 7 };

static struct v make(int seed)
{
    struct v r;
    int i;
    for (i = 0; i < 5; i++)
        r.a[i] = seed + i;
    r.b = seed * 100000L;
    return r;
}

static long weigh(struct v x, long k)
{
    x.a[0] += 1;
    return x.a[0] + x.a[4] + x.b + k;
}

static long far_return(int n)
{
    long total = 0;
    int i;
    for (i = 0; i < n; i++) {
        total += table[0] * (long)i; if (total < 0) return -1L;
        total += table[1] * (long)i; if (total < 0) return -1L;
        total += table[2] * (long)i; if (total < 0) return -1L;
        total += table[3] * (long)i; if (total < 0) return -1L;
        total += table[4] * (long)i; if (total < 0) return -1L;
        total += table[5] * (long)i; if (total < 0) return -1L;
        total += table[6] * (long)i; if (total < 0) return -1L;
        total += table[0] * (long)i; if (total < 0) return -1L;
        total += table[1] * (long)i; if (total < 0) return -1L;
        total += table[2] * (long)i; if (total < 0) return -1L;
        total += table[3] * (long)i; if (total < 0) return -1L;
        total += table[4] * (long)i; if (total < 0) return -1L;
        total += table[5] * (long)i; if (total < 0) return -1L;
        total += table[6] * (long)i; if (total < 0) return -1L;
        total += table[0] * (long)i; if (total < 0) return -1L;
        total += table[1] * (long)i; if (total < 0) return -1L;
        total += table[2] * (long)i; if (total < 0) return -1L;
        total += table[3] * (long)i; if (total < 0) return -1L;
        total += table[4] * (long)i; if (total < 0) return -1L;
        total += table[5] * (long)i; if (total < 0) return -1L;
        total += table[6] * (long)i; if (total < 0) return -1L;
        total += table[0] * (long)i; if (total < 0) return -1L;
        total += table[1] * (long)i; if (total < 0) return -1L;
        total += table[2] * (long)i; if (total < 0) return -1L;
        total += table[3] * (long)i; if (total < 0) return -1L;
        total += table[4] * (long)i; if (total < 0) return -1L;
        total += table[5] * (long)i; if (total < 0) return -1L;
        total += table[6] * (long)i; if (total < 0) return -1L;
        total += table[0] * (long)i; if (total < 0) return -1L;
        total += table[1] * (long)i; if (total < 0) return -1L;
        total += table[2] * (long)i; if (total < 0) return -1L;
        total += table[3] * (long)i; if (total < 0) return -1L;
        total += table[4] * (long)i; if (total < 0) return -1L;
        total += table[5] * (long)i; if (total < 0) return -1L;
        total += table[6] * (long)i; if (total < 0) return -1L;
        total += table[0] * (long)i; if (total < 0) return -1L;
        total += table[1] * (long)i; if (total < 0) return -1L;
        total += table[2] * (long)i; if (total < 0) return -1L;
        total += table[3] * (long)i; if (total < 0) return -1L;
        total += table[4] * (long)i; if (total < 0) return -1L;
    }
    return total + 100000L;
}

static int frame(int p, long q)
{
    int pad[200];
    long wide[100];
    int i, deep;
    for (i = 0; i < 200; i++)
        pad[i] = i;
    for (i = 0; i < 100; i++)
        wide[i] = i * 1000L;
    deep = pad[199] + p + (int)q;
    CHECK(wide[99] == 99000L && wide[50] - wide[49] == 1000L);
    return deep;
}

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int (*ops[2])(int, int) = { add, sub };

int main(void)
{
    struct v x = make(3), y;
    int i, c, lines = 0, chars = 0;

    y = x;
    CHECK(y.a[4] == 7 && y.b == 300000L);
    CHECK(weigh(y, 5L) == 4 + 7 + 300000L + 5);
    CHECK(y.a[0] == 3);
    CHECK(make(9).a[2] == 11);
    CHECK(far_return(0) == 100000L);
    CHECK(far_return(3) == 100000L + 3 * 155L);
    CHECK(frame(1, 2L) == 202);
    for (i = 0; i < 2; i++)
        printf("%d\n", (*ops[i])(10, 3));
    while ((c = getchar()) != EOF) {
        putchar(c);
        chars++;
        if (c == '\n')
            lines++;
    }
    CHECK(chars == 8 && lines == 2);
    return DONE();
}
