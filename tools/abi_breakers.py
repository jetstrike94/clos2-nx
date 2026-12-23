#!/usr/bin/env python3
"""da2-nx (2026-12-23): the functions that change a register the PowerPC ABI preserves without saving it first.

BLUR_LOCALIZE_ABI_TRUST (port 150, #232) leaves out the copies' reloads of the non-volatile registers (r14-r31, f14-f31, v14-v31,
v64-v127) after a real call. It is wrong where a callee breaks the ABI. This reads the generated code (the PowerPC instruction in
each comment) and lists every function that writes such a register before any save of it: exception handlers, longjmp, hand-written
assembly, and what link-time code generation made with a convention of its own. The save / restore helpers are left out. One listed
function that a copy reaches is enough to keep the switch off, or to need its callers looked at. A first look, straight through
each function's text: it follows no branches.

  python tools/abi_breakers.py [generated folder]
"""
import sys
import re,glob,collections
NVG=set(range(14,32)); 
wr=re.compile(r'^\t// (\S+) (.*)$')
storeish=re.compile(r'^(st|dcb|b|cmp|mt|tw|tdi|td|twi|sync|isync|nop|lwsync|eieio|icb)')
bad={}; total=0
for f in sorted(glob.glob((sys.argv[1] if len(sys.argv) > 1 else 'app/generated') + '/*_recomp.*.cpp')):
    cur=None
    for line in open(f,encoding='utf-8',errors='replace'):
        if line.startswith('DEFINE_REX_FUNC('):
            cur=line[16:line.index(')')]; total+=1; saved=set(); wrote={}; continue
        if cur is None: continue
        if line.startswith('}'):
            w={r:i for r,i in wrote.items() if r not in saved}
            if w: bad[cur]=w
            cur=None; continue
        m=re.search(r'__save(gprlr|fpr|vmx)_(\d+)\(',line)
        if m:
            n=int(m[2]); k={'gprlr':'r','fpr':'f','vmx':'v'}[m[1]]
            saved|={k+str(i) for i in range(n,32 if n<32 else 128)}; continue
        m=wr.match(line)
        if not m: continue
        op,args=m[1],m[2]
        a=[x.strip() for x in args.split(',')]
        if op in('std','stw','stfd','stdu') and re.match(r'[rf]\d+$',a[0]) and '(r1)' in args: saved.add(a[0]) if a[0] not in wrote else None; continue
        if op.startswith(('stv','stvx')) : 
            if a[0] not in wrote: saved.add(a[0])
            continue
        if storeish.match(op): continue
        d=a[0]; mm=re.match(r'([rfv])(\d+)$',d)
        if not mm: continue
        k,n=mm[1],int(mm[2])
        nv=(k in 'rf' and 14<=n<=31) or (k=='v' and (14<=n<=31 or 64<=n<=127))
        if nv and d not in wrote: wrote[d]=op+' '+args
bad = {k: v for k, v in bad.items() if not k.startswith(('__rest', '__save'))}
print(total, 'functions;', len(bad), 'change a preserved register they did not save first')
for k in sorted(bad):
    regs = sorted(bad[k])
    print(k, len(regs), 'register(s):', ' '.join(regs[:12]) + (' ...' if len(regs) > 12 else ''), '| first:', next(iter(bad[k].values())))
