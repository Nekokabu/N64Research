# tt84fit.py <console> <model>: task_timing v84: per kind of command in work, how far the model's charge for a CPU
# transfer is from the console's (clocks; least squares over the rows of all lists). A row's discrepancy = the sum over
# the kinds of (share of the row's time beside that kind) x (the kind's discrepancy). Shares from the console's times
# without a load: the first screen clear (in every row: it is in the 30 words a frozen RDP holds) and the fill
# rectangles count as "fill", what a list with texture rectangles has beyond bar_s1716's rectangles as "tex".
import sys, collections
import numpy as np
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[2],f[1])].append(int(f[6]) or int(f[5]))
    return {k:(sum(v)/len(v), sum(L[k])/max(1,len(L[k]))) for k,v in T.items()}
c,m=load(sys.argv[1]),load(sys.argv[2])
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
kinds=['idle','big','small','fill','tex']
for pre,clear in (('q_off',19336.0),('q_game',22676.0)):
    ref=None
    for n in names:
        if all((pre+s,n) in c for s in ('','_rect','_nodraw')) and ref is None: ref=c[(pre+'_rect',n)][0]-c[(pre+'_nodraw',n)][0]   # the first list: fill rectangles only
    for ld in ('_d16','_d4112','_i32'):
        A=[]; b=[]; lab=[]
        for n in names:
            if not all((pre+s,n) in c for s in ('','_big','_small','_rect','_nodraw')): continue
            nd=c[(pre+'_nodraw',n)][0]; t={'idle':nd-clear,'big':c[(pre+'_big',n)][0]-nd,'small':c[(pre+'_small',n)][0]-nd}
            r=c[(pre+'_rect',n)][0]-nd; t['fill']=min(r,ref)+clear; t['tex']=max(0.0,r-ref)
            for row,ks in (('',kinds),('_big',['idle','big','fill0']),('_small',['idle','small','fill0']),('_rect',['idle','fill','tex']),('_nodraw',['idle','fill0'])):
                key=(pre+row+ld,n); base=(pre+row,n)
                if key not in c or key not in m: continue
                tt={k:(clear if k=='fill0' else t[k]) for k in ks}; tot=sum(tt.values())
                A.append([ (tt.get(k,0)+(tt.get('fill0',0) if k=='fill' else 0))/tot for k in kinds]); lab.append(row+' '+n[4:])
                lc=(c[key][0]-c[base][0])/c[key][1]*4/3; lm=(m[key][0]-m[base][0])/m[key][1]*4/3; b.append(lc-lm)
        if len(b)<5: continue
        A=np.array(A); b=np.array(b); x,res,rk,sv=np.linalg.lstsq(A,b,rcond=None)
        print(f'{pre}{ld}: console - model by kind: '+'  '.join(f'{k} {v:+.2f}' for k,v in zip(kinds,x))+f'   rows {len(b)}, rms before {np.sqrt((b**2).mean()):.2f} after {np.sqrt(((A@x-b)**2).mean()):.2f}')
