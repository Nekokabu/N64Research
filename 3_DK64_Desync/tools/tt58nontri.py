import sys, os, numpy as np, collections, statistics as st
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56
F='/home/claude/out/final_v8/hw/'
D=[('v56',F+'task_timing_v56_ntsc_001.txt', ['bar_g3395','bar_g2760','bar_f120'], 'range56.err', 30, 0x500000),
   ('v57',F+'task_timing_v57_ntsc_001.txt', ['bar_g3022','bar_g3432','bar_s1716','bar_f135','bar_f146'], 'range57.err', 0, 0x500000),
   ('v58',F+'task_timing_v58_ntsc_001.txt', ['dk_f32','dk_f120','dk_f211','dk_f330'], 'range58.err', 0, 0x100000)]
def key(c):
    sp=c['sp']; b=0 if sp<=2 else 1 if sp<=8 else 2 if sp<=32 else 3
    z=0 if c.get('zpx',0)<=0 else 1 if c['zok']==c['zpx'] else 2 if c['zok']==0 else 3
    return (int(c['cyc']),int(c['ir']),int(c['zc']),int(c['zu']),b,z)
NAME={0x24:'tex rect',0x25:'tex rect flip',0x26:'sync load',0x27:'sync pipe',0x28:'sync tile',0x29:'sync full',0x2d:'scissor',0x2f:'other modes',0x30:'load tlut',0x32:'set tile size',0x33:'load block',0x34:'load tile',0x35:'set tile',0x36:'fill rect',0x37:'fill colour',0x38:'fog colour',0x39:'blend colour',0x3a:'prim colour',0x3b:'env colour',0x3c:'combine',0x3d:'texture image',0x3e:'depth image',0x3f:'colour image',0x2a:'key gb',0x2b:'key r',0x2c:'convert',0x2e:'prim depth'}
res={}
for tag,hw,names,rng,off,base in D:
    cls56.OFF=off; cls56.BASE=base
    P=cls56.loadP(hw); R=cls56.loadR(cls56.S+rng); G=[]; ratio=collections.defaultdict(list)
    for i,d in enumerate(names):
        cm=R[i*2]
        for x in cls56.table(P, cm, d, 'off_tight'):
            j,n,con,mod,c=x
            if not 8<=c['code']<16: continue
            if n==1: ratio[key(c)].append((con,mod))
            else: G.append((d,con,c,cm[j+1:j+n]))
    r={k:sum(a for a,b in v)/sum(b for a,b in v) for k,v in ratio.items() if len(v)>=5}
    tot=collections.Counter(); rows=[]
    sc=sum(a for v in ratio.values() for a,b in v); sm=sum(b for v in ratio.values() for a,b in v)
    for d,con,c,rest in G:
        tri=c['work']*r.get(key(c), sc/sm); w=collections.Counter(); n=collections.Counter()
        for q in rest: w[int(q['code'])]+=q['work']; n[int(q['code'])]+=1
        rows.append((con-tri, w, n)); tot.update(n)
    res[tag]=(rows,tot,sc,sm)
    cn=sum(a for a,_,_ in rows); mn=sum(sum(w.values()) for _,w,_ in rows)
    print(f'{tag}: single triangles console {sc:.0f} model {sm:.0f} ({100*(sm/sc-1):+.1f}%);  groups {len(rows)}: commands other than the triangle console {cn:.0f} model {mn:.0f} ticks ({100*(mn/cn-1):+.1f}%)')
ops=sorted({o for t in res for o in res[t][1]})
def fit(rows, ops):
    X=np.array([[n[o] for o in ops] for _,w,n in rows],float); y=np.array([a for a,_,_ in rows])
    use=[i for i in range(len(ops)) if X[:,i].sum()>=30]
    c=np.linalg.lstsq(X[:,use],y,rcond=None)[0]; out=[None]*len(ops)
    rs=y-X[:,use]@c; se=np.sqrt(np.sum(rs**2)/max(1,len(y)-len(use))*np.diag(np.linalg.pinv(X[:,use].T@X[:,use])))
    for k,i in enumerate(use): out[i]=(c[k],se[k])
    return out
print('console ticks per command (least squares on the groups) | model ticks per command (mean) | count')
fits={t:fit(res[t][0],ops) for t in res}
for i,o in enumerate(ops):
    s=f'{o:02x} {NAME.get(o,"?"):14s}'
    for t in res:
        rows,tot=res[t][0],res[t][1]; f=fits[t][i]
        mw=sum(w[o] for _,w,_ in rows)/max(1,tot[o])
        s+=f' | {t} '+(f'{f[0]:7.1f}±{f[1]:4.1f}' if f else '     --     ')+f' model {mw:7.1f} n {tot[o]:5d}'
    print(s)
