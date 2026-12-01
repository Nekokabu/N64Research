import sys, io, contextlib, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
with contextlib.redirect_stdout(io.StringIO()): import cls59
import os
from cls59 import C, M, R, names, ROWS
LOAD={0x33,0x34,0x30}
b=collections.defaultdict(lambda: {r:[0,0.0,0.0] for r in ROWS}); w=collections.defaultdict(lambda:[0.0,0.0,0.0])
for i,d in enumerate(names):
    cm=R[i*2]
    for j,x in C[(d,'off_tight')].items():
        if x[1]<2: continue
        cs=[C[(d,r)].get(j) for r in ROWS]; ms=[M[(d,r)].get(j) for r in ROWS]
        if not (all(cs) and all(ms) and all(q[1]==x[1] for q in cs+ms)): continue
        g=cm[j:j+x[1]]; tot=sum(c['work'] for c in g)
        draw=sum(c['work'] for c in g if 8<=int(c['code'])<16 or int(c['code']) in (0x24,0x25,0x36)); ld=sum(c['work'] for c in g if int(c['code']) in LOAD)
        sh=1-draw/tot; k='drawing < 30%' if sh>0.7 else 'drawing 30-60%' if sh>0.4 else 'drawing > 60%'
        for r,c,m in zip(ROWS,cs,ms): a=b[k][r]; a[0]+=1; a[1]+=c[2]; a[2]+=m[2]
        w[k][0]+=draw; w[k][1]+=ld; w[k][2]+=tot-draw-ld
print('groups (a triangle and the commands up to the next triangle) by the share of drawing in the model work; ratios as in the class table')
for k in sorted(b):
    v=b[k]; n=v['off_tight'][0]; c0=v['off_tight'][1]; m0=v['off_tight'][2]; cg=v['game_tight'][1]; mg=v['game_tight'][2]; t=sum(w[k])
    print(f'{k:15s} n {n:3d} work: drawing {100*w[k][0]/t:3.0f}% loads {100*w[k][1]/t:3.0f}% sync/state {100*w[k][2]/t:3.0f}% | c off {c0/n:6.0f} m off {m0/n:6.0f} ({100*(m0/c0-1):+.1f}%) | fill1 c {v["off_tight_fill1"][1]/c0:.3f} m {v["off_tight_fill1"][2]/m0:.3f} | fill4 c {v["off_tight_fill4"][1]/c0:.3f} m {v["off_tight_fill4"][2]/m0:.3f} | VI c {cg/c0:.3f} m {mg/m0:.3f} | VI+fill1 c {v["game_tight_fill1"][1]/cg:.3f} m {v["game_tight_fill1"][2]/mg:.3f}')
