# tt71rounds.py <console> <model> [row]: task_timing v71: ticks a round of the tight loop by the length of the stop of DPC_CURRENT
# (P line: ticks.words.rounds for every change of DPC_CURRENT). A long stop = one long command in work.
import sys, collections
def P(fn,row):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='P' and len(f)>5 and f[2].split('+')[0]==row:
            ev=[]; ct=0
            for tok in f[5].split()[1:]:
                a=[int(x,16) for x in tok.split('.')]
                if a[1]==0 and a[0]==0xffff: ct+=a[0]; continue
                ev.append((a[0]+ct,a[1],a[2])); ct=0
            d[f[1]].append(ev)
    return d
row=sys.argv[3] if len(sys.argv)>3 else 'off_tight'
c=P(sys.argv[1],row); m=P(sys.argv[2],row)
B=[(1,1),(2,2),(3,5),(6,15),(16,60),(61,250),(251,99999)]
print(row,': rounds in the stop | console: stops, share of the time, ticks a round | model: stops, share, ticks a round | console - model')
for l in c:
    print(l)
    def tab(runs):
        t=collections.defaultdict(lambda:[0,0,0]); 
        for ev in runs:
            for dt,w,n in ev:
                for b in B:
                    if b[0]<=n<=b[1]: x=t[b]; x[0]+=1; x[1]+=dt; x[2]+=n
        return t
    tc=tab(c[l]); tm=tab(m[l]); sc=sum(x[1] for x in tc.values()); sm=sum(x[1] for x in tm.values())
    for b in B:
        a=tc[b]; e=tm[b]
        if not a[2] or not e[2]: continue
        print(f'  {b[0]:4d}-{b[1]:<5d} | {a[0]/len(c[l]):7.0f} {100*a[1]/sc:5.1f}% {a[1]/a[2]:6.2f} | {e[0]/len(m[l]):7.0f} {100*e[1]/sm:5.1f}% {e[1]/e[2]:6.2f} | {a[1]/a[2]-e[1]/e[2]:+5.2f}')
    print(f'  all        | {sum(x[0] for x in tc.values())/len(c[l]):7.0f}        {sc/sum(x[2] for x in tc.values()):6.2f} | {sum(x[0] for x in tm.values())/len(m[l]):7.0f}        {sm/sum(x[2] for x in tm.values()):6.2f} | {sc/sum(x[2] for x in tc.values())-sm/sum(x[2] for x in tm.values()):+5.2f}')
