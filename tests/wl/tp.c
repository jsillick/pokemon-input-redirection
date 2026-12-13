#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32; typedef volatile u32 vu32;
#define BIT(n) (1u<<(n))
static u32 valueBits,isSdk5=1; static int enterCriticalSection(void){return 0;} static void leaveCriticalSection(int x){}
#include "tp_native.h"
static u32 dsrTouched(void){return 0;}
int main(void){ const char*g[]={"D","P","PL","HG","SS","B","W","B2","W2"};
 for(int k=0;k<9;k++){char n[20];sprintf(n,"%s.arm7",g[k]);FILE*f=fopen(n,"rb");static u32 b[50000];int s=fread(b,1,sizeof b,f)/4;int c=0;for(int i=0;i<s-16;i++)if(dsrTpPatchAt(&b[i])){c++;printf("%s found at %x orig %08x %08x %08x\n",g[k],i*4,dsrTpOriginal[0],dsrTpOriginal[1],dsrTpOriginal[2]);}printf(" matches %d\n",c);}
 u8 cal[12]; u16 r[]={0x2DF,0x32C,0,0xD3B,0xCE7,0}; memcpy(cal,r,12); cal[4]=32;cal[5]=32;cal[10]=224;cal[11]=160;
 int me=0; for(int x=4;x<252;x+=3)for(int y=4;y<188;y+=3){ u32 t=1u<<24|((y*4096+2048)/192)<<12|((x*4096+2048)/256); u32 d=dsrTpConvert(t,cal);
  double px=32+(double)((int)(d&0xFFF)-0x2DF)*192/(0xD3B-0x2DF), py=32+(double)((int)(d>>12&0xFFF)-0x32C)*128/(0xCE7-0x32C); int e=abs((int)px-x),e2=abs((int)py-y); if(e>me)me=e; if(e2>me)me=e2; if(d>>24!=1)puts("bad");}
 printf("max error %d px\n",me);}
