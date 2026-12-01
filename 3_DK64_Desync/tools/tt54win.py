import sys, collections
S='/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad/'
def loadQ(fn):
    Q={}
    for l in open(fn, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='Q' and len(f)>5:
            t=p=c=0; rows=[]
            for tok in f[5].split():
                a,b,d=(int(x,16) for x in tok.split('.')); t+=a;p+=b;c+=d; rows.append((t,p,c))
            Q[(f[1],f[2])]=rows
    return Q
h=loadQ('/home/claude/out/final_v8/hw/task_timing_v54_ntsc_001.txt'); m=loadQ('/home/claude/out/task_timing_v54/ares_reference.txt')
runs=[]; cur=None; last=1<<30
for l in open(S+'range54.err', errors='replace'):
    if not l.startswith('RANGE'): continue
    f=l.split(); a=int(f[1],16); e=int(f[2],16)
    if not (0x500000 <= a < 0x600000): last=1<<30; cur=None; continue
    if cur is None or a < last - 0x1000: cur=[]; runs.append(cur)
    last=a; kv=dict(x.split('=') for x in f[4:])
    cur.append((a-0x500000, e-0x500000, int(f[3],16), int(kv['work']), int(kv['sp']), int(kv['px']), int(kv['cyc'])))
names=['bar_g2760','bar_g3022','bar_g3395','bar_g3432']
def t_at(rows, target):
    for t,p,c in rows:
        if c>=target: return t
    return None
W=int(sys.argv[2]) if len(sys.argv)>2 else 4096
d=sys.argv[1]; cmds=runs[names.index(d)*2]; a=h[(d,'off_trace')]; b=m[(d,'off_trace')]; tot=cmds[-1][1]
print(d, 'list bytes', tot, 'commands', len(cmds))
print('  window       console   model  diff | model work | tris (0 spans) spans pixels | 2f  35  27  3d  33/34  24/25 other')
prev=None
for c0 in range(0, tot, W):
    th0=t_at(a,c0+208); th1=t_at(a,c0+W+208); tm0=t_at(b,c0); tm1=t_at(b,c0+W)
    if None in (th0,th1,tm0,tm1): continue
    x=[q for q in cmds if c0<=q[0]<c0+W]
    cnt=collections.Counter(q[2] for q in x)
    tris=[q for q in x if 8<=q[2]<16]
    oth=len(x)-len(tris)-cnt[0x2f]-cnt[0x35]-cnt[0x27]-cnt[0x3d]-cnt[0x33]-cnt[0x34]-cnt[0x24]-cnt[0x25]
    print(f'  {c0:6d} {th1-th0:8d} {tm1-tm0:8d} {100*((tm1-tm0)/max(1,th1-th0)-1):+6.1f}% | {sum(q[3] for q in x)/4:8.0f} | {len(tris):3d} ({sum(1 for q in tris if q[4]==0):3d}) {sum(q[4] for q in tris):5d} {sum(q[5] for q in tris):6d} | {cnt[0x2f]:3d} {cnt[0x35]:3d} {cnt[0x27]:3d} {cnt[0x3d]:3d} {cnt[0x33]+cnt[0x34]:3d} {cnt[0x24]+cnt[0x25]:3d} {oth:3d}')
