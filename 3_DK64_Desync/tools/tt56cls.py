import sys, statistics as st, collections
S='/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad/'
import os
N=32; OFF=int(os.environ.get("OFF","30")); BASE=int(os.environ.get("BASE","0x500000"),16)
def loadP(fn):
    P={}
    for l in open(fn, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='P' and len(f)>5:
            t=c=0; rows=[]
            for tok in f[5].split():
                a,b=(int(x,16) for x in tok.split('.')[:2]); t+=a; c+=b   # v71 adds a third field (rounds)
                if b: rows.append((t,c+OFF))
            P.setdefault((f[1], f[2].replace('+bigfifo+frozen','').replace('+bigfifo','')),[]).append(rows)
    return P
def loadR(fn):
    runs=[]; cur=None; last=1<<30
    for l in open(fn, errors='replace'):
        if not l.startswith('RANGE'): continue
        f=l.split(); a=int(f[1],16); e=int(f[2],16)
        if not (BASE <= a < BASE+0x1A0000): last=1<<30; cur=None; continue
        if cur is None or a < last - 0x1000: cur=[]; runs.append(cur)
        last=a; kv=dict(x.split('=') for x in f[4:])
        c=dict(s=(a-BASE)//8, e=(e-BASE)//8, code=int(f[3],16)); c.update({k:float(v) for k,v in kv.items()}); c['work']/=4.0
        cur.append(c)
    return runs
def table(P, cmds, d, row):
    outs=[]
    for rows in P[(d,row)]:
        res=[]; i=0
        for j,c in enumerate(cmds):
            if c['e']-c['s']<10: continue
            while i<len(rows) and rows[i][1]<=c['s']+N: i+=1
            res.append((j, rows[i][0] if i<len(rows) else None))
        outs.append({j:(t2-t,j2) for (j,t),(j2,t2) in zip(res,res[1:]) if t is not None and t2 is not None})
    tab=[]
    for j in outs[0]:
        if all(j in o for o in outs):
            j2=outs[0][j][1]; tab.append((j, j2-j, st.mean(o[j][0] for o in outs), sum(c['work'] for c in cmds[j:j2]), cmds[j]))
    return tab
if __name__=='__main__':
    names=sys.argv[2].split(','); P=loadP(sys.argv[1]); R=loadR(sys.argv[3]); row=sys.argv[4] if len(sys.argv)>4 else 'off_tight'
    g=collections.defaultdict(list)
    for i,d in enumerate(names):
        for x in table(P, R[i*2], d, row):
            c=x[4]
            if x[1]!=1 or not 8<=c['code']<16: continue
            sp=c['sp']; b='1-2' if sp<=2 else '3-8' if sp<=8 else '9-32' if sp<=32 else '33+'
            z='-' if c['zpx']<=0 else 'all pass' if c['zok']==c['zpx'] else 'all fail' if c['zok']==0 else 'part'
            g[(f"{('1cyc','2cyc','copy','fill')[int(c['cyc'])]} ir{int(c['ir'])} zc{int(c['zc'])} zu{int(c['zu'])}", b, z)].append(x)
    print(f'{"mode":22s} {"spans":5s} {"depth":9s} {"n":>5s} {"sp/tri":>6s} {"px/tri":>7s} {"console":>8s} {"model":>8s} {"diff":>7s}  ticks/tri short(-)')
    for k in sorted(g):
        v=g[k]
        if len(v)<8: continue
        c=sum(x[2] for x in v); m=sum(x[3] for x in v)
        print(f'{k[0]:22s} {k[1]:5s} {k[2]:9s} {len(v):5d} {st.mean(x[4]["sp"] for x in v):6.1f} {st.mean(x[4]["px"] for x in v):7.1f} {c/len(v):8.0f} {m/len(v):8.0f} {100*(m/c-1):+6.1f}%  {(m-c)/len(v):+7.0f}')
