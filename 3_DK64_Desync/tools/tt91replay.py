# tt91replay.py <console> <model>: task_timing v91: the RDP alone on a finished list with the task's SP DMA transfers
# replayed beside it, the pauses between them times 1, 2, 4, 8, 16: transfers started before the DP interrupt, what the
# replay adds to t_dp (ticks) and RDP clocks a transfer: console, model
import sys, collections
def load(fn):
    T=collections.defaultdict(list); R=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='R' and len(f)>5: R[(f[2],f[1])].append((int(f[4]),int(f[6],16)))
    return {k:sum(v)/len(v) for k,v in T.items()}, {k:(sum(a for a,b in v)/len(v), any(b&1 for a,b in v)) for k,v in R.items()}
(c,cr),(m,mr)=load(sys.argv[1]),load(sys.argv[2])
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
for vi in ('q_off','q_game'):
    print(vi,'  row: transfers, added ticks, clocks a transfer: console | model   (* = the replay had ended before the RDP)')
    for n in names:
        print(' ',n,f'  alone: console {c[(vi+"_frozen",n)]:.0f} model {m[(vi+"_frozen",n)]:.0f}')
        for r in ('_r1','_r2','_r4','_r8','_r16','_r1_m0','_r4_m0'):
            k=(vi+r,n); z=(vi+'_frozen',n)
            if k not in c or k not in m: continue
            s=f'    {r[1:]:6s}'
            for d,dr in ((c,cr),(m,mr)):
                cnt,ended=dr.get(k,(0,False)); add=d[k]-d[z]
                s+=f' | {cnt:6.0f} {add:+7.0f} {add*4/3/max(cnt,1):6.1f}{"*" if ended else " "}'
            print(s)
