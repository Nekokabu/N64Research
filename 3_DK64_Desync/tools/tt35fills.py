# tt35fills.py <console> <model>...: task_timing v35 rows with data fills: rounds of the load loop, ticks a round, and RDP clocks lost per line fill
# (a line fill every round: data cache lines are 16 bytes), console and each model file
import sys, collections
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>10: d[(f[2],f[3])].append((int(f[5]),int(f[6]),int(f[10])))
    return {k:[sum(x[i] for x in v)/len(v) for i in range(3)] for k,v in d.items()}
fs=[T(f) for f in sys.argv[1:]]
print('row'.ljust(46)+' | '.join(['rounds  ticks/round  clocks/fill']*len(fs)))
for k in sorted(fs[0]):
    if '_d' not in k[0] or not all(k in f for f in fs): continue
    b=(k[0][:k[0].index('_d')],k[1]); per=1
    if not all(b in f for f in fs): continue
    s=f'{k[0]+"|"+k[1][4:]:46s}'
    for f in fs:
        t,n=f[k][1],f[k][2]; s+=f'{n:7.0f} {t/n:7.2f} {(t-f[b][1])/(n/per)*4/3:7.2f}   | '
    print(s)
