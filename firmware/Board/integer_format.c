#include "integer_format.h"
#include <stdint.h>
static void put(char *out,size_t size,size_t *used,char c)
{ if(*used+1<size)out[*used]=c;++*used; }
int cs_vformat(char *out,size_t size,const char *format,va_list args)
{
    size_t used=0;
    while(*format){
        if(*format!='%'){put(out,size,&used,*format++);continue;}
        ++format;
        unsigned width=0;char pad=' ';
        if(*format=='0'){pad='0';++format;}
        while(*format>='0' && *format<='9')width=width*10U+(unsigned)(*format++-'0');
        int lng=*format=='l';if(lng)++format;
        char kind=*format++;uint32_t n;
        if(kind=='s'){
            const char *s=va_arg(args,const char *);
            while(*s)put(out,size,&used,*s++);
            continue;
        }
        if(kind=='%'){put(out,size,&used,'%');continue;}
        if(kind=='d'){
            int32_t v=lng?(int32_t)va_arg(args,long):(int32_t)va_arg(args,int);
            n=(uint32_t)v;
            if(v<0){put(out,size,&used,'-');n=0U-n;if(width)--width;}
        }else if(kind=='u' || kind=='X')n=lng?(uint32_t)va_arg(args,unsigned long):va_arg(args,unsigned);
        else {if(size)out[used<size?used:size-1]=0;return -1;}
        char reverse[10];unsigned digits=0,base=kind=='X'?16:10;
        do {reverse[digits++]="0123456789ABCDEF"[n%base];n/=base;}while(n);
        while(width>digits){put(out,size,&used,pad);--width;}
        while(digits)put(out,size,&used,reverse[--digits]);
    }
    if(size)out[used<size?used:size-1]=0;
    return (int)used;
}
int cs_format(char *out,size_t size,const char *format,...)
{
    va_list args;va_start(args,format);
    int n=cs_vformat(out,size,format,args);va_end(args);return n;
}
