import sys, re, statistics as st, collections
def loadS(fn):
    Sx={}
    for l in open(fn, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='S' and len(f)>4: Sx.setdefault((f[1], f[2]), []).append({int(c):(int(t),int(d)) for t,d,c in (x.split(':') for x in f[5:])})
    return Sx
hw=loadS(sys.argv[1]); mo=loadS(sys.argv[2]); on_name=sys.argv[4]; base=int(sys.argv[5],16); names=sys.argv[6].split(',')
runs=[]; cur=None; last=1<<30
for l in open(sys.argv[3], errors='replace'):
    if not l.startswith('RANGE'): continue
    f=l.split(); a=int(f[1],16); e=int(f[2],16)
    if not (base <= a < base+0x1A0000): last=1<<30; cur=None; continue
    if a < last and (cur is None or a < last - 0x1000): cur=[]; runs.append(cur)
    last=a
    kv=dict(x.split('=') for x in f[4:])
    cur.append((e-base, int(f[3],16), int(kv['cyc']), int(kv['ir']), int(kv['zc']), int(kv['zu']), int(kv['work'])))
print('frozen runs in the log', len(runs))
def cls(code,cyc,ir,zc,zu):
    kind='fillrect' if code==0x36 else 'texrect' if code in (0x24,0x25) else ('tri'+('T' if code&2 else '')+('Z' if code&1 else '')) if 8<=code<16 else f'cmd{code:02x}'
    mode=('1cyc','2cyc','copy','fill')[cyc]
    return f'{mode:4s} {kind:8s} ir{ir} zc{zc} zu{zu}'
res=collections.defaultdict(list); resm=collections.defaultdict(list)
for i,d in enumerate(names):
    cmds=runs[i*2]   # the first frozen run of the dump (VI off pass)
    a=hw[(d,'off_trace+bigfifo+frozen')][-1]; b=hw[(d,on_name)][-1]
    ma=mo[(d,'off_trace+bigfifo+frozen')][-1]; mb=mo[(d,on_name)][-1]
    for c in a:
        if c not in b or a[c][0]<=0: continue
        cand=[x for x in cmds if c-300 <= x[0] <= c]
        if not cand: continue
        x=min(cand, key=lambda x: abs(x[6]/4 - a[c][1]))
        if abs(x[6]/4 - a[c][1]) > 0.25*a[c][1]: continue
        k=cls(*x[1:6]); res[k].append((a[c][1], b[c][1]/a[c][1]))
        if x[0] in ma and x[0] in mb: resm[k].append(mb[x[0]][1]/ma[x[0]][1])
print(f'{"class":34s} {"n":>4s} {"ticks(med)":>10s}  console ratio p25 / median / p75    model median')
for k in sorted(res, key=lambda k:-len(res[k])):
    r=sorted(q for l,q in res[k]); n=len(r)
    if n<3: continue
    pic=[q for q in r if q>1.06]
    print(f'{k:34s} {n:4d} {st.median(l for l,q in res[k]):10.0f}  {r[n//4]:.3f} / {st.median(r):.3f} / {r[3*n//4]:.3f}   in picture {st.median(pic) if pic else 0:.3f} (n {len(pic)})   ' + (f'{st.median(resm[k]):.3f}' if resm[k] else '-'))
