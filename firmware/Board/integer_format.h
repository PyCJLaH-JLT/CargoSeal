#ifndef CS_INTEGER_FORMAT_H
#define CS_INTEGER_FORMAT_H
#include <stdarg.h>
#include <stddef.h>
int cs_vformat(char *out,size_t size,const char *format,va_list args);
int cs_format(char *out,size_t size,const char *format,...);
#endif
