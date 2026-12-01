import re,sys,numpy as np
S='/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad/'; H='/home/claude/out/final_v8/hw/'
def loadX(p):
    d={};order=[]
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='X' and len(f)>=6 and f[4].isdigit():
            k=(f[1].replace('.bin',''),f[2])
            if k not in d: order.append(k)
            d[k]=int(f[4])
    return d,order
def trih(log):
    recs=[];cur=None
    for l in open(log):
        if l.startswith('TRIH'): cur={ (int(a),int(b)):(int(n),float(c),int(s),int(p),int(ab)) for a,b,n,c,s,p,ab in re.findall(r'(\d):(\d)=(\d+)/([\d.-]+)/(\d+)/(\d+)/(\d+)',l)}
        elif l.startswith('SYNC'): recs.append(cur or {}); cur=None
    return recs
rows=[]
for v,hwf in (('v46','v46_ntsc_001.txt'),('v51','v51_ntsc_001.txt')):
    hw,order=loadX(H+hwf); ar,order2=loadX(S+v+'sync.out'); recs=trih(S+v+'sync.log')
    assert len(recs)==3+3*len(order2),(len(recs),len(order2))
    for i,k in enumerate(order2):
        if not k[1].startswith('chunk'): continue
        r=recs[3+3*i+1]; tn=(k[0],'tri_none')
        rows.append((v,k,(hw[k]-hw[tn])-(ar[k]-ar[tn]),hw[k]-hw[tn],r))
if len(sys.argv)>1:
    for v,k,res,h,r in rows:
        if k[0]==sys.argv[1]:
            print(k[1],'res %+6d of %7d |'%(res,h),' '.join('%d:%d=%d(%.0f clk, %.1f rows, %.1f px/row, above %.1f)'%(c,b,n,cy/n,s/n,p/max(s,1),ab/n) for (c,b),(n,cy,s,p,ab) in sorted(r.items())))
    sys.exit()
sel=[x for x in rows if x[1][0].startswith('mgc')]
names=[(c,b) for c in range(4) for b in range(8)]
M=np.array([[x[4].get(nm,(0,))[0] for nm in names] for x in sel],float); y=np.array([x[2] for x in sel],float)
use=[i for i,nm in enumerate(names) if M[:,i].sum()>200]
print('MGC chunks %d, classes used:'%len(sel),[names[i] for i in use],'counts',M[:,use].sum(0).astype(int))
sol,_,_,_=np.linalg.lstsq(M[:,use],y,rcond=None)
print('clk per triangle to add by class:',{names[i]:round(v,1) for i,v in zip(use,sol)})
print('rms before %.0f after %.0f'%(np.sqrt((y**2).mean()),np.sqrt(((y-M[:,use]@sol)**2).mean())))
# per spans / per rows-above fit
Sp=np.array([[x[4].get(nm,(0,0,0,0,0))[2] for nm in names] for x in sel],float)
for c in range(4):
    idx=[i for i,nm in enumerate(names) if nm[0]==c]
    if M[:,idx].sum()<200: continue
    A=np.stack([M[:,idx].sum(1),Sp[:,idx].sum(1)],1)
    print('class',c,'triangles',int(A[:,0].sum()),'spans',int(A[:,1].sum()))
A=np.stack([M[:,[i for i,nm in enumerate(names) if nm[0]==0]].sum(1),Sp[:,[i for i,nm in enumerate(names) if nm[0]==0]].sum(1),M[:,[i for i,nm in enumerate(names) if nm[0]==1]].sum(1),Sp[:,[i for i,nm in enumerate(names) if nm[0]==1]].sum(1),M[:,[i for i,nm in enumerate(names) if nm[0]==2]].sum(1),Sp[:,[i for i,nm in enumerate(names) if nm[0]==2]].sum(1)],1)
sol,_,_,_=np.linalg.lstsq(A,y,rcond=None); print('per tri / per span: write-only %.1f %.2f | blend %.1f %.2f | depth %.1f %.2f ; rms %.0f'%(tuple(sol)+(np.sqrt(((y-A@sol)**2).mean()),)))
