typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef int s32; typedef volatile u32 vu32; typedef volatile u8 vu8; typedef _Bool bool;
#define true 1
#define false 0
#define NULL ((void*)0)
static u32 dsrFrame=0, valueBits=1; enum{isSdk5=1}; static int enterCriticalSection(void){return 0;} static void leaveCriticalSection(int x){}
#include "wl_native.h"
static int sc(int n,int a,int b,int c,int d,int e,int f){int r; register int rbp asm("edi")=e; 
 asm volatile("push %%ebp; mov %7,%%ebp; int $0x80; pop %%ebp":"=a"(r):"a"(n),"b"(a),"c"(b),"d"(c),"S"(d),"D"(e),"m"(f):"memory"); return r;}
static int map(u32 a,u32 s){return sc(192,a,s,3,0x32,-1,0);}
static void pr(const char*s){int n=0;while(s[n])n++;sc(4,1,(int)s,n,0,0,0);}
static void hx(const char*s,u32 v){pr(s);char b[10];for(int i=0;i<8;i++)b[i]="0123456789ABCDEF"[v>>(28-4*i)&15];b[8]='\n';b[9]=0;pr(b);}
static void ld(const char*f,u32 a){int fd=sc(5,(int)f,0,0,0,0,0);sc(3,fd,a,0x1b000,0,0,0);sc(6,fd,0,0,0,0,0);}
static void*q; static u32 fr(void*qq,void*m,u32 b){for(int i=0;i<10&&dsrWlPending;i++){dsrFrame++;dsrWlVBlank();} *(void**)m=q; return 1;}
static u32 fs(void*qq,void*m,u32 b){q=m;return 1;}
static u16 m[400];
static u16* cmd(int c,int n,int size){m[6]=c;m[7]=n;m[8+n]=c;m[9+n]=size;for(int i=2;i<size+2;i++)m[8+n+i]=0xAAAA;u16*r=dsrWlRequest(m);return r+8+n;}
void _start(void){
 const char*g[]={"D.ext","HG.ext"};
 map(0x037C0000,0x1C000);map(0x02FE0000,0x1B000);map(0x037F8000,0x18000);map(0x06000000,0x40000);map(0x04000000,0x1000);
 for(int k=0;k<2;k++){
  for(u32 a=0x037C0000;a<0x037DC000;a+=4)*(u32*)a=0;
  pr(g[k]);pr("\n"); ld(g[k],0x037C00DC); dsrWl.entry=0; dsrWlPatch();
  hx(" entry ",dsrWl.entry);hx(" send ",(u32)dsrWlSend);hx(" recv ",(u32)dsrWlReceive);hx(" queue ",(u32)dsrWlQueue);hx(" w0 ",((u32*)dsrWl.entry)[0]);
  // game loads: patched copy, then an original one
  for(u32 i=0;i<0x1a000;i+=4)*(u32*)(0x06000000+i)=*(u32*)(0x037C00DC+i);
  *(vu8*)0x04000240=3; u32 p=dsrWl.patches; dsrWlCheck(); hx(" copy: checked ",dsrWlVramChecked);hx(" new patches ",dsrWl.patches-p);
  *(vu8*)0x04000240=0; dsrWlCheck(); ld(g[k],0x06000000); *(vu8*)0x04000240=3; dsrWlCheck(); hx(" original: entry ",dsrWl.entry);hx(" new patches ",dsrWl.patches-p);hx(" send ",(u32)dsrWlSend);hx(" queue ",(u32)dsrWlQueue);
 *(vu8*)0x04000240=0; dsrWlCheck();
 }
 for(u32 a=0x037C0000;a<0x037DC000;a+=4)*(u32*)a=0; {int fd=sc(5,(int)"B.ext",0,0,0,0,0);sc(3,fd,0x02FE0000,0x1750C,0,0,0);sc(6,fd,0,0,0,0,0);} dsrWl.entry=0; dsrWlPatch(); pr("B.ext\n");hx(" entry ",dsrWl.entry);hx(" send ",(u32)dsrWlSend);hx(" recv ",(u32)dsrWlReceive);hx(" queue ",(u32)dsrWlQueue); dsrWlSend=fs;dsrWlReceive=fr; u16*a;
 a=cmd(0x304,0,1);hx("restart ",a[2]);a=cmd(0x302,0,1);hx("idle ",a[2]);a=cmd(0x308,0,2);hx("state ",a[3]);
 a=cmd(0x283,0,3);hx("chan ",a[3]);m[14]=2;a=cmd(0x200,72,1);hx("setall ",a[2]);a=cmd(0x284,0,2);hx("mode ",a[3]);
 a=cmd(0x303,0,1);a=cmd(0x308,0,2);hx("state ",a[3]); m[37]=100; u32 f=dsrFrame; a=cmd(2,31,100);hx("scan ",a[2]);hx(" found ",a[4]);hx(" frames ",dsrFrame-f);hx("scans ",dsrWl.scans);
 sc(1,0,0,0,0,0,0);
}
