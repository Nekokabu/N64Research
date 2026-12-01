# task67.py <result file> [N]: what a command loses while the RSP task runs (task_timing v67): _task row / _tight row, commands the RDP took before the RSP halted
import sys, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56
names=['bar_g3395','bar_g2760','bar_f120']
cls56.OFF=0; cls56.BASE=0x500000
R=cls56.loadR(cls56.S+'range56.err')
def run(fn,N):
    cls56.N=N; P=cls56.loadP(fn)
    tsp=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: tsp[(f[1],f[2])].append(int(f[5]))
    out=collections.defaultdict(lambda: collections.defaultdict(lambda:[0,0.0,0.0]))
    for i,d in enumerate(names):
        cm=R[i*2]
        for vi in ('off','game'):
            b=f'{vi}_tight'; t=f'{vi}_tight_task'
            if (d,t) not in P: continue
            T0=min(tsp[(d,t)])
            W=min(max((w for tt,w in ev if tt<=T0), default=0) for ev in P[(d,t)])-64
            tb={x[0]:x for x in cls56.table(P,cm,d,b)}; tt={x[0]:x for x in cls56.table(P,cm,d,t)}
            for j,x in tb.items():
                y=tt.get(j)
                if not y or y[1]!=x[1] or cm[j+x[1]-1]['e']>W: continue
                if x[1]==1:
                    c=x[4]; sp=c['sp']; w=c['px']/sp if sp else 0
                    k='1 triangle, 1-2 spans' if sp<=2 else '2 triangle, spans <= 2 px' if w<=2 else '3 triangle, spans <= 8 px' if w<=8 else '4 triangle, wider spans'
                else:
                    g=cm[j:j+x[1]]; tot=sum(q['work'] for q in g); dr=sum(q['work'] for q in g if 8<=int(q['code'])<16 or int(q['code']) in (0x24,0x25,0x36))/tot
                    k='5 group, drawing > 60%' if dr>0.6 else '6 group, drawing 30-60%' if dr>0.3 else '7 group, drawing < 30%'
                a=out[vi][k]; a[0]+=1; a[1]+=x[2]; a[2]+=y[2]
                a=out[vi]['8 all']; a[0]+=1; a[1]+=x[2]; a[2]+=y[2]
    return out
res=[run(f,n) for f,n in zip(sys.argv[1::2],map(int,sys.argv[2::2]))]
print('time beside the running RSP task / time with the RDP alone;  '+'  |  '.join(sys.argv[1::2]))
for vi in ('off','game'):
    print(' the VI', 'off' if vi=='off' else 'on')
    for k in sorted(res[0][vi]):
        s=f'   {k[2:]:26s}'
        for r in res:
            a=r[vi].get(k)
            s+=f' | n {a[0]:4d} {a[1]/a[0]:7.0f} ticks  {a[2]/a[1]:.3f}' if a and a[0] else ' |   --'
        print(s)
