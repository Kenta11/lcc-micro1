#ifndef _STDARG_H
#define _STDARG_H

typedef int *va_list;

#define va_start(ap, last) ((ap) = (int *)&(last) + sizeof(last))
#define va_arg(ap, type) (*(type *)(((ap) += sizeof(type)) - sizeof(type)))
#define va_end(ap) ((void)0)

#endif
