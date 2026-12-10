#ifndef _STDDEF_H
#define _STDDEF_H

#define NULL ((void *)0)
#define offsetof(type, member) ((size_t)&((type *)0)->member)

typedef unsigned size_t;
typedef int ptrdiff_t;

#endif
