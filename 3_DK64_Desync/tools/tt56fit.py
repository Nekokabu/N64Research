import sys, numpy as np, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
from cls56 import *
names=['bar_g3395','bar_g2760','bar_f120']
P=loadP('/home/claude/out/final_v8/hw/task_timing_v56_ntsc_001.txt'); R=loadR(S+(sys.argv[1] if len(sys.argv)>1 else 'range56.err'))
feat=['tri','h w1','h w2','h w3-8','h w9-16','h w17+','p w1','p w2','p w3-4','p w5-8','p w9-16','p w17+','px in w17+']
g=collections.defaultdict(list)
for i,d in enumerate(names):
    for x in table(P, R[i*2], d, 'off_tight'):
        c=x[4]
        if x[1]!=1 or not 8<=c['code']<16 or c['zpx']<=0: continue
        k=f"{('1cyc','2cyc')[int(c['cyc'])]} ir{int(c['ir'])} zc{int(c['zc'])} zu{int(c['zu'])}"
        g[k].append([(x[2]-x[3])*4/3, 1.0]+[c[f'h{n}'] for n in range(5)]+[c[f'p{n}'] for n in range(6)]+[c['wide']])
for k,v in g.items():
    if len(v)<100: continue
    A=np.array(v); y=A[:,0]; X=A[:,1:]
    use=[j for j in range(X.shape[1]) if np.abs(X[:,j]).sum()>= (30 if j else 1)]
    co,res,rk,sv=np.linalg.lstsq(X[:,use],y,rcond=None); pred=X[:,use]@co
    se=np.sqrt(np.sum((y-pred)**2)/(len(y)-len(use))*np.diag(np.linalg.inv(X[:,use].T@X[:,use])))
    print(f'{k}  n {len(v)}  rms {np.sqrt(np.mean(y**2)):.0f} -> {np.sqrt(np.mean((y-pred)**2)):.0f} clocks;  count of each feature and its correction in clocks (console - model)')
    for j,c,s_ in zip(use,co,se): print(f'     {feat[j]:12s} n {X[:,j].sum():7.0f}   {c:+7.2f} ± {s_:.2f}')
