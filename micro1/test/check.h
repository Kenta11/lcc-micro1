#include <stdio.h>

static int failures;

#define CHECK(c) do { if (!(c)) failures++, printf("line %d failed\n", __LINE__); } while (0)
#define DONE() (printf("done, %d failures\n", failures), 0)
