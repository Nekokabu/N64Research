import sys, collections, statistics as st
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56
names=['bar_g3395','bar_g2760','bar_f120']; ROWS=['off_tight','off_tight_fill1','off_tight_fill4','game_tight','game_tight_fill1']
cls56.OFF=0; cls56.BASE=0x500000
R=cls56.loadR(cls56.S+'range56.err')
def load(fn, N):
    cls56.N=N; P=cls56.loadP(fn); out={}
    for i,d in enumerate(names):
        for r in ROWS:
            out[(d,r)]={x[0]:x for x in cls56.table(P, R[i*2], d, r)}
    return out
C=load('/home/claude/out/final_v8/hw/task_timing_v59_ntsc_001.txt',32); import os; M=load(cls56.S+os.environ.get('MODEL','t59.txt'),0)
def kind(c, n):
    if n>1: return ('triangle + state/load commands','','')
    if not 8<=c['code']<16: return ('other','','')
    sp=c['sp']; b='0' if sp==0 else '1-2' if sp<=2 else '3-8' if sp<=8 else '9-32' if sp<=32 else '33+'
    w=c['px']/sp if sp else 0; wb='' if sp==0 else 'w<=2' if w<=2 else 'w<=8' if w<=8 else 'w<=32' if w<=32 else 'w>32'
    return ('triangle', b, wb)
g=collections.defaultdict(lambda: collections.defaultdict(lambda:[0,0.0,0.0]))
for d in names:
    for j,x in C[(d,'off_tight')].items():
        k=kind(x[4],x[1])
        for r in ROWS:
            c=C[(d,r)].get(j); m=M[(d,r)].get(j)
            if c and m and c[1]==x[1] and m[1]==x[1]:
                a=g[k][r]; a[0]+=1; a[1]+=c[2]; a[2]+=m[2]
    # ensure same set for ratio: recompute on the intersection of all rows
gi=collections.defaultdict(lambda: {r:[0,0.0,0.0] for r in ROWS})
for d in names:
    for j,x in C[(d,'off_tight')].items():
        cs=[C[(d,r)].get(j) for r in ROWS]; ms=[M[(d,r)].get(j) for r in ROWS]
        if all(cs) and all(ms) and all(q[1]==x[1] for q in cs+ms):
            k=kind(x[4],x[1])
            for r,c,m in zip(ROWS,cs,ms): a=gi[k][r]; a[0]+=1; a[1]+=c[2]; a[2]+=m[2]
print('times in ticks per item; ratios against the same items without fills (off rows against off_tight, game row against game_tight); c = console, m = model')
print(f'{"kind":32s} {"spans":5s} {"width":6s} {"n":>5s} {"c off":>7s} {"m off":>7s} {"diff":>6s} | fill1 c     m    | fill4 c     m    | VI c      m    | VI+fill1 c  m')
for k in sorted(gi):
    v=gi[k]; n=v['off_tight'][0]
    if n<20: continue
    c0=v['off_tight'][1]; m0=v['off_tight'][2]; cg=v['game_tight'][1]; mg=v['game_tight'][2]
    print(f'{k[0]:32s} {k[1]:5s} {k[2]:6s} {n:5d} {c0/n:7.0f} {m0/n:7.0f} {100*(m0/c0-1):+5.1f}% | {v["off_tight_fill1"][1]/c0:.3f} {v["off_tight_fill1"][2]/m0:.3f} | {v["off_tight_fill4"][1]/c0:.3f} {v["off_tight_fill4"][2]/m0:.3f} | {cg/c0:.3f} {mg/m0:.3f} | {v["game_tight_fill1"][1]/cg:.3f} {v["game_tight_fill1"][2]/mg:.3f}')
tc={r:sum(v[r][1] for v in gi.values()) for r in ROWS}; tm={r:sum(v[r][2] for v in gi.values()) for r in ROWS}
print('all matched: fill1 c %.3f m %.3f | fill4 c %.3f m %.3f | VI c %.3f m %.3f | VI+fill1 c %.3f m %.3f'%(tc['off_tight_fill1']/tc['off_tight'],tm['off_tight_fill1']/tm['off_tight'],tc['off_tight_fill4']/tc['off_tight'],tm['off_tight_fill4']/tm['off_tight'],tc['game_tight']/tc['off_tight'],tm['game_tight']/tm['off_tight'],tc['game_tight_fill1']/tc['game_tight'],tm['game_tight_fill1']/tm['game_tight']))
