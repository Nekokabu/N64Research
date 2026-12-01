import collections, sys
S='/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad/'
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.split('\t')
        if f[0]=='T': d[(f[1],f[2])].append((int(f[6]),int(f[10])))
    return {k:(sum(x[0] for x in v)/len(v),sum(x[1] for x in v)/len(v)) for k,v in d.items()}
c=T('/home/claude/out/final_v8/hw/task_timing_v59_ntsc_001.txt'); ms=[T(S+f) for f in sys.argv[1:]]
print('list       row               console ratio loss/fill | '+' | '.join(f'{f}: diff ratio loss/fill' for f in sys.argv[1:]))
for d in ['bar_g3395','bar_g2760','bar_f120']:
    for r in ['off_tight','off_tight_fill1','off_tight_fill4','game_tight','game_tight_fill1']:
        b='off_tight' if r.startswith('off') else 'game_tight'
        a=c[(d,r)]; a0=c[(d,b)][0]
        s=f'{d:10s} {r:17s} {a[0]:8.0f} {a[0]/a0:.3f} {(a[0]-a0)/a[1] if a[1] else 0:5.2f}'
        for m in ms:
            q=m[(d,r)]; q0=m[(d,b)][0]; s+=f' | {100*(q[0]/a[0]-1):+5.1f}% {q[0]/q0:.3f} {(q[0]-q0)/q[1] if q[1] else 0:5.2f}'
        print(s)
