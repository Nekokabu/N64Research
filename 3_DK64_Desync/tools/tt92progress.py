# tt92progress.py <console> <model>: task_timing v92: the real task with the CPU's polling loop. t_sp / t_dp of the
# quiet and the polled rows; the time the RDP waited for the RSP (U line); and from the TR lines (every 15625 ticks:
# bytes handed over / bytes fetched) the time at which the RSP had handed over and the RDP had fetched each eighth of
# the list: console, model - console (ticks)
import sys, collections
def load(fn):
    T=collections.defaultdict(list); U=collections.defaultdict(list); TR={}
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append((int(f[5]),int(f[6])))
        if f[0]=='U' and len(f)>10: U[(f[2],f[1])].append((int(f[5]),int(f[6]),int(f[7]),int(f[8])))
        if f[0]=='TR' and len(f)>5: TR[(f[2],f[1])]=[tuple(int(x) for x in e.split('/')) for e in f[5:] if '/' in e]
    for k,v in TR.items():   # the 1 MiB FIFO rows count from one FIFO length up (the first DPC_END write is seen as a wrap)
        if v and v[0][0]>=0x100000: TR[k]=[(x-0x100000,y-0x100000) for x,y in v]
    return {k:(sum(a for a,b in v)/len(v),sum(b for a,b in v)/len(v)) for k,v in T.items()}, {k:tuple(sum(x[i] for x in v)/len(v) for i in range(4)) for k,v in U.items()}, TR
def cross(tr,i,level):   # the time (ticks) the i-th series reaches 'level' bytes, by linear interpolation between the samples
    prev=0
    for k,e in enumerate(tr):
        if e[i]>=level:
            return (k+(level-prev)/(e[i]-prev))*15625 if e[i]>prev else k*15625
        prev=e[i]
    return None
(c,cu,ctr),(m,mu,mtr)=load(sys.argv[1]),load(sys.argv[2])
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
for vi in ('q_off','q_game'):
    print(vi)
    for n in names:
        print(' ',n)
        for row in ('','_poll','_bigfifo','_bigfifo_poll','_frozen'):
            k=(vi+row,n)
            if k not in c or k not in m: continue
            s=f'    {(row or "(quiet)"):14s} t_sp {c[k][0]:8.0f} / {m[k][0]:8.0f} ({100*(m[k][0]/c[k][0]-1):+5.2f}%)  t_dp {c[k][1]:8.0f} / {m[k][1]:8.0f} ({100*(m[k][1]/c[k][1]-1):+5.2f}%)'
            if k in cu and k in mu: s+=f'   RDP waiting {cu[k][1]:7.0f} / {mu[k][1]:7.0f}  END writes {cu[k][2]:.0f} / {mu[k][2]:.0f}'
            print(s)
        for row in ('_poll','_bigfifo_poll'):
            k=(vi+row,n)
            if k not in ctr or k not in mtr: continue
            total=min(ctr[k][-1][0],mtr[k][-1][0])
            for i,lab in ((0,'handed over'),(1,'fetched')):
                s=f'    {row[1:]:13s} {lab:11s} at 1/8 .. 8/8 of the list: '
                for q in range(1,9):
                    a=cross(ctr[k],i,total*q/8-(64 if q==8 else 0)); b=cross(mtr[k],i,total*q/8-(64 if q==8 else 0))
                    s+=f'{a:7.0f} {b-a:+6.0f} | ' if a is not None and b is not None else '      -      - | '
                print(s)
