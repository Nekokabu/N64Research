import numpy as np, collections, itertools, sys
from feat import feats, j61, R, H
from fm import fmodes, featidx, bits, lists61
def k62(path):
    k=collections.OrderedDict()
    for line in open(path, errors='replace'):
        f=line.rstrip('\n').split('\t')
        if f[0]=='K' and len(f)>=13: k.setdefault((f[1].replace('.bin',''),f[2]),{})[f[3]]=dict(clock=int(f[5]),ops=int(f[6]),loss=float(f[7]),tmem=int(f[10]))
    return k
def lists62():
    E=R+'v62_feat.txt'; F=feats(E); idx=featidx(E); M=fmodes(E); hw=k62(H+'v62_ntsc_001.txt'); ar=k62(R+'../../rdp_timing/v62/ares_reference.txt'); rows=[]
    for ki,key in enumerate(ar.keys()):
        if key not in hw or len(hw[key])<7: continue
        k=3+ki*21+2
        rows.append(dict(name='%s/%s'%key, f=F[k], modes=M[idx[k]], hw=hw[key]))
    return rows
def cat(row, scheme):
    t=row['f']['total']; c=collections.defaultdict(float)
    for om,tri,n,sp in row['modes']:
        b=bits(om); cyc=b['cyc']
        fix=tri-sum(v[0] for (r,w),v in sp.items() if r==0)
        if cyc<2: c['trifix']+=fix
        for (r,w),(cost,m) in sp.items():
            if cyc==3: c['fill']+=cost; continue
            if cyc==2: c['copy']+=cost; continue
            z=b['zcmp'] or b['zupd']; rd=b['imrd']
            key=('Z' if z else 'N')+('rd' if rd else 'wr')
            if scheme>=1 and z: key+=('n' if w<=2 else 'w')
            if scheme>=2 and z: key+=str(cyc+1)
            c[key]+=cost
    c['load']=row['f']['load']
    c['other']=t-sum(c.values())
    return {k:v/t for k,v in c.items()}
r61=lists61(); r62=lists62()
def tgt(row,k):
    h=row['hw']
    if k=='g250': return h['chase_gap250']['loss']
    if k=='chase': return h['chase']['loss']
    if k=='icache': return h['icache']['loss']
    if k=='icgap': return h['icache_gap250']['loss'] if 'icache_gap250' in h else None
rows=r61+r62
if __name__=='__main__':
  print(len(r61),len(r62))
  for scheme in (0,1,2):
      C=[cat(r,scheme) for r in rows]; keys=sorted({k for c in C for k in c if max(cc.get(k,0) for cc in C)>0.01})
      for t in ('g250','chase','icache','icgap'):
          sel=[i for i,r in enumerate(rows) if tgt(r,t) is not None]
          A=np.array([[C[i].get(k,0) for k in keys] for i in sel]); y=np.array([tgt(rows[i],t) for i in sel])
          from scipy.optimize import lsq_linear
          x=lsq_linear(A,y,bounds=(0,25)).x; res=A@x-y
          print('scheme %d %-6s n=%d rms %.2f max %.2f | %s'%(scheme,t,len(y),np.sqrt((res**2).mean()),abs(res).max(),' '.join('%s %.1f'%(k,x[i]) for i,k in enumerate(keys))))
          if scheme==1 and t in('g250','icache'):
              grp=collections.defaultdict(list)
              for i,e in zip(sel,res):
                  n=rows[i]['name']; g=('62:'+n) if '/' in n else ('MGC' if n.startswith('mgc') else 'DK' if n.startswith('dk') else 'BAR0' if int(''.join(ch for ch in n if ch.isdigit())[:4]) in (1716,2274,1745,1767,2316,1800,1840,1905) else 'BAR1')
                  grp[g].append(e)
              print('     residual by group:',' '.join('%s %+.2f'%(g,np.mean(v)) for g,v in grp.items()))
  
