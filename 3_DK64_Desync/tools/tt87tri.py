# tt87tri.py <console> <model> <triangle log of the model>: task_timing v87: the triangles of each class by mode
# (cycle type, IMAGE_READ, Z_COMPARE, Z_UPDATE, shade, texture, depth), spans and pixels in the model, and fits of
# model - console by mode. The log: ARES_TRI_LOG=1 ARES_CMD_LOG=1, stderr lines TRI and CMD .. 29
import sys, re, collections
def load(fn):
    T=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
    return {k:sum(v)/len(v) for k,v in T.items()}
c=load(sys.argv[1]); m=load(sys.argv[2])
segs=[]; cur=[]
for l in open(sys.argv[3]):
    if l.startswith('CMD'): segs.append(cur); cur=[]
    else: cur.append({k:float(v) for k,v in (x.split('=') for x in l.split()[1:])})
cnt={'s1716':[56,61,97,20,52],'h2414':[82,68,129,222,94],'g2760':[94,88,98,9,27],'g3395':[78,95,130,27,19]}
cls=['t2','t4','t8','t16','tbig']
seen=collections.Counter(); out={}
for sg in segs:
    if not sg: continue
    ln=sg[0]['lines']; k=0 if ln<=2 else 1 if ln<=4 else 2 if ln<=8 else 3 if ln<=16 else 4
    name=[n for n in cnt if cnt[n][k]==len(sg)][0]
    seen[(name,k)]+=1; vi='q_off' if seen[(name,k)]<=2 else 'q_game'   # order assumed: vi_off rows first
    out[(name,k,vi)]=sg
for vi in ('q_off','q_game'):
  print(vi)
  for name in cnt:
    for k in range(5):
        sg=out[(name,k,vi)]; n=len(sg)
        pc=(c[(vi+'_'+cls[k],'bar_'+name)]-c[(vi+'_nodraw','bar_'+name)])*4/3/n; pm=(m[(vi+'_'+cls[k],'bar_'+name)]-m[(vi+'_nodraw','bar_'+name)])*4/3/n
        modes=collections.Counter((int(t['ct']),int(t['ir']),int(t['zc']),int(t['zu']),int(t['s']),int(t['t']),int(t['z'])) for t in sg)
        sp=sum(t['spans'] for t in sg)/n; px=sum(t['px'] for t in sg)/n; cy=sum(t['cyc'] for t in sg)/n; z0=sum(1 for t in sg if t['spans']==0)
        zp=sum(t['zpass'] for t in sg)/max(1,sum(t['zpx'] for t in sg))
        print(f'{name} {cls[k]:4s} n={n:3d} con={pc:7.1f} mod={pm:7.1f} d={pm-pc:+6.1f} raw={cy:7.1f} spans={sp:5.2f} px={px:6.1f} nospan={z0:3d} zpass={zp:.2f} modes=', ' '.join(f'{"".join(map(str,k_))}:{v}' for k_,v in modes.most_common(5)))
import numpy as np
print('--- fit: excess clocks (model - console) = sum over modes of a*n + b*spans + c*px')
M=['1111111','1110111','1011111']
def mk(t): return ''.join(str(int(t[x])) for x in ('ct','ir','zc','zu','s','t','z'))
for vi in ('q_off','q_game'):
  for feats in (('n',),('n','spans'),('n','spans','px')):
    for classes in ((0,1,2,3),(0,),(1,2,3),(0,1,2,3,4)):
        A=[];y=[]
        for name in cnt:
            for k in classes:
                sg=out[(name,k,vi)]; n=len(sg)
                pc=(c[(vi+'_'+cls[k],'bar_'+name)]-c[(vi+'_nodraw','bar_'+name)])*4/3; pm=(m[(vi+'_'+cls[k],'bar_'+name)]-m[(vi+'_nodraw','bar_'+name)])*4/3
                row=[]
                for mo in M:
                    tt=[t for t in sg if mk(t)==mo]
                    for f in feats: row.append(len(tt) if f=='n' else sum(t[f] for t in tt))
                A.append(row); y.append(pm-pc)
        A=np.array(A,float); y=np.array(y)
        x,res,rk,sv=np.linalg.lstsq(A,y,rcond=None)
        r=y-A@x
        print(vi,feats,classes,'x=',np.round(x,2),'rms resid/tri=',round(float(np.sqrt(np.mean((r/ A[:,::len(feats)].sum(1))**2))),1),'before',round(float(np.sqrt(np.mean((y/ A[:,::len(feats)].sum(1))**2))),1))
