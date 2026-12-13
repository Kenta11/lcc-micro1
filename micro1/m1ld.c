#include <glob.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum kind { TEXT, WORD, SPACE, LABEL, LDI, CALL, CALLR, JMP, BCC, REL };

typedef struct item {
    enum kind kind;
    int code;
    char *text, *expr;
    int reg, size, addr, longform;
    struct item *next;
} Item;

typedef struct symbol {
    char *name;
    Item *item;
    struct symbol *next;
} Symbol;

typedef struct unit {
    const char *path;
    Item *code, **codetail, *data, **datatail;
    Symbol *locals;
    char **globals;
    int nglobals, library, used;
    struct unit *next;
} Unit;

static Unit *units, **unittail = &units;
static const char *current;
static int image_end;
static struct absolute { char *name; int addr; } *absolutes;
static int nabsolutes;

static int findabsolute(const char *expr, size_t len)
{
    int i;
    for (i = 0; i < nabsolutes; i++)
        if (strlen(absolutes[i].name) == len && !strncmp(absolutes[i].name, expr, len))
            return i;
    return -1;
}

static void die(const char *what, const char *arg)
{
    fprintf(stderr, "m1ld: %s: %s %s\n", current ? current : "", what, arg);
    exit(1);
}

static void *alloc(size_t n)
{
    void *p = calloc(1, n);
    if (!p)
        die("out of memory", "");
    return p;
}

static char *copy(const char *s)
{
    return strcpy(alloc(strlen(s) + 1), s);
}

static Item *append(Item ***tail, enum kind kind, int size)
{
    Item *p = alloc(sizeof *p);
    p->kind = kind;
    p->size = size;
    **tail = p;
    *tail = &p->next;
    return p;
}

static int isnumber(const char *s)
{
    return isdigit((unsigned char)s[0]) || s[0] == '-' || s[0] == '\''
        || ((s[0] == 'X' || s[0] == 'O' || s[0] == 'B') && s[1] == '"');
}

static int number(const char *s)
{
    char *end;
    long v;
    int base = 10;

    if (s[0] == '\'') {
        if (!s[1] || !s[2])
            die("bad character constant", s);
        return (s[1] & 0xFF) << 8 | (s[2] & 0xFF);
    }
    if (s[1] == '"') {
        base = s[0] == 'X' ? 16 : s[0] == 'O' ? 8 : 2;
        s += 2;
    }
    v = strtol(s, &end, base);
    if (end == s || *end)
        die("bad number", s);
    return (int)v;
}

static int reg(const char *s)
{
    if (s[0] < '0' || s[0] > '3' || s[1])
        die("bad register", s);
    return s[0] - '0';
}

static const char *const branch[] = { "BP", "BZ", "BM", "BC", "BNP", "BNZ", "BNM", "BNC" };

static int branchcode(const char *mn)
{
    int i;
    for (i = 0; i < 8; i++)
        if (!strcmp(mn, branch[i]))
            return i;
    return -1;
}

static int relative(const char *mn, char *a, char *b, char *prefix, char **target)
{
    static const char *const plain[] = { "BDIS", "BI", "BSR" };
    static const char *const loaded[] = { "L", "ST", "LA" };
    int i;

    for (i = 0; i < 3; i++)
        if (!strcmp(mn, plain[i])) {
            if (!a)
                die("missing operand of", mn);
            sprintf(prefix, "%s", mn);
            *target = a;
            return 1;
        }
    for (i = 0; i < 3; i++)
        if (!strcmp(mn, loaded[i])) {
            if (!a || !b)
                die("missing operand of", mn);
            sprintf(prefix, "%s %d,", mn, reg(a));
            *target = b;
            return 1;
        }
    return 0;
}

static int ldisize(const char *expr)
{
    long v;

    if (!isnumber(expr))
        return 3;
    v = number(expr) & 0xFFFF;
    if (v <= 255)
        return 1;
    if (v >= 0xFF80)
        return 2;
    return 3;
}

static char *trim(char *s)
{
    char *e;

    if (!s)
        return s;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '\'')
        return s;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t'))
        *--e = 0;
    return s;
}

static void readabsolutes(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512], name[512], flag[8];
    unsigned addr;

    current = path;
    if (!f)
        die("cannot open", path);
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%x %511s %7s", &addr, name, flag) == 3 && !strcmp(flag, "g")) {
            absolutes = realloc(absolutes, (nabsolutes + 1) * sizeof *absolutes);
            absolutes[nabsolutes].name = copy(name);
            absolutes[nabsolutes++].addr = addr;
        }
    fclose(f);
    current = NULL;
}

static void readunit(const char *path, int library)
{
    FILE *f = fopen(path, "r");
    char line[4096];
    Unit *u = alloc(sizeof *u);
    Item ***tail;

    current = path;
    if (!f)
        die("cannot open", path);
    u->path = path;
    u->library = library;
    u->used = !library;
    u->codetail = &u->code;
    u->datatail = &u->data;
    tail = &u->codetail;
    while (fgets(line, sizeof line, f)) {
        char *mn, *a, *b, *p, *colon, *tg, *rest, prefix[16];

        for (p = line; *p && *p != ';' && *p != '\r' && *p != '\n'; p++)
            if (*p == '\'' && p[1] && p[2])
                p += 2;
        *p = 0;
        for (p = line; *p && *p != ' ' && *p != '\t' && *p != ':'; p++)
            ;
        colon = line[0] != ' ' && line[0] != '\t' && *p == ':' ? p : NULL;
        if (colon) {
            Symbol *sy = alloc(sizeof *sy);
            *colon = 0;
            sy->name = copy(line);
            sy->item = append(tail, LABEL, 0);
            sy->next = u->locals;
            u->locals = sy;
            memmove(line, colon + 1, strlen(colon + 1) + 1);
        }
        rest = copy(trim(line));
        mn = strtok(line, " \t");
        if (!mn)
            continue;
        a = trim(strtok(NULL, ","));
        b = trim(strtok(NULL, ","));
        if (!strcmp(mn, ".code"))
            tail = &u->codetail;
        else if (!strcmp(mn, ".data"))
            tail = &u->datatail;
        else if (!strcmp(mn, ".global")) {
            u->globals = realloc(u->globals, (u->nglobals + 1) * sizeof *u->globals);
            u->globals[u->nglobals++] = copy(a);
        } else if (!strcmp(mn, "DC"))
            append(tail, WORD, 1)->expr = copy(a);
        else if (!strcmp(mn, "DS"))
            append(tail, SPACE, number(a));
        else if (!strcmp(mn, "LDI")) {
            Item *it = append(tail, LDI, ldisize(b));
            it->reg = reg(a);
            it->expr = copy(b);
        } else if (!strcmp(mn, "CALL"))
            append(tail, CALL, 4)->expr = copy(a);
        else if (!strcmp(mn, "CALLR"))
            append(tail, CALLR, 2);
        else if (!strcmp(mn, "JMP") || !strcmp(mn, "B")) {
            if (!a)
                die("missing operand of", mn);
            append(tail, JMP, 1)->expr = copy(a);
        } else if (branchcode(mn) >= 0) {
            Item *it = append(tail, BCC, 1);
            it->code = branchcode(mn);
            it->expr = copy(a);
        } else if (relative(mn, a, b, prefix, &tg)) {
            Item *it = append(tail, REL, 1);
            it->text = copy(prefix);
            it->expr = copy(tg);
        } else
            append(tail, TEXT, 1)->text = rest;
    }
    fclose(f);
    *unittail = u;
    unittail = &u->next;
    current = NULL;
}

static Item *local(Unit *u, const char *name, size_t len)
{
    Symbol *s;
    for (s = u->locals; s; s = s->next)
        if (strlen(s->name) == len && !strncmp(s->name, name, len))
            return s->item;
    return NULL;
}

static int exports(Unit *u, const char *name, size_t len)
{
    int i;
    for (i = 0; i < u->nglobals; i++)
        if (strlen(u->globals[i]) == len && !strncmp(u->globals[i], name, len))
            return local(u, name, len) != NULL;
    return 0;
}

static size_t namelen(const char *expr)
{
    return strcspn(expr, "+-");
}

static Item *lookup(Unit *u, const char *expr)
{
    size_t len = namelen(expr);
    Item *p = local(u, expr, len);
    Unit *v;

    if (p)
        return p;
    for (v = units; v; v = v->next)
        if (v->used && exports(v, expr, len))
            return local(v, expr, len);
    return NULL;
}

static int offset(const char *s)
{
    char *end;
    int sum = 0;
    while (*s) {
        sum += (int)strtol(s, &end, 10);
        if (end == s)
            die("bad offset", s);
        s = end;
    }
    return sum;
}

static int value(Unit *u, const char *expr)
{
    Item *p;
    if (isnumber(expr))
        return number(expr) & 0xFFFF;
    p = lookup(u, expr);
    if (!p && !strcmp(expr, "__end"))
        return image_end;
    if (!p && findabsolute(expr, namelen(expr)) >= 0)
        return (absolutes[findabsolute(expr, namelen(expr))].addr + offset(expr + namelen(expr))) & 0xFFFF;
    if (!p)
        die("undefined symbol", expr);
    return (p->addr + offset(expr + namelen(expr))) & 0xFFFF;
}

static int target(Unit *u, const char *expr, int pc)
{
    return expr[0] == '*' ? pc + offset(expr + 1) : value(u, expr);
}

static void readdirectory(const char *dir)
{
    char *pattern = malloc(strlen(dir) + 5);
    glob_t found;
    size_t i;

    sprintf(pattern, "%s/*.s", dir);
    if (!glob(pattern, 0, NULL, &found)) {
        for (i = 0; i < found.gl_pathc; i++)
            readunit(strdup(found.gl_pathv[i]), 1);
        globfree(&found);
    }
    free(pattern);
}

static void select_library(void)
{
    int again = 1;
    while (again) {
        Unit *u, *v;
        again = 0;
        for (u = units; u; u = u->next) {
            Item *lists[2], *p;
            int i;
            if (!u->used)
                continue;
            lists[0] = u->code;
            lists[1] = u->data;
            for (i = 0; i < 2; i++)
                for (p = lists[i]; p; p = p->next) {
                    if (!p->expr || isnumber(p->expr) || p->expr[0] == '*')
                        continue;
                    if (lookup(u, p->expr) || findabsolute(p->expr, namelen(p->expr)) >= 0)
                        continue;
                    for (v = units; v; v = v->next)
                        if (!v->used && exports(v, p->expr, namelen(p->expr))) {
                            v->used = again = 1;
                            break;
                        }
                }
        }
    }
}

static int layout(int addr)
{
    Unit *u;
    int data;
    for (data = 0; data < 2; data++)
        for (u = units; u; u = u->next) {
            Item *p;
            if (!u->used)
                continue;
            for (p = data ? u->data : u->code; p; p = p->next) {
                p->addr = addr;
                addr += p->size;
            }
        }
    return addr;
}

static int relax(int start)
{
    int changed = 1, end = 0;
    while (changed) {
        Unit *u;
        changed = 0;
        end = layout(start);
        for (u = units; u; u = u->next) {
            Item *p;
            if (!u->used)
                continue;
            for (p = u->code; p; p = p->next) {
                Item *t;
                int d;
                if ((p->kind != JMP && p->kind != BCC) || p->longform || p->expr[0] == '*')
                    continue;
                t = lookup(u, p->expr);
                if (!t && findabsolute(p->expr, namelen(p->expr)) >= 0) {
                    p->longform = changed = 1;
                    p->size = p->kind == JMP ? 3 : 4;
                    continue;
                }
                if (!t)
                    die("undefined label", p->expr);
                d = t->addr - p->addr;
                if (d < -128 || d > 127) {
                    p->longform = changed = 1;
                    p->size = p->kind == JMP ? 3 : 4;
                }
            }
        }
    }
    return end;
}

static FILE *out, *relout;

/* with -r, the addresses of the words that hold an address inside the image */
static void relocate(Unit *u, const char *expr, int addr)
{
    if (!relout || isnumber(expr))
        return;
    if (expr[0] != '*' && !lookup(u, expr) && strcmp(expr, "__end"))
        return;                 /* an absolute symbol from -sym */
    fprintf(relout, "%04X\n", addr & 0xFFFF);
}

static int distance(int to, int from, const char *expr)
{
    int d = (to - from) & 0xFFFF;
    if (d >= 0x8000)
        d -= 0x10000;
    if (d < -128 || d > 127)
        die("target out of range", expr);
    return d;
}

static void emit(Unit *u, Item *p)
{
    int pc = p->addr, v;

    switch (p->kind) {
    case LABEL:
        break;
    case TEXT:
        fprintf(out, "\t%s\n", p->text);
        break;
    case SPACE:
        if (p->size)
            fprintf(out, "\tDS %d\n", p->size);
        break;
    case WORD:
        relocate(u, p->expr, pc);
        fprintf(out, "\tDC X\"%X\n", value(u, p->expr));
        break;
    case LDI:
        v = value(u, p->expr);
        if (p->size == 1)
            fprintf(out, "\tLC %d,%d\n", p->reg, v);
        else if (p->size == 2) {
            fprintf(out, "\tLC %d,0\n", p->reg);
            fprintf(out, "\tLEA %d,%d(%d)\n", p->reg, (v & 0xFF) - 256, p->reg);
        } else {
            relocate(u, p->expr, pc + 2);
            fprintf(out, "\tL %d,*+2\n\tB *+2\n\tDC X\"%X\n", p->reg, v);
        }
        break;
    case CALL:
        relocate(u, p->expr, pc + 3);
        fprintf(out, "\tL 2,*+3\n\tLA 1,*+3\n\tBIX 2,0\n\tDC X\"%X\n", value(u, p->expr));
        break;
    case CALLR:
        fprintf(out, "\tLA 1,*+2\n\tBIX 2,0\n");
        break;
    case REL:
        fprintf(out, "\t%s *%+d\n", p->text, distance(target(u, p->expr, pc), pc, p->expr));
        break;
    case JMP:
    case BCC:
        v = target(u, p->expr, pc);
        if (!p->longform)
            fprintf(out, "\t%s *%+d\n", p->kind == JMP ? "B" : branch[p->code], distance(v, pc, p->expr));
        else {
            relocate(u, p->expr, pc + (p->kind == BCC ? 3 : 2));
            if (p->kind == BCC)
                fprintf(out, "\t%s *+4\n", branch[p->code ^ 4]);
            fprintf(out, "\tL 1,*+2\n\tBIX 1,0\n\tDC X\"%X\n", v);
        }
        break;
    }
}

static int assemble(const char *source, const char *output)
{
    const char *tool = getenv("M1ASM");
    char *command;
    int status;

    if (!tool)
        tool = "rm1asm";
    command = alloc(strlen(tool) + strlen(source) + strlen(output) + 16);
    sprintf(command, "'%s' '%s' -o '%s'", tool, source, output);
    status = system(command);
    free(command);
    return status;
}

int main(int argc, char **argv)
{
    const char *output = "a.b", *map = NULL, *listing = NULL, *relocations = NULL;
    char temp[] = "/tmp/m1ldXXXXXX";
    int i, data, end, library = 0, start = 0x200, status;
    Unit *u;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc)
            output = argv[++i];
        else if (!strcmp(argv[i], "-m") && i + 1 < argc)
            map = argv[++i];
        else if (!strcmp(argv[i], "-sym") && i + 1 < argc)
            readabsolutes(argv[++i]);
        else if (!strcmp(argv[i], "-start") && i + 1 < argc)
            start = (int)strtol(argv[++i], NULL, 16);
        else if (!strcmp(argv[i], "-r") && i + 1 < argc)
            relocations = argv[++i];
        else if (!strcmp(argv[i], "-S") && i + 1 < argc)
            listing = argv[++i];
        else if (!strcmp(argv[i], "-libdir") && i + 1 < argc)
            readdirectory(argv[++i]);
        else if (!strcmp(argv[i], "-lib"))
            library = 1;
        else if (argv[i][0])
            readunit(argv[i], library);
    }
    for (u = units; u; u = u->next) {
        Unit *v;
        int k;
        for (k = 0; u->used && !u->library && k < u->nglobals; k++)
            for (v = units; v != u; v = v->next)
                if (!v->library && local(u, u->globals[k], strlen(u->globals[k]))
                    && exports(v, u->globals[k], strlen(u->globals[k])))
                    die("duplicate symbol", u->globals[k]);
    }
    select_library();
    end = image_end = relax(start);
    if (end > 0xFF00)
        die("program does not fit in memory", "");
    if (!listing) {
        int fd = mkstemp(temp);
        if (fd < 0)
            die("cannot create a temporary file", temp);
        close(fd);
        listing = temp;
    }
    out = fopen(listing, "w");
    if (!out)
        die("cannot write", listing);
    if (relocations && !(relout = fopen(relocations, "w")))
        die("cannot write", relocations);
    fprintf(out, "TITLE M1LD\n\tORG %X\n", start);
    for (data = 0; data < 2; data++)
        for (u = units; u; u = u->next) {
            Item *p;
            if (!u->used)
                continue;
            current = u->path;
            for (p = data ? u->data : u->code; p; p = p->next)
                emit(u, p);
        }
    fprintf(out, "END\n");
    fclose(out);
    if (relout)
        fclose(relout);
    current = NULL;
    status = assemble(listing, output);
    if (listing == temp)
        remove(temp);
    if (status)
        die("rm1asm failed", "");
    if (map) {
        FILE *m = fopen(map, "w");
        if (!m)
            die("cannot write", map);
        for (u = units; u; u = u->next) {
            Symbol *s;
            for (s = u->locals; u->used && s; s = s->next)
                if (s->name[0] != '$')
                    fprintf(m, "%04X %s %s\n", s->item->addr, s->name, exports(u, s->name, strlen(s->name)) ? "g" : "l");
        }
        fprintf(m, "%04X __end g\n", end);
        fclose(m);
    }
    return 0;
}
