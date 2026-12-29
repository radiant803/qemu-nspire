#!/usr/bin/env python3
"""armtest.S: random instructions of every class nsim implements; hashes registers+flags."""
import random
R=random.Random(926); L=[]; imm=lambda:R.choice([R.randrange(256),R.randrange(256)<<(2*R.randrange(12))&0xffffffff,0xff000000])
r=lambda:'r%d'%R.randrange(8)
CC=['eq','ne','cs','cc','mi','pl','vs','vc','hi','ls','ge','lt','gt','le','','','','','','']
DP=['and','eor','sub','rsb','add','adc','sbc','rsc','orr','bic']; SH=['lsl','lsr','asr','ror']
def op2():
    k=R.randrange(5)
    if k==0: return '#%d'%imm()
    if k==1: return r()
    if k==2: s=R.choice(SH); return f"{r()}, {s} #{R.randrange(0 if s=='lsl' else 1,32 if s in('lsl','ror') else 33)}"
    if k==3: return r()+', rrx'
    return f"{r()}, {R.choice(SH)} {r()}"
def ins():
    k=R.randrange(24); c=R.choice(CC); s=R.choice(['','s'])
    if k<9: return f"{R.choice(DP)}{s}{c} {r()}, {r()}, {op2()}"
    if k<11: return f"{R.choice(['mov','mvn'])}{s}{c} {r()}, {op2()}"
    if k<13: return f"{R.choice(['cmp','cmn','tst','teq'])}{c} {r()}, {op2()}"
    if k==13:
        d,m=R.sample(range(8),2); return R.choice([f"mul{s}{c} r{d}, r{m}, {r()}",f"mla{s}{c} r{d}, r{m}, {r()}, {r()}"])
    if k==14:
        a,b,m=R.sample(range(8),3); return f"{R.choice(['umull','smull','umlal','smlal'])}{s}{c} r{a}, r{b}, r{m}, {r()}"
    if k==15: return f"clz{c} {r()}, {r()}"
    if k==16: return f"{R.choice(['qadd','qsub','qdadd','qdsub'])}{c} {r()}, {r()}, {r()}"
    if k==17: return R.choice([f"smul{R.choice('bt')}{R.choice('bt')}{c} {r()}, {r()}, {r()}",f"smla{R.choice('bt')}{R.choice('bt')}{c} {r()}, {r()}, {r()}, {r()}",f"smulw{R.choice('bt')}{c} {r()}, {r()}, {r()}",f"smlaw{R.choice('bt')}{c} {r()}, {r()}, {r()}, {r()}"])
    if k==18:
        a,b=R.sample(range(8),2); return f"smlal{R.choice('bt')}{R.choice('bt')}{c} r{a}, r{b}, {r()}, {r()}"
    o=4*R.randrange(16)
    if k==19: return f"str{c} {r()}, [r9, #{o}]\n ldr{c} {r()}, [r9, #{4*R.randrange(16)}]"
    if k==20: return f"strh{c} {r()}, [r9, #{o+2}]\n {R.choice(['ldrsh','ldrh','ldrsb'])}{c} {r()}, [r9, #{2*R.randrange(32)}]"
    if k==21: d=2*R.randrange(4); return f"strd r{d}, [r9, #{8*R.randrange(8)}]\n ldrd r{2*R.randrange(4)}, [r9, #{8*R.randrange(8)}]"
    if k==22:
        l=','.join('r%d'%x for x in sorted(R.sample(range(8),R.randrange(1,6)))); m=R.choice(['ia','ib','da','db'])
        return f"add r10, r9, #28\n stm{m} r10!, {{{l}}}\n sub r10, r10, r9\n eor r0, r0, r10\n add r10, r9, #28\n ldm{m} r10, {{{l}}}"
    return f"and r10, {r()}, #60\n ldrb{c} {r()}, [r9, r10, lsr #1]\n str{c} {r()}, [r9, r10]"
print('.syntax unified\n.text\n.arm\n.globl armtest\narmtest: stmfd sp!, {r4-r11,lr}\n mov r8, r0\n mov r9, r1\n ldmia r8, {r0-r7}\n mov r10, #0\n msr cpsr_f, r10')
for i in range(6000):
    print(' '+ins())
    if i%4==3: print(f" mrs r10, cpsr\n and r10, r10, #0xf0000000\n eor r11, r10, r{i//4%8}, ror #7\n add r11, r11, r{(i//4+3)%8}\n ldr r10, [r8, #32]\n eor r10, r11, r10, ror #27\n str r10, [r8, #32]\n ldrh r11,[r8,#{36+2*(i//4%8)}]\n add r{i//4%8}, r{i//4%8}, r11")
    if i%200==199: print(f" ldr r10, [r8, #32]\n ldr r11, [r8, #52]\n str r10, [r11], #4\n str r11, [r8, #52]\n b 9f\n .ltorg\n9:")
print(' ldmfd sp!, {r4-r11,pc}\n .ltorg')
