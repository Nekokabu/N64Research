# kind60.py <console> <model> : task_timing v60 (v59 with HW/rows changed): loss to cache fills per fill and per kind of command
import sys, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56
names=['bar_g3395','bar_g2760','bar_f120']
import os
ROWS=os.environ.get('ROWS','off_tight,off_tight_seq1,off_tight_seq4,off_tight_fill1,game_tight,game_tight_seq1').split(',')
BASE={r:('game_tight' if r.startswith('game_tight_') else 'off_short' if r.startswith('off_short_') else 'off_tight') for r in ROWS}   # v71: the short loop's rows against the short loop
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.split('\t')
        if f[0]=='T': d[(f[1],f[2])].append((int(f[6]),int(f[10])))
    return {k:(sum(x[0] for x in v)/len(v),sum(x[1] for x in v)/len(v)) for k,v in d.items()}
c=T(sys.argv[1]); m=T(sys.argv[2])
print('whole lists: t_dp, ratio to the row without fills, ticks lost per fill, ticks per fill (round / fills)')
for d in names:
    for r in ROWS:
        a=c[(d,r)]; q=m[(d,r)]; a0=c[(d,BASE[r])][0]; q0=m[(d,BASE[r])][0]
        print(f'{d:10s} {r:16s} console {a[0]:8.0f} {a[0]/a0:.3f} {(a[0]-a0)/a[1] if a[1] else 0:5.2f} {a[0]/a[1] if a[1] else 0:5.1f} | model {100*(q[0]/a[0]-1):+5.1f}% {q[0]/q0:.3f} {(q[0]-q0)/q[1] if q[1] else 0:5.2f} {q[0]/q[1] if q[1] else 0:5.1f}')
cls56.OFF=0; cls56.BASE=0x500000
R=cls56.loadR(cls56.S+'range56.err')
def load(fn, N):
    cls56.N=N; P=cls56.loadP(fn)
    return {(d,r):{x[0]:x for x in cls56.table(P, R[i*2], d, r)} for i,d in enumerate(names) for r in ROWS}
C=load(sys.argv[1],32); M=load(sys.argv[2],0)
LOAD={0x33,0x34,0x30}
USE=os.environ.get('NAMES','').split(',') if os.environ.get('NAMES') else names
b=collections.defaultdict(lambda: {r:[0,0.0,0.0] for r in ROWS})
for i,d in enumerate(names):
    cm=R[i*2]
    if 'USE' in globals() and d not in USE: continue
    for j,x in C[(d,'off_tight')].items():
        cs=[C[(d,r)].get(j) for r in ROWS]; ms=[M[(d,r)].get(j) for r in ROWS]
        if not (all(cs) and all(ms) and all(q[1]==x[1] for q in cs+ms)): continue
        g=cm[j:j+x[1]]; tot=sum(q['work'] for q in g)
        draw=sum(q['work'] for q in g if 8<=int(q['code'])<16 or int(q['code']) in (0x24,0x25,0x36))
        if x[1]==1:
            sp=x[4]['sp']; w=x[4]['px']/sp if sp else 0
            k='1 triangle, 1-2 spans' if sp<=2 else '2 triangle, spans <= 2 px' if w<=2 else '3 triangle, spans <= 8 px' if w<=8 else '4 triangle, wider spans'
        else:
            sh=draw/tot; k='5 group, drawing > 60%' if sh>0.6 else '6 group, drawing 30-60%' if sh>0.3 else '7 group, drawing < 30%'
        for r,cc,mm in zip(ROWS,cs,ms): a=b[k][r]; a[0]+=1; a[1]+=cc[2]; a[2]+=mm[2]
USE=os.environ.get('NAMES','').split(',') if os.environ.get('NAMES') else names
print('per kind (the same items in every row): ratio to the row without fills, console / model; lists', USE)
print(f'{"kind":28s} {"n":>4s} {"off c":>6s} {"m":>6s} | '+' | '.join(f'{r[4:] if r.startswith("off_") else r:>14s}' for r in ROWS[1:]))
for k in sorted(b):
    v=b[k]; n=v['off_tight'][0]
    print(f'{k[2:]:28s} {n:4d} {v["off_tight"][1]/n:6.0f} {v["off_tight"][2]/n:6.0f} | '+' | '.join(f'{v[r][1]/v[BASE[r]][1]:.3f}  {v[r][2]/v[BASE[r]][2]:.3f} ' for r in ROWS[1:]))
