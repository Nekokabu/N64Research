# tt94cpuside.py <console> <model>: task_timing v72 to v94: how long the load loop takes the CPU. Ticks of Count a round (the RDP alone: t_dp / rounds; the task itself: t_sp / rounds), and the same less the row without a load, console and model
import sys, collections
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1],f[3])].append(int(f[5 if "frozen" not in f[3] else 6]))
        if f[0]=='L' and len(f)>6: L[(f[2],f[1],f[3])].append(int(f[6]) or int(f[5]))
    return {k:(sum(v)/len(v))/(sum(L[k])/max(1,len(L[k]))) for k,v in T.items() if L[k] and sum(L[k])}
a=load(sys.argv[1]); b=load(sys.argv[2])
def base(r):
    for x in ('_d16','_d4112','_i32','_i8192','_s16'):
        if x in r: return r.split(x)[0]
    return r
for k in a:
    if k not in b: continue
    r,n,c=k; kb=(base(r),n,c)
    if kb==k or kb not in a or kb not in b: print(f'{n[4:]:6s} {r:28s} {c[:22]:22s} round {a[k]:7.2f} {b[k]:7.2f}  d {a[k]-b[k]:+6.2f}'); continue
    x=a[k]-a[kb]; y=b[k]-b[kb]
    print(f'{n[4:]:6s} {r:28s} {c[:22]:22s} round {a[k]:7.2f} {b[k]:7.2f}  fill {x:7.2f} {y:7.2f}  d {x-y:+6.2f}')
