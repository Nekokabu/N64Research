# dif79.py <console> <model>...: replay row minus halted row, per fill kind (clocks)
import sys, collections, re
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
def loss(f,r,n):
    if (r,n) not in f or (base(r),n) not in f: return None
    t,c=f[(r,n)]; return (t-f[(base(r),n)][0])/c*4/3
names=sorted({k[1] for k in fs[0]}); rows=[]
for k in fs[0]:
    if k[0] not in rows: rows.append(k[0])
pairs=[('q_off','q_offreplay'),('q_off_nodraw','q_offreplay_nodraw'),('q_game','q_replay'),('q_game_nodraw','q_replay_nodraw'),('q_game','q_spin'),('q_game','q_task')]
print('difference (second row - first row), clocks a fill: per list console model...')
for a,b in pairs:
    for r in rows:
        if base(r)!=a or r==a: continue
        r2=b+r[len(a):]
        if r2 not in rows: continue
        s=f'{r2:26s}'
        for n in names:
            for f in fs:
                x,y=loss(f,r,n),loss(f,r2,n)
                s+=f'{y-x:6.2f}' if x is not None and y is not None else '     -'
            s+=' |'
        print(s)
