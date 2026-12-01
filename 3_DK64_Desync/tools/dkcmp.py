import sys, re, statistics as st
def load(fn):
    rows=[]
    for l in open(fn):
        if re.match(r'^\s*\d+\s+\d+', l):
            r=l.split()
            try: rows.append(dict(n=int(r[0]), vi=int(r[1]), rsp=float(r[2]), busy=float(r[3]), segs=int(r[4]), y=int(r[5]), dp=float(r[6]), nxt=float(r[7]), gap=float(r[8]), aud=int(r[9]), pin=int(r[10]) if len(r)>10 else 0, pib=int(r[11]) if len(r)>11 else 0, pit=float(r[12]) if len(r)>12 else 0.001))
            except (ValueError, IndexError): pass
    return rows
h=load(sys.argv[1]); m=load(sys.argv[2]); n=min(len(h),len(m))-1
lim=int(sys.argv[3]) if len(sys.argv)>3 and sys.argv[3].isdigit() else n
h=h[2:min(n,lim)]; m=m[2:min(n,lim)]
def d(r): return round(r['nxt'])
print('frames', len(h))
for k in ('rsp','busy','dp','nxt','gap','pit'):
    a=[x[k] for x in h]; b=[x[k] for x in m]
    print(f'  {k:5s} console mean {st.mean(a):.4f}  model {st.mean(b):.4f}  {100*(st.mean(b)/st.mean(a)-1):+.2f}%   per-frame diff: median {st.median(y-x for x,y in zip(a,b)):+.4f}  p10 {sorted(y-x for x,y in zip(a,b))[len(a)//10]:+.4f}  p90 {sorted(y-x for x,y in zip(a,b))[9*len(a)//10]:+.4f}')
same=[(x,y) for x,y in zip(h,m) if d(x)==d(y)]; up=[(x,y) for x,y in zip(h,m) if d(y)>d(x)]; dn=[(x,y) for x,y in zip(h,m) if d(y)<d(x)]
print('same delta', len(same), ' model longer', len(up), ' model shorter', len(dn))
for name,grp in (('same',same),('model longer',up),('model shorter',dn)):
    if not grp: continue
    print(' ', name)
    for k in ('rsp','dp','nxt','pit','pib','aud','y'):
        print(f'    {k:4s} console {st.mean(x[k] for x,y in grp):9.4f}  model {st.mean(y[k] for x,y in grp):9.4f}  diff {st.mean(y[k]-x[k] for x,y in grp):+.4f}')
    # what follows the DP interrupt: time from dp to next go
    print(f'    dp->next go: console {st.mean(x["nxt"]-x["dp"] for x,y in grp):.4f}  model {st.mean(y["nxt"]-y["dp"] for x,y in grp):.4f}')
if '-v' in sys.argv:
    for x,y in up+dn: print(f'   f{x["n"]:4d} console rsp {x["rsp"]:.3f} dp {x["dp"]:.3f} nxt {x["nxt"]:.3f} pi {x["pit"]:.3f}/{x["pib"]} | model rsp {y["rsp"]:.3f} dp {y["dp"]:.3f} nxt {y["nxt"]:.3f} pi {y["pit"]:.3f}/{y["pib"]}')
