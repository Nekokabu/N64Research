import sys, os, numpy as np, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56
feat=['tri','tiny (1-2 spans)','h w1','h w2','h w3-8','h w9-16','h w17+','p w1','p w2','p w3-4','p w5-8','p w9-16','p w17+','px in w17+']
def rows(hw, names, rng, off, base):
    cls56.OFF=off; cls56.BASE=base
    P=cls56.loadP(hw); R=cls56.loadR(cls56.S+rng); out=[]
    for i,d in enumerate(names):
        for x in cls56.table(P, R[i*2], d, 'off_tight'):
            c=x[4]
            if x[1]!=1 or not 8<=c['code']<16: continue
            k=f"{('1cyc','2cyc','copy','fill')[int(c['cyc'])]} ir{int(c['ir'])} zc{int(c['zc'])} zu{int(c['zu'])}"
            out.append((k, d, [(x[2]-x[3])*4/3, 1.0, 1.0 if c['sp']<=2 else 0.0]+[c[f'h{n}'] for n in range(5)]+[c[f'p{n}'] for n in range(6)]+[c['wide']], x[2]*4/3))
    return out
F='/home/claude/out/final_v8/hw/'
sets=[('v56',rows(F+'task_timing_v56_ntsc_001.txt', ['bar_g3395','bar_g2760','bar_f120'], 'range56.err', 30, 0x500000)),
      ('v57',rows(F+'task_timing_v57_ntsc_001.txt', ['bar_g3022','bar_g3432','bar_s1716','bar_f135','bar_f146'], 'range57.err', 0, 0x500000)),
      ('v58',rows(F+'task_timing_v58_ntsc_001.txt', ['dk_f32','dk_f120','dk_f211','dk_f330'], 'range58.err', 0, 0x100000))]
if __name__=='__main__':
  for k in sorted({r[0] for n,s in sets for r in s}):
    ms=[np.array([r[2] for r in s if r[0]==k]).reshape(-1,15) for n,s in sets]
    al=np.vstack(ms)
    if len(al)<100: continue
    use=[j for j in range(14) if np.abs(al[:,j+1]).sum()>=40]
    if 0 in use and 1 in use and al[:,2].sum()==len(al): use.remove(1)
    cols=[u+1 for u in use]
    def fit(M):
        if len(M)<60: return None
        return np.linalg.lstsq(M[:,cols], M[:,0], rcond=None)[0]
    cs=[fit(m) for m in ms]; call=fit(al)
    X=al[:,cols]; res=al[:,0]-X@call
    se=np.sqrt(np.sum(res**2)/max(1,len(al)-len(use))*np.diag(np.linalg.pinv(X.T@X)))
    tc=sum(r[3] for n,s in sets for r in s if r[0]==k)
    print(f'{k}: triangles {" + ".join(str(len(m)) for m in ms)};  console - model before {al[:,0].sum()/tc*100:+.1f}% of the console time, rms {np.sqrt(np.mean(al[:,0]**2)):.0f} -> {np.sqrt(np.mean(res**2)):.0f} clocks')
    for j,u in enumerate(use):
        print(f'     {feat[u]:18s} n {al[:,u+1].sum():7.0f}  '+'  '.join(f'{n} {c[j]:+7.2f}' if c is not None and np.abs(m[:,u+1]).sum()>=20 else f'{n}    --  ' for (n,_),c,m in zip(sets,cs,ms))+f'   all {call[j]:+7.2f} ± {se[j]:.2f}')
