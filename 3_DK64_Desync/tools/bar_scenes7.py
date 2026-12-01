# bar_scenes7.py <console frames> <model frames> [first scene number]: in-game logger, scene by scene (a scene ends at a
# frame of more than 10 VI): frames, VI, mean rsp / busy / dp / next go / cpu gap (VI), frame lengths
import re, sys, collections
def segs(fn):
    rows=[]
    for l in open(fn):
        if re.match(r'^\s*\d+\s+\d+', l):
            r=l.split()
            try: rows.append(dict(vi=int(r[1]),rsp=float(r[2]),busy=float(r[3]),dp=float(r[6]),nxt=float(r[7]),gap=float(r[8])))
            except: rows.append(dict(vi=int(r[1]),nxt=float('nan')))
    out=[];cur=[]
    for r in rows:
        cur.append(r)
        if r['nxt']!=r['nxt'] or r['nxt']>10: out.append(cur);cur=[]
    if cur: out.append(cur)
    return [s for s in out if len(s)>20]
H=segs(sys.argv[1]); M=segs(sys.argv[2]); first=int(sys.argv[3]) if len(sys.argv)>3 else 1
mean=lambda X,f: sum(r[f] for r in X)/len(X)
for k in range(min(len(H),len(M))):
    h=H[k][:-1]; m=M[k][:-1]
    span=min(h[-1]['vi']-h[0]['vi'], m[-1]['vi']-m[0]['vi'])       # the same stretch of VI from the scene's first frame
    h=[r for r in h if r['vi']-h[0]['vi']<=span]; m=[r for r in m if r['vi']-m[0]['vi']<=span]
    print(f'scene {first+k}: {span} VI, frames console {len(h)} model {len(m)} ({len(m)-len(h):+d}) | '+' '.join(f'{f} {mean(h,f):.3f}/{mean(m,f):.3f} ({100*(mean(m,f)/mean(h,f)-1):+.1f}%)' for f in ('rsp','busy','dp','nxt','gap')))
    print('    frame lengths (VI): console', dict(sorted(collections.Counter(round(r['nxt']) for r in h).items())), ' model', dict(sorted(collections.Counter(round(r['nxt']) for r in m).items())))
