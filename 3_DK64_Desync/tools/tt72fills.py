# tt72fills.py <result>...: task_timing v72: RDP clocks lost per CPU data fill = (t_dp with the load - t_dp without) / rounds of the load
# loop in the RDP's part (L line) x 4/3, per row and list; one column per result file (console, model, ...)
import sys, collections
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[2],f[1])].append(int(f[6]) or int(f[5]))   # v77: the task's own rows have the rounds of the RSP's part
    return {k:(sum(v)/len(v), sum(L[k])/max(1,len(L[k]))) for k,v in T.items()}
fs=[load(f) for f in sys.argv[1:]]; names=[]
for k in fs[0]:
    if k[1] not in names: names.append(k[1])
rows=[]
for k in fs[0]:
    if k[0] not in rows: rows.append(k[0])
def base(r):
    for x in ('_d16','_d4112','_i32','_i8192','_s16'):
        if x in r: return r.split(x)[0]
    return r
print('row'.ljust(26)+' | '.join(n[4:]+': '+'  '.join(f'file{i+1}: ticks/round clocks/fill' for i in range(len(fs))) for n in names))
for r in rows:
    s=f'{r:26s}'
    for n in names:
        for f in fs:
            if (r,n) not in f or (base(r),n) not in f: s+='       -      -  '; continue   # a run that stopped early
            t,c=f[(r,n)]; b=f[(base(r),n)][0]
            s+=f'{t/c:8.2f} {(t-b)/c*4/3:6.2f}  ' if r!=base(r) else f'{t/c:8.2f} {"t_dp %d"%t:>14s}  '
        s+='| '
    print(s)
