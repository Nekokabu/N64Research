# tt88modes.py <console> <model> [triangle log of the model]: task_timing v88: the time of the triangles by mode
# (a = IMAGE_READ + Z_UPDATE, b = IMAGE_READ, c = Z_UPDATE, x = other) and height class: the row less the row without
# drawing, in RDP clocks a triangle: console, model, model - console; the sums in ticks; whether the parts add up to
# the row with every triangle. With the model's triangle log (ARES_TRI_LOG=1 ARES_CMD_LOG=1, stderr lines TRI and
# CMD .. 29): the spans and pixels a triangle, and a fit of the difference by mode: clocks a triangle + clocks a span
import sys, collections
def load(fn):
    T=collections.defaultdict(list); M={}; order=[]
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6])); order.append((f[2],f[1]))
        if f[0]=='M' and len(f)>42: M[f[1]]=[int(x) for x in f[3:43]]
    return {k:sum(v)/len(v) for k,v in T.items()}, M, order
(c,M,_),(m,_,order)=load(sys.argv[1]),load(sys.argv[2])
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
cls=['2','4','8','16','big']; modes='abc'
feat={}
if len(sys.argv)>3:
    segs=[]; cur=[]
    for l in open(sys.argv[3],errors='replace'):
        if l.startswith('CMD'): segs.append(cur); cur=[]
        elif l.startswith('TRI'): cur.append({k:float(v) for k,v in (x.split('=') for x in l.split()[1:])})
    assert len(segs)==len(order), (len(segs), len(order))
    for key,sg in zip(order,segs):
        if key not in feat: feat[key]=sg
cells=[]
for pre in ('q_off','q_game'):
    print(pre, '  clocks a triangle: triangles console model diff [spans pixels a triangle in the model]')
    for n in names:
        nd=(pre+'_nodraw',n); tot=[0.0,0.0]
        for mi,mo in enumerate(modes):
            s=f'  {n[4:]} {mo}'
            for i,k in enumerate(cls):
                cnt=M[n][mi*5+i]; key=(pre+'_'+mo+k,n)
                pc=c[key]-c[nd]; pm=m[key]-m[nd]; tot[0]+=pc; tot[1]+=pm
                if cnt==0: s+=f' | {k:>3s}   0'+' '*24; continue
                s+=f' | {k:>3s} {cnt:3d} {pc/cnt*4/3:7.1f} {pm/cnt*4/3:7.1f} {(pm-pc)/cnt*4/3:+6.1f}'
                if key in feat:
                    sg=feat[key]; sp=sum(t['spans'] for t in sg); px=sum(t['px'] for t in sg)
                    s+=f' [{sp/cnt:5.2f} {px/cnt:6.1f}]' if len(sg)==cnt else ' [log mismatch]'
                    if len(sg)==cnt: cells.append((pre,n,mo,i,cnt,sp,px,(pm-pc)*4/3,pc*4/3))
            print(s)
        key=(pre+'_x',n); pc=c[key]-c[nd]; pm=m[key]-m[nd]; tot[0]+=pc; tot[1]+=pm; cnt=sum(M[n][15:20])
        tri=(pre+'_tri',n)
        print(f'  {n[4:]} x   {cnt} triangles: console {pc:.0f} model {pm:.0f} ticks | parts {tot[0]:.0f} / {tot[1]:.0f}, every triangle {c[tri]-c[nd]:.0f} / {m[tri]-m[nd]:.0f} ticks: parts - all {tot[0]-(c[tri]-c[nd]):+.0f} / {tot[1]-(m[tri]-m[nd]):+.0f}; model - console: parts {tot[1]-tot[0]:+.0f} ({100*(tot[1]/tot[0]-1):+.1f}%), all {m[tri]-m[nd]-(c[tri]-c[nd]):+.0f} ({100*((m[tri]-m[nd])/(c[tri]-c[nd])-1):+.1f}%), no drawing {m[nd]-c[nd]:+.0f} ({100*(m[nd]/c[nd]-1):+.1f}%)')
if cells:
    import numpy as np
    print('fit of model - console (clocks) by mode over the cells of up to 16 lines: a triangle, a span; then with a pixel term; rms of the rest a triangle')
    for pre in ('q_off','q_game'):
        for mo in modes:
            cc=[x for x in cells if x[0]==pre and x[2]==mo and x[3]<4]
            if len(cc)<4: continue
            y=np.array([x[7] for x in cc]); n_=np.array([x[4] for x in cc],float)
            for cols in ((4,),(5,),(4,5),(4,5,6)):
                A=np.array([[x[j] for j in cols] for x in cc],float)
                x_=np.linalg.lstsq(A,y,rcond=None)[0]; r=(y-A@x_)/n_
                print(f'  {pre} {mo} cells={len(cc)} terms={"+".join({4:"tri",5:"span",6:"px"}[j] for j in cols):12s} '+' '.join(f'{v:+7.2f}' for v in x_)+f'  rms {np.sqrt(np.mean(r**2)):5.1f} (before {np.sqrt(np.mean((y/n_)**2)):5.1f})')
