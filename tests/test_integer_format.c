#include "../firmware/Board/integer_format.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    char a[256],b[256];
    for(unsigned n=0;n<10000;n+=17){
        int x=cs_format(a,sizeof a,"%lu/%ld/%u/%d/%02X/%s",(unsigned long)n,(long)-(int)n,n,-(int)n,n,"mode");
        int y=snprintf(b,sizeof b,"%lu/%ld/%u/%d/%02X/%s",(unsigned long)n,(long)-(int)n,n,-(int)n,n,"mode");
        assert(x==y && !strcmp(a,b));
    }
    assert(cs_format(a,sizeof a,"%ld/%lu",(long)INT_MIN,(unsigned long)UINT_MAX)>0);
    assert(!strcmp(a,"-2147483648/4294967295"));
    for(unsigned size=0;size<12;++size){
        memset(a,'!',sizeof a);memset(b,'!',sizeof b);
        assert(cs_format(a,size,"X%02X %s",255U,"test")==snprintf(b,size,"X%02X %s",255U,"test"));
        assert(!memcmp(a,b,sizeof a));
    }
    assert(cs_format(a,sizeof a,"%f",1.0)==-1);
    puts("integer formatting: libc-equivalent values and bounded writes passed");
}
