#!/usr/bin/env python3
"""Generate kernel.c: hashes results and defined flags of many instructions."""
CF,PF,AF,ZF,SF,OF=1,4,16,64,128,2048
ALL=CF|PF|AF|ZF|SF|OF; LOGIC=ALL&~AF
o=[]
T=[]
def two(name,flags,uses_cf=False,sizes=(32,16,8)):
    for s in sizes:
        r={32:('l','%0','%1'),16:('w','%w0','%w1'),8:('b','%b0','%b1')}[s]
        fn=f"t_{name}{s}"
        o.append(f'''static void {fn}(void){{ for(int i=0;i<LOOPS;i++){{ u32 a=rnd(),b=rnd(),f; u32 c=rnd()&1;
  __asm__ volatile("btl $0,%3; {name}{r[0]} {r[2]},{r[1]}; pushfl; popl %2":"+q"(a),"+q"(b),"=&r"(f):"r"(c):"cc","memory"); H(a);H(b);H(f&{flags}); }} }}''')
        T.append((f"{name}{s}",fn))
def one(name,flags,sizes=(32,16,8)):
    for s in sizes:
        r={32:('l','%0'),16:('w','%w0'),8:('b','%b0')}[s]; fn=f"t_{name}{s}"
        o.append(f'''static void {fn}(void){{ for(int i=0;i<LOOPS;i++){{ u32 a=rnd(),f; u32 c=rnd()&1;
  __asm__ volatile("btl $0,%2; {name}{r[0]} {r[1]}; pushfl; popl %1":"+q"(a),"=&r"(f):"r"(c):"cc"); H(a);H(f&{flags}); }} }}''')
        T.append((f"{name}{s}",fn))
def shift(name,sizes=(32,16,8)):
    for s in sizes:
        r={32:('l','%0'),16:('w','%w0'),8:('b','%b0')}[s]; fn=f"t_{name}{s}"
        rot=name in('rol','ror','rcl','rcr'); m=(CF if rot else CF|PF|ZF|SF)
        # CF of shl/shr is undefined once the count exceeds the operand size
        lim=31 if s==32 or rot or name=='sar' else s
        o.append(f'''static void {fn}(void){{ for(int i=0;i<LOOPS;i++){{ u32 a=rnd(),f,n=rnd()%{lim+1}; u32 c=rnd()&1;
  __asm__ volatile("btl $0,%2; {name}{r[0]} %%cl,{r[1]}; pushfl; popl %1":"+q"(a),"=&r"(f):"r"(c),"c"(n):"cc"); H(a); if(n)H(f&{m}); if(n==1)H(f&{OF}); }} }}''')
        T.append((f"{name}{s}",fn))
for n in('add','sub','cmp'): two(n,ALL)
for n in('adc','sbb'): two(n,ALL)
for n in('and','or','xor','test'): two(n,LOGIC)
two('xadd',ALL); two('xchg',0)
one('inc',ALL);one('dec',ALL);one('neg',ALL);one('not',0)
for n in('rol','ror','rcl','rcr','shl','shr','sar'): shift(n)
def raw(name,body): o.append(f"static void t_{name}(void){{ for(int i=0;i<LOOPS;i++){{ {body} }} }}"); T.append((name,f"t_{name}"))
A='__asm__ volatile'
for s,x in((32,'l'),(16,'w')):
    q={32:'%0',16:'%w0'}[s]; q1={32:'%2',16:'%w2'}[s]
    for n in('shld','shrd'):
        raw(f"{n}{s}",f'u32 a=rnd(),b=rnd(),f,n=1+rnd()%{s-1}; {A}("{n}{x} %%cl,{q1},{q}; pushfl; popl %1":"+r"(a),"=&r"(f):"r"(b),"c"(n):"cc"); H(a);H(f&{CF|PF|ZF|SF});')
    for n in('bt','bts','btr','btc'):
        raw(f"{n}{s}",f'u32 a=rnd(),b=rnd(),f; {A}("{n}{x} {q1},{q}; pushfl; popl %1":"+r"(a),"=&r"(f):"r"(b):"cc"); H(a);H(f&1);')
    for n in('bsf','bsr'):
        raw(f"{n}{s}",f'u32 a=0,b=rnd()>>(rnd()&31),f; if(!(b&{0xffff if s==16 else 0xffffffff}u))b=1; {A}("{n}{x} {q1},{q}; pushfl; popl %1":"+r"(a),"=&r"(f):"r"(b):"cc"); H(a);H(f&{ZF});')
    raw(f"imul2_{s}",f'u32 a=rnd(),b=rnd(),f; {A}("imul{x} {q1},{q}; pushfl; popl %1":"+r"(a),"=&r"(f):"r"(b):"cc"); H(a);H(f&{CF|OF});')
raw("mul32",f'u32 a=rnd(),d,b=rnd()>>(rnd()&31),f; {A}("mull %3; pushfl; popl %2":"+a"(a),"=d"(d),"=&r"(f):"r"(b):"cc"); H(a);H(d);H(f&{CF|OF});')
raw("imul32",f'u32 a=rnd(),d,b=rnd(),f; {A}("imull %3; pushfl; popl %2":"+a"(a),"=d"(d),"=&r"(f):"r"(b):"cc"); H(a);H(d);H(f&{CF|OF});')
raw("mul16",f'u32 a=rnd(),d=0,b=rnd(),f; {A}("mulw %w3; pushfl; popl %2":"+a"(a),"+d"(d),"=&r"(f):"r"(b):"cc"); H(a);H(d);H(f&{CF|OF});')
raw("imul8",f'u32 a=rnd(),b=rnd(),f; {A}("imulb %b2; pushfl; popl %1":"+a"(a),"=&r"(f):"q"(b):"cc"); H(a);H(f&{CF|OF});')
raw("div32",f'u32 b=rnd()|1,d=rnd()%b,a=rnd(); {A}("divl %2":"+a"(a),"+d"(d):"r"(b):"cc"); H(a);H(d);')
raw("idiv32",f'u32 b=(rnd()>>1)|0x40000000u; u32 a=rnd(); u32 d=(s32)a>>31; if(rnd()&1)b=-b; {A}("idivl %2":"+a"(a),"+d"(d):"r"(b):"cc"); H(a);H(d);')
raw("div16",f'u32 b=(rnd()&0xffff)|1,d=rnd()%b,a=rnd()&0xffff; {A}("divw %w2":"+a"(a),"+d"(d):"r"(b):"cc"); H(a);H(d);')
raw("div8",f'u32 b=(rnd()&0xff)|1,a=(rnd()%b)<<8|(rnd()&255); {A}("divb %b1":"+a"(a):"q"(b):"cc"); H(a);')
for n,v,op in(("daa","0x35","add"),("das","0x47","sub")):
    raw(n,f'u32 a=rnd()&0xffff,f; {A}("{op}b ${v},%%al; {n}; pushfl; popl %1":"+a"(a),"=&r"(f)::"cc"); H(a);H(f&{CF|AF|ZF|SF|PF});')
for n,v,op in(("aaa","0x35","add"),("aas","0x47","sub")):
    raw(n,f'u32 a=rnd()&0xffff,f; {A}("{op}b ${v},%%al; {n}; pushfl; popl %1":"+a"(a),"=&r"(f)::"cc"); H(a);H(f&{CF|AF});')
raw("aam_aad",f'u32 a=rnd()&0xff; {A}("aam; aad":"+a"(a)::"cc"); H(a);')
raw("ext",f'u32 a=rnd(),b; {A}("movsbl %b1,%0":"=r"(b):"q"(a)); H(b); {A}("movzwl %w1,%0":"=r"(b):"q"(a)); H(b); {A}("movswl %w1,%0":"=r"(b):"q"(a)); H(b); {A}("cwtl; cltd":"+a"(a),"=d"(b)); H(a);H(b); {A}("bswap %0":"+r"(a)); H(a);')
raw("setcc",'u32 a=rnd(),b=(rnd()&3)?rnd():a,m=0; u8 r; '+''.join(f'{A}("cmpl %2,%1; set{c} %0":"=q"(r):"r"(a),"r"(b):"cc"); m=m*2+r; ' for c in('o','no','b','ae','e','ne','be','a','s','ns','p','np','l','ge','le','g'))+'H(m);')
raw("jcc",'u32 a=rnd(),b=(rnd()&3)?rnd():a,m=1; '+''.join(f'{A}("cmpb %b2,%b1; j{c} 1f; addl $1,%0; 1: roll $1,%0":"+r"(m):"q"(a),"q"(b):"cc"); ' for c in('b','be','l','le','s','p','o','e'))+'H(m);')
raw("cmov",'u32 a=rnd(),b=rnd(),r=7; '+''.join(f'{A}("cmpl %2,%1; cmov{c} %1,%0; addl $3,%0":"+r"(r):"r"(a),"r"(b):"cc"); ' for c in('b','l','g','a','s','o'))+'H(r);')
raw("cmpxchg",f'u32 a=rnd(),b=(rnd()&1)?a:rnd(),c=rnd(),f; {A}("cmpxchgl %3,%1; pushfl; popl %2":"+a"(a),"+r"(b),"=&r"(f):"r"(c):"cc"); H(a);H(b);H(f&{ALL}); u32 m[2]={{rnd(),rnd()}},x=(rnd()&1)?m[0]:rnd(),y=m[1]; {A}("cmpxchg8b %0; pushfl; popl %3":"+m"(*(u64*)m),"+a"(x),"+d"(y),"=&S"(f):"b"(a),"c"(b):"cc"); H(m[0]);H(m[1]);H(x);H(y);H(f&{ZF});')
raw("mem",f'u32 k=rnd()%200; buf[k]=rnd(); u8*p=(u8*)buf+k+(rnd()&3); u32 a=rnd(); {A}("addl %1,%0":"+m"(*(u32*)p):"r"(a):"cc"); {A}("adcw %w1,%0":"+m"(*(u16*)(p+3)):"r"(a):"cc"); {A}("xorb %b1,%0":"+m"(*(p+1)):"q"(a):"cc"); H(*(u32*)p);H(*(u32*)(p+5)); u32 v; {A}("leal 5(%1,%2,4),%0":"=r"(v):"r"(a),"r"(k)); H(v);')
raw("page_cross",f'u8*p=big+4096-(rnd()&7); u32 a=rnd(); *(volatile u32*)p=a; *(volatile u16*)(p+4)=a>>7; H(*(volatile u32*)(p+1)); *(volatile u64*)p+=a; H(*(volatile u32*)(p+3));')
raw("string",f'u32 n=rnd()%60,s=rnd()&15,d=rnd()&15; void*S=(u8*)buf+s,*D=(u8*)buf2+d; u32 c=n; {A}("cld; rep movsb":"+S"(S),"+D"(D),"+c"(c)::"memory"); H(c); c=n/4; D=(u8*)buf2+d+64; {A}("rep stosl":"+D"(D),"+c"(c):"a"(rnd()):"memory"); S=buf; D=buf2; c=50; u32 f; {A}("repe cmpsb; pushfl; popl %3":"+S"(S),"+D"(D),"+c"(c),"=&r"(f)::"cc"); H(c);H(f&{ALL}); D=buf2; c=100; {A}("repne scasb":"+D"(D),"+c"(c):"a"(rnd()):"cc"); H(c); S=(u8*)buf+99;D=(u8*)buf+110;c=70; {A}("std; rep movsb; cld":"+S"(S),"+D"(D),"+c"(c)::"memory"); H(sum(buf,300));H(sum(buf2,300));')
raw("smc",f'static u8 code[16] __attribute__((aligned(16))); u32 v=rnd(),r; code[0]=0xb8; *(u32*)(code+1)=v; code[5]=0xc3; {A}("call *%1":"=a"(r):"r"(code):"cc"); H(r);')
raw("smc_self",f'u32 r=0; {A}("movl $5,%%ecx; 1: movl $0x11111111,%%eax; addl %%eax,%0; addl $0x01010101,1b+1; decl %%ecx; jnz 1b; movl $0x11111111,1b+1":"+r"(r)::"eax","ecx","cc","memory"); H(r);')
D='double a=(s32)rnd(),b=(s32)(rnd()|1),c; '
raw("fadd",D+f'{A}("fldl %1; fldl %2; faddp; fstpl %0":"=m"(c):"m"(a),"m"(b)); HD(c); {A}("fldl %1; fsubl %2; fstpl %0":"=m"(c):"m"(a),"m"(b)); HD(c);')
raw("fmul",D+f'{A}("fldl %1; fmull %2; fstpl %0":"=m"(c):"m"(a),"m"(b)); HD(c); {A}("fldl %1; fmull %2; fmull %1; fstpl %0":"=m"(c):"m"(a),"m"(b)); HD(c);')
raw("fdiv",D+f'{A}("fldl %1; fdivl %2; fstpl %0":"=m"(c):"m"(a),"m"(b)); HD(c);')
raw("fsqrt",D+f'{A}("fldl %1; fabs; fsqrt; fstpl %0":"=m"(c):"m"(a)); HD(c);')
raw("fist32",D+f's32 k; {A}("fldl %1; fdivl %2; fistpl %0":"=m"(k):"m"(a),"m"(b)); H(k);')
raw("fist64",D+f's64 q; {A}("fldl %1; fmull %2; fistpll %0":"=m"(q):"m"(a),"m"(b)); H(q);H(q>>32);')
raw("fucom",D+f'u16 sw; {A}("fldl %2; fldl %1; fucompp; fnstsw %0":"=a"(sw):"m"(a),"m"(b)); H(sw&0x4500);')
raw("fsingle",D+f'float fl,k15=1.5f; {A}("fldl %1; fsubrs %2; fstps %0":"=m"(fl):"m"(a),"m"(k15)); H(*(u32*)&fl);')
raw("frndint",f'double a=(s32)rnd()/65536.0,c; {A}("fldl %1; frndint; fstpl %0":"=m"(c):"m"(a)); HD(c);')
raw("fldpi",f'double a=(s32)rnd()/65536.0,c; {A}("fldpi; fmull %1; fstpl %0":"=m"(c):"m"(a)); HD(c); {A}("fldl2e; fmull %1; fstpl %0":"=m"(c):"m"(a)); HD(c);')
raw("fprem",f'double a=(s32)rnd()/65536.0,b=3.25,c; {A}("fldl %2; fldl %1; fprem; fstpl %0; fstp %%st(0)":"=m"(c):"m"(a),"m"(b)); HD(c);')
raw("fsin",f'double a=(s32)rnd()/65536.0/65536.0,c; {A}("fldl %1; fsin; fstps %0":"=m"(*(float*)&c):"m"(a)); H(*(u32*)&c); {A}("fldl %1; fcos; fstps %0":"=m"(*(float*)&c):"m"(a)); H(*(u32*)&c);')
raw("fx87env",f'{A}("fninit"); u16 cw,sw; {A}("fnstcw %0; fnstsw %1":"=m"(cw),"=m"(sw)); H(cw);H(sw); u8 x[10]; double a=(s32)rnd(); {A}("fldl %1; fstpt %0":"=m"(x):"m"(a)); H(sum(x,10));')
K=r'''/* generated by gen.py */
typedef unsigned u32; typedef int s32; typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long long u64; typedef long long s64;
#define LOOPS 300
void main(void);
__attribute__((section(".start"),naked)) void start(void){ __asm__("jmp main"); }
static u32 buf[256],buf2[256]; static u8 big[8192] __attribute__((aligned(4096)));
static u32 h,seed;
static inline void outb(u16 p,u8 v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline u8 inb(u16 p){u8 v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static u32 rnd(void){ seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; u32 k=seed>>28; return k==0?0:k==1?0xffffffffu:k==2?0x80000000u:k==3?seed&0xff:k==4?0x7fffffffu:seed*2654435761u; }
static void H(u32 v){ h=(h^v)*16777619u; h=(h<<7|h>>25)+0x9e3779b9u; }
static void HD(double d){ union{double d;u32 u[2];}x; x.d=d; H(x.u[0]);H(x.u[1]); }
static u32 sum(void*p,int n){ u32 s=0; u8*b=p; for(int i=0;i<n;i++) s=s*31+b[i]; return s; }
static int cx,cy;
static void pc(char c){ volatile u16*v=(u16*)0xb8000; while(!(inb(0x3fd)&0x20)); outb(0x3f8,c); if(c=='\n'){cx=(cy>=23)?cx+20:cx; cy=cy>=23?1:cy+1; return;} static int col; (void)col; }
static void ps(const char*s){ while(*s) pc(*s++); }
static void hex(u32 v){ for(int i=28;i>=0;i-=4) pc("0123456789abcdef"[v>>i&15]); }
static void at(int x,int y,const char*s,u8 a){ volatile u16*v=(u16*)0xb8000+y*80+x; while(*s)*v++=(u8)*s++|a<<8; }
static volatile u32 ticks; 
__attribute__((naked)) static void irq0(void){ __asm__("pushl %eax; incl ticks; movb $0x20,%al; outb %al,$0x20; popl %eax; iret"); }
__attribute__((naked)) static void ud(void){ __asm__("addl $2,(%esp); incl traps; iret"); }
__attribute__((naked)) static void pf(void){ __asm__("pushl %eax; movl %cr2,%eax; movl %eax,pfaddr; incl traps; movl pgfix,%eax; movl $0x00200003,(%eax); movl %cr2,%eax; invlpg (%eax); popl %eax; addl $4,%esp; iret"); }
volatile u32 traps,pfaddr; u32*pgfix;
static struct{u16 a,s,f,b;}__attribute__((packed)) idt[256];
static void gate(int n,void(*fn)(void)){ idt[n].a=(u32)fn; idt[n].s=8; idt[n].f=0x8e00; idt[n].b=(u32)fn>>16; }
'''
K+="\n".join(o)
K+='''
static const struct{const char*n;void(*f)(void);} tests[]={'''+",".join(f'{{"{n}",{f}}}' for n,f in T)+'''};
static u32 pd[1024] __attribute__((aligned(4096))),pt[1024] __attribute__((aligned(4096))),pt2[1024] __attribute__((aligned(4096)));
static void sysparts(void){
  h=0; traps=0; gate(6,ud); gate(14,pf); struct{u16 l;u32 b;}__attribute__((packed)) ir={sizeof idt-1,(u32)idt}; __asm__ volatile("lidt %0"::"m"(ir));
  for(int i=0;i<5;i++) __asm__ volatile("ud2"); H(traps);
  for(int i=0;i<1024;i++) pt[i]=i<<12|3; for(int i=0;i<1024;i++) pt2[i]=0; pd[0]=(u32)pt|3; pd[1]=(u32)pt2|3; pgfix=&pt2[5];
  __asm__ volatile("movl %0,%%cr3; movl %%cr0,%%eax; orl $0x80000000,%%eax; movl %%eax,%%cr0; jmp 1f; 1:"::"r"(pd):"eax");
  volatile u32*p=(u32*)0x405010; *p=0x1234; H(*p); H(traps); H(pfaddr); H(*(volatile u32*)0x200010);
  __asm__ volatile("movl %%cr0,%%eax; andl $0x7fffffff,%%eax; movl %%eax,%%cr0; jmp 1f; 1:":::"eax");
  ps("paging,traps "); hex(h); ps("\\n");
  outb(0x20,0x11);outb(0xa0,0x11);outb(0x21,0x20);outb(0xa1,0x28);outb(0x21,4);outb(0xa1,2);outb(0x21,1);outb(0xa1,1);outb(0x21,0xfe);outb(0xa1,0xff); gate(0x20,irq0);
  outb(0x43,0x34);outb(0x40,0x9c);outb(0x40,0x2e); __asm__ volatile("sti"); u32 t=ticks; while(ticks<t+20) __asm__ volatile("hlt"); t=ticks; while(ticks<t+5); __asm__ volatile("cli"); ps("timer irq ok\\n"); }
void main(void){ at(0,0,"CPU TEST running",0x1f); ps("START\\n");
  u16 cw=0x37f; __asm__ volatile("movl %%cr0,%%eax; andl $~0xc,%%eax; movl %%eax,%%cr0; fninit; fldcw %0"::"m"(cw):"eax");
  for(u32 i=0;i<sizeof tests/sizeof*tests;i++){ h=2166136261u; seed=0x1234567u+i*7919; for(int k=0;k<256;k++){buf[k]=rnd();buf2[k]=k;} tests[i].f(); ps(tests[i].n); pc(' '); hex(h); pc('\\n'); at(0,2,tests[i].n,7); at(20,2,"  ",7); }
  sysparts(); ps("END\\n"); at(0,4,"CPU TEST done",0x2f); outb(0xf4,0); for(;;)__asm__ volatile("hlt"); }
'''
open("kernel.c","w").write(K); print(len(T),"tests")
