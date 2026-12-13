#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

char *suffixes[] = { ".c", ".i", ".s", ".o", ".b", 0 };
char inputs[256] = "";
char *cpp[] = { "cpp", "-D__MICRO1__", "-D__STDC__=1", "$1", "$2", "$3", 0 };
char *include[] = { "", "", 0 };
char *com[] = { "rcc", "-target=micro1", "$1", "$2", "$3", 0 };
char *as[] = { "/bin/cp", "$1", "$2", "$3", 0 };
char *ld[] = {
    "m1ld", "-o", "$3", "crt0.s", "$1", "$2",
    "-libdir", "runtime", "-libdir", "libc",
    0 };

static char root[4096];
static int nostartfiles;

static char *join(const char *a, const char *b, const char *c)
{
    char *s = malloc(strlen(a) + strlen(b) + strlen(c) + 1);

    strcpy(s, a);
    strcat(s, b);
    strcat(s, c);
    return s;
}

static void sysroot(const char *dir)
{
    include[1] = join("-I", dir, "/include");
    ld[3] = nostartfiles ? "" : join(dir, "/lib/crt0.s", "");
    ld[9] = join(dir, "/lib", "");
}

static void locate(void)
{
    char *p;
    int i, n = readlink("/proc/self/exe", root, sizeof root - 1);

    if (n < 0) {
        perror("/proc/self/exe");
        exit(1);
    }
    root[n] = 0;
    for (i = 0; i < 2; i++)
        if ((p = strrchr(root, '/')) != NULL)
            *p = 0;
    cpp[0] = join(root, "/lib/lcc/micro1/", "cpp");
    com[0] = join(root, "/lib/lcc/micro1/", "rcc");
    include[0] = join("-I", root, "/lib/lcc/micro1/include");
    ld[0] = join(root, "/bin/", "m1ld");
    ld[7] = join(root, "/lib/lcc/micro1/", "lib");
    sysroot(join(root, "/lib/micro1", ""));
}

int option(char *arg)
{
    if (strcmp(arg, "-init") == 0)
        locate();
    else if (strcmp(arg, "-nostartfiles") == 0) {
        nostartfiles = 1;
        ld[3] = "";             /* m1ld skips empty arguments */
    } else if (strncmp(arg, "--sysroot=", 10) == 0)
        sysroot(arg + 10);
    else
        return 0;
    return 1;
}
