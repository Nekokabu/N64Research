import re, sys, collections
def segs(fn):
    rows=[]
    for l in open(fn):
        if re.match(r'^\s*\d+\s+\d+', l):
            r=l.split()
            try: rows.append(dict(rsp=float(r[2]),busy=float(r[3]),y=int(r[5]),dp=float(r[6]),nxt=float(r[7])))
            except: rows.append(dict(nxt=float('nan')))
    out=[];cur=[]
    for r in rows:
        cur.append(r)
        if r['nxt']!=r['nxt'] or r['nxt']>10: out.append(cur);cur=[]
    if cur: out.append(cur)
    return [s for s in out if len(s)>20]
H=segs('hw/bar_tasklog_hw_005_normal_frames.txt')
for fn in sys.argv[1:]:
    M=segs(fn); s=fn.split('/')[-2].ljust(8)
    for k in (0,1):
        x=M[k][:-1]; h=H[k][:-1]; m=lambda S,f: sum(r[f] for r in S)/len(S)
        s+=f' | scene {k+1}: {len(x)+1} frames (console {len(h)+1}), busy {100*(m(x,"busy")/m(h,"busy")-1):+.1f}% dp {100*(m(x,"dp")/m(h,"dp")-1):+.1f}%'
    print(s)
