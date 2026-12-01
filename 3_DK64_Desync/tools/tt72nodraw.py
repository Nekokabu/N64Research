# nd.py <console> <model>...: per-fill losses of the rows without drawing (clocks), console then models, per list
import sys, collections
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[2],f[1])].append(int(f[6]) or int(f[5]))
    return {k:(sum(v)/len(v), sum(L[k])/max(1,len(L[k]))) for k,v in T.items()}
fs=[load(f) for f in sys.argv[1:]]
def base(r):
    for x in ('_d16','_d4112','_i32','_i8192','_s16'):
        if x in r: return r.split(x)[0]
    return r
names=[]; rows=[]
for k in fs[0]:
    if k[1] not in names: names.append(k[1])
    if k[0] not in rows: rows.append(k[0])
for r in rows:
    if 'nodraw' not in r or r==base(r): continue
    s=f'{r:28s}'
    for n in names:
        for f in fs:
            if (r,n) in f and (base(r),n) in f: t,c=f[(r,n)]; s+=f'{(t-f[(base(r),n)][0])/c*4/3:6.2f}'
            else: s+='     -'
        s+=' |'
    print(s)
