# per-event loss in RDP clocks = round x (1 - 1/ratio) x 4/3, round = the row's own t_dp / fills (console and model each with its own)
import sys, re, collections
def load(fn):
    rounds=collections.defaultdict(list); kinds={}; hdr=None
    for l in open(fn):
        f=l.split()
        if l.startswith('bar_') and 'console' in l and f[1] not in ('off_tight','game_tight'):
            rounds[f[1]].append((float(f[6]), float(f[12])))
        if l.startswith('kind '): hdr=[x.strip() for x in l.split('|')[1:]]
        if l.startswith('triangle') or l.startswith('group'):
            p=l.split('|'); kinds[p[0][:28].strip()]=[tuple(float(x) for x in q.split()) for q in p[1:]]
    return {k:(sum(a for a,b in v)/len(v), sum(b for a,b in v)/len(v)) for k,v in rounds.items()}, kinds, hdr
for fn in sys.argv[1:]:
    rounds,kinds,hdr=load(fn); print(fn, ' rounds (console, model):', {k:(round(a,1),round(b,1)) for k,a_b in rounds.items() for a,b in [a_b]})
    for k,v in kinds.items():
        s=f'  {k:26s}'
        for h,(c,m) in zip(hdr,v):
            name=('off_'+h if not h.startswith('game') else h).strip(); FPR=2 if 'x2@' in name else 1
            if name in rounds:
                rc,rm=rounds[name]; s+=f' | {h}: c {rc*(1-1/c)*4/3:5.1f} m {rm*(1-1/m)*4/3:5.1f}'
        print(s)
