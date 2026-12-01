import sys, os, numpy as np, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56
feat=['tri','tiny (1-2 spans)','h w1','h w2','h w3-8','h w9-16','h w17+','p w1','p w2','p w3-4','p w5-8','p w9-16','p w17+','px in w17+']
def rows(hw, names, rng, off):
    cls56.OFF=off
    P=cls56.loadP(hw); R=cls56.loadR(cls56.S+rng); out=[]
    for i,d in enumerate(names):
        for x in cls56.table(P, R[i*2], d, 'off_tight'):
            c=x[4]
            if x[1]!=1 or not 8<=c['code']<16 or c['zpx']<=0: continue
            k=f"{('1cyc','2cyc')[int(c['cyc'])]} ir{int(c['ir'])} zc{int(c['zc'])} zu{int(c['zu'])}"
            out.append((k, d, [(x[2]-x[3])*4/3, 1.0, 1.0 if c['sp']<=2 else 0.0]+[c[f'h{n}'] for n in range(5)]+[c[f'p{n}'] for n in range(6)]+[c['wide']], x[2]*4/3))
    return out
F='/home/claude/out/final_v8/hw/'
A=rows(F+'task_timing_v56_ntsc_001.txt', ['bar_g3395','bar_g2760','bar_f120'], 'range56.err', 30)
B=rows(F+'task_timing_v57_ntsc_001.txt', ['bar_g3022','bar_g3432','bar_s1716','bar_f135','bar_f146'], 'range57.err', 0)
for k in sorted({r[0] for r in A+B}):
    a=np.array([r[2] for r in A if r[0]==k]); b=np.array([r[2] for r in B if r[0]==k])
    if len(a)<100 or len(b)<100: continue
    al=np.vstack([a,b]); use=[j for j in range(al.shape[1]-1) if np.abs(al[:,j+1]).sum()>=40]
    def fit(M): return np.linalg.lstsq(M[:,[u+1 for u in use]], M[:,0], rcond=None)[0]
    ca=fit(a); cb=fit(b); call=fit(al)
    X=al[:,[u+1 for u in use]]; res=al[:,0]-X@call
    se=np.sqrt(np.sum(res**2)/(len(al)-len(use))*np.diag(np.linalg.inv(X.T@X)))
    tc=sum(r[3] for r in A+B if r[0]==k)
    print(f'{k}: triangles {len(a)} + {len(b)};  residual sum before {al[:,0].sum()/tc*100:+.1f}% of the console time;  v56 fit applied to v57: rms {np.sqrt(np.mean(b[:,0]**2)):.0f} -> {np.sqrt(np.mean((b[:,0]-b[:,[u+1 for u in use]]@ca)**2)):.0f} clocks, mean {b[:,0].mean():+.1f} -> {(b[:,0]-b[:,[u+1 for u in use]]@ca).mean():+.1f}')
    for j,u in enumerate(use): print(f'     {feat[u]:18s} n {al[:,u+1].sum():7.0f}   v56 {ca[j]:+7.2f}   v57 {cb[j]:+7.2f}   all {call[j]:+7.2f} ± {se[j]:.2f}')
