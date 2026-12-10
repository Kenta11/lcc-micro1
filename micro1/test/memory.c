#include <stdlib.h>
#include <string.h>
#include "check.h"

struct point { int x, y; };
struct rect { struct point a, b; char name[8]; };
struct node { int value; struct node *next; };
struct bits { unsigned a : 3; unsigned b : 5; int c : 4; unsigned d : 12; };
union u { int i; unsigned u; };

static int global[10] = { 1, 2, 3 };
static char text[] = "abc";
static char *words[] = { "one", "two", "three" };
static struct rect gr = { { 1, 2 }, { 3, 4 }, "box" };
static int *middle = &global[5];
static struct bits gb = { 5, 17, -3, 4000 };
static int matrix[7][11];

static struct point add(struct point a, struct point b)
{
    struct point r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    a.x = 999;
    return r;
}

static int area(struct rect r)
{
    return (r.b.x - r.a.x) * (r.b.y - r.a.y);
}

static int total(struct node *p)
{
    int s = 0;
    for (; p; p = p->next)
        s += p->value;
    return s;
}

int main(void)
{
    int local[300];
    int i, j, *p, *q;
    struct point a, b, c;
    struct node n1, n2, n3;
    struct rect r;
    struct bits f;
    union u u;
    char buf[32];
    struct big { int v[300]; } s, t;

    CHECK(global[0] == 1 && global[2] == 3 && global[3] == 0);
    CHECK(sizeof global / sizeof global[0] == 10);
    for (i = 0; i < 10; i++)
        global[i] = i * i;
    CHECK(*middle == 25 && middle[-2] == 9);
    p = global;
    q = global + 9;
    CHECK(q - p == 9 && *q == 81 && *(p + 3) == 9 && p < q);

    for (i = 0; i < 300; i++)
        local[i] = i;
    CHECK(local[0] == 0 && local[127] == 127 && local[128] == 128 && local[299] == 299);
    i = 250;
    CHECK(local[i] == 250 && &local[299] - &local[0] == 299);

    CHECK(strlen(text) == 3 && text[0] == 'a' && text[3] == 0);
    CHECK(strcmp(words[1], "two") == 0 && strcmp("abc", "abd") < 0);
    strcpy(buf, words[2]);
    CHECK(strcmp(buf, "three") == 0 && strlen(buf) == 5);
    memset(buf, 'z', 4);
    memcpy(buf + 4, "!", 2);
    CHECK(strcmp(buf, "zzzz!") == 0);

    a.x = 1; a.y = 2; b.x = 10; b.y = 20;
    c = add(a, b);
    CHECK(c.x == 11 && c.y == 22 && a.x == 1);
    CHECK(add(add(a, b), c).y == 44);
    r = gr;
    CHECK(area(r) == 4 && strcmp(r.name, "box") == 0);
    CHECK(sizeof(struct rect) == 12);

    n1.value = 1; n2.value = 2; n3.value = 3;
    n1.next = &n2; n2.next = &n3; n3.next = 0;
    CHECK(total(&n1) == 6 && n1.next->next->value == 3);

    CHECK(gb.a == 5 && gb.b == 17 && gb.c == -3 && gb.d == 4000);
    f.a = 7; f.b = 31; f.c = -8; f.d = 4095;
    CHECK(f.a == 7 && f.b == 31 && f.c == -8 && f.d == 4095);
    f.a++;
    f.b = 9;
    CHECK(f.a == 0 && f.b == 9 && f.c == -8);

    u.i = -1;
    CHECK(u.u == 65535u);

    for (i = 0; i < 7; i++)
        for (j = 0; j < 11; j++)
            matrix[i][j] = i * 100 + j;
    CHECK(matrix[6][10] == 610 && matrix[3][4] == 304);
    CHECK(sizeof matrix == 77);

    for (i = 0; i < 300; i++)
        s.v[i] = 3 * i;
    t = s;
    CHECK(t.v[0] == 0 && t.v[127] == 381 && t.v[128] == 384 && t.v[255] == 765 && t.v[299] == 897);
    return DONE();
}
