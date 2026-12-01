# tt70rounds.py <console> <model>...: task_timing v70: ticks a round of the tight loop (t_dp / rounds, last column of the T line), per row and list
import sys, collections
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>23: d[(f[2],f[1])].append((int(f[6]),int(f[23]),int(f[10])))
    return {k:[sum(x[i] for x in v)/len(v) for i in range(3)] for k,v in d.items()}
fs=[T(f) for f in sys.argv[1:]]; L=['bar_g3395','bar_g2760','bar_f120']
rows=[]
for k in fs[0]:
    if k[0] not in rows: rows.append(k[0])
print('row'.ljust(20)+' | '.join(l[4:]+': console  '+'  '.join('model  diff  t_dp%' for f in fs[1:]) for l in L))
for r in rows:
    s=f'{r:20s}'
    for l in L:
        c=fs[0][(r,l)]; s+=f'{c[0]/c[1]:7.2f}'
        for f in fs[1:]:
            m=f[(r,l)]; s+=f' {m[0]/m[1]:6.2f} {c[0]/c[1]-m[0]/m[1]:+5.2f} {100*(m[0]/c[0]-1):+5.1f}'
        s+='   | '
    print(s)
