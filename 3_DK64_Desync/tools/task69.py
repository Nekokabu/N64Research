# task69.py <result> <N> [...]: clocks a CPU fill costs the RDP with the RSP halted and beside the running RSP task (task_timing v69)
import sys, collections
sys.path.insert(0,__import__('os').path.dirname(__file__))
import os, tt56cls as cls56   # RANGE=<the model's ARES_RANGE_LOG=0 output of the three lists (frozen runs)>
names=['bar_g3395','bar_g2760','bar_f120']
cls56.OFF=0; cls56.BASE=0x500000
R=cls56.loadR(os.environ['RANGE'])
def kindof(cm,j,n,c):
    if n==1:
        sp=c['sp']; w=c['px']/sp if sp else 0
        return '1 triangle, 1-2 spans' if sp<=2 else '2 triangle, spans <= 2 px' if w<=2 else '3 triangle, spans <= 8 px' if w<=8 else '4 triangle, wider spans'
    g=cm[j:j+n]; tot=sum(q['work'] for q in g); dr=sum(q['work'] for q in g if 8<=int(q['code'])<16 or int(q['code']) in (0x24,0x25,0x36))/tot
    return '5 group, drawing > 60%' if dr>0.6 else '6 group, drawing 30-60%' if dr>0.3 else '7 group, drawing < 30%'
def run(fn,N):
    cls56.N=N; P=cls56.loadP(fn)
    T=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>10: T[(f[1],f[2])].append((int(f[5]),int(f[6]),int(f[10])))
    out={}
    for r in ('seq1','fill1','iseq1'):
        acc=collections.defaultdict(lambda:[0,0.0,0.0,0.0,0.0]); rounds=[[],[]]
        for i,d in enumerate(names):
            cm=R[i*2]; rows=['game_tight','game_tight_'+r,'game_tight_task','game_tight_task_'+r]
            tabs=[{x[0]:x for x in cls56.table(P,cm,d,q)} for q in rows]
            W=min(min(max((w for tt,w in ev if tt<=min(t[0] for t in T[(d,q)])), default=0) for ev in P[(d,q)]) for q in rows[2:])-64
            for q,k in ((rows[1],0),(rows[3],1)):
                v=T[(d,q)]; rounds[k].append(sum(t[1] for t in v)/sum(t[2] for t in v))
            for j,x in tabs[0].items():
                ys=[t.get(j) for t in tabs]
                if not all(ys) or any(y[1]!=x[1] for y in ys) or cm[j+x[1]-1]['e']>W: continue
                for k in (kindof(cm,j,x[1],x[4]),'8 all'):
                    a=acc[k]; a[0]+=1
                    for n_,y in enumerate(ys): a[1+n_]+=y[2]
        out[r]=(acc,[sum(v)/len(v) for v in rounds])
    return out
res=[run(f,int(n)) for f,n in zip(sys.argv[1::2],sys.argv[2::2])]
print('RDP clocks lost per fill: with the RSP halted -> beside the running task;  '+'  |  '.join(sys.argv[1::2]))
for r in ('seq1','fill1','iseq1'):
    print(' ',{'seq1':'data fill, the row used last','fill1':'data fill, another row','iseq1':'instruction fill, the row used last'}[r], ' rounds (ticks per fill):', ' | '.join('%.1f -> %.1f'%tuple(x[r][1]) for x in res))
    for k in sorted(res[0][r][0]):
        s=f'    {k[2:]:26s}'
        for x in res:
            a=x[r][0].get(k); rd=x[r][1]
            if a and a[0]:
                l0=rd[0]*(1-a[1]/a[2])*4/3; l1=rd[1]*(1-a[3]/a[4])*4/3
                s+=f' | n {a[0]:4d}  {l0:5.1f} -> {l1:5.1f} ({l1-l0:+.1f})'
            else: s+=' |   --'
        print(s)
