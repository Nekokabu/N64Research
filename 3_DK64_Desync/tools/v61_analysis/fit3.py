import numpy as np, itertools
from fm import lists61, share
from feat import j61, R, H
rows=lists61()
c2=lambda b:b['cyc']<2
F={'acmp':lambda b,r,w:c2(b) and b['acmp'],'atomic':lambda b,r,w:c2(b) and b['atomic'],'blend':lambda b,r,w:c2(b) and b['imrd'] and not b['zcmp'] and not b['zupd'],
   'wo':lambda b,r,w:c2(b) and not b['imrd'] and not b['zcmp'] and not b['zupd'],'1cycz':lambda b,r,w:b['cyc']==0 and (b['zcmp'] or b['zupd']),'tlut':lambda b,r,w:c2(b) and b['tlut'],
   'zwide':lambda b,r,w:c2(b) and b['zupd'] and w>=4,'aa':lambda b,r,w:c2(b) and b['aa'],'z':lambda b,r,w:c2(b) and (b['zcmp'] or b['zupd']), 'zcmponly':lambda b,r,w:c2(b) and b['zcmp'] and not b['zupd'],
   'cvgxa':lambda b,r,w:c2(b) and b['cvgxa'],'force':lambda b,r,w:c2(b) and b['force'],'lod':lambda b,r,w:c2(b) and b['lod'],'fill':lambda b,r,w:b['cyc']==3}
X={k:np.array([share(r,f) for r in rows]) for k,f in F.items()}
X['load']=np.array([r['f']['load']/r['f']['total'] for r in rows])
def sparse(v):
    none=v['none']['clock']; t1=v['chase_gap250']['clock']-none; t2=v['chase_gap1000']['clock']-none
    return (t1-t2)/(v['chase_gap250']['ops']-v['chase_gap1000']['ops'])
Y={'sparse':np.array([sparse(r['hw']) for r in rows]),'g250':np.array([r['hw']['chase_gap250']['loss'] for r in rows]),'chase':np.array([r['hw']['chase']['loss'] for r in rows]),
   'icache':np.array([r['hw']['icache']['loss'] for r in rows]),'rwrite':np.array([r['hw']['rwrite']['loss'] for r in rows])}
# combined: mean of sparse and g250-with-mean-F-removed
def fit(keys,y,w=None):
    A=np.column_stack([np.ones(len(y))]+[X[k] for k in keys]); x,*_=np.linalg.lstsq(A,y,rcond=None); res=A@x-y
    loo=[]
    for i in range(len(y)):
        m=np.arange(len(y))!=i; xi,*_=np.linalg.lstsq(A[m],y[m],rcond=None); loo.append(A[i]@xi-y[i])
    return x,np.sqrt((res**2).mean()),np.sqrt((np.array(loo)**2).mean()),res
for t in Y:
    y=Y[t]; best=[]
    for n in (1,2,3):
        for keys in itertools.combinations(X.keys(),n):
            x,rms,loo,_=fit(keys,y); best.append((loo,rms,keys,x))
    best.sort(key=lambda q:q[0])
    print(t,'sd %.2f'%y.std())
    for loo,rms,keys,x in best[:5]: print('   loo %.3f rms %.3f %-22s | %s | rel %s'%(loo,rms,' '.join(keys),' '.join('%.2f'%v for v in x),' '.join('%.2f'%(v/x[0]) for v in x[1:])))
    x,rms,loo,res=fit(('acmp','atomic','blend'),y); print('   ->  loo %.3f rms %.3f acmp atomic blend      | %s | rel %s'%(loo,rms,' '.join('%.2f'%v for v in x),' '.join('%.2f'%(v/x[0]) for v in x[1:])))
