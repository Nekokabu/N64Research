import re, collections, numpy as np
from feat import feats, j61, i60, R, H
def fmodes(path):
    d=collections.defaultdict(list)
    for l in open(path, errors='replace'):
        if not l.startswith('FMODE'): continue
        f=l.split(); sf=int(f[1]); om=int(f[2][3:],16); tri=float(f[3][4:]); n=int(f[4][2:]); sp={}
        for t in f[5:]:
            k,v=t.split('='); c,m=v.split(':'); sp[(int(k[0]),int(k[1]))]=(float(c),int(m))
        d[sf].append((om,tri,n,sp))
    return d
def featidx(path):
    out=[]
    for l in open(path, errors='replace'):
        if l.startswith('FEAT'): out.append(int(l.split()[1]))
    return out
def bits(om):
    b=lambda n:(om>>n)&1
    return dict(cyc=(om>>52)&3, atomic=b(55), persp=b(51), detail=b(50), sharp=b(49), lod=b(48), tlut=b(47), samp=(om>>44)&3, zmode=(om>>10)&3, cvgdst=(om>>8)&3, colcvg=b(7), imrd=b(6), zupd=b(5), zcmp=b(4), aa=b(3), zprim=b(2), acmp=b(0), force=b(14), cvgxa=b(12))
def lists61():
    F=feats(R+'v61_feat.txt'); idx=featidx(R+'v61_feat.txt'); M=fmodes(R+'v61_feat.txt'); hw=j61(H+'v61_ntsc_001.txt'); rows=[]
    for i,(n,v) in enumerate(hw.items()):
        k=3+i*18+2
        rows.append(dict(name=n, f=F[k], modes=M[idx[k]], hw=v))
    return rows
def share(row, sel, part='all'):
    """time share of the list spent in modes for which sel(bits, rect, wb) is true; part: 'span', 'fix' (triangle time beyond its spans), 'all'"""
    t=row['f']['total']; s=0.0
    for om,tri,n,sp in row['modes']:
        b=bits(om)
        if part in('span','all'):
            for (r,w),(c,m) in sp.items():
                if sel(b,r,w): s+=c
        if part in('fix','all'):
            fix=tri-sum(c for (r,w),(c,m) in sp.items() if r==0)
            if sel(b,0,-1): s+=fix
    return s/t
if __name__=='__main__':
    rows=lists61()
    cols=[('1cyc',lambda b,r,w:b['cyc']==0),('2cyc',lambda b,r,w:b['cyc']==1),('fill',lambda b,r,w:b['cyc']==3),('atomic',lambda b,r,w:b['atomic'] and b['cyc']<2),('aa',lambda b,r,w:b['aa'] and b['cyc']<2),('acmp',lambda b,r,w:b['acmp'] and b['cyc']<2),
          ('tlut',lambda b,r,w:b['tlut'] and b['cyc']<2),('lod',lambda b,r,w:b['lod'] and b['cyc']<2),('imrd',lambda b,r,w:b['imrd'] and b['cyc']<2),('zupd',lambda b,r,w:b['zupd'] and b['cyc']<2),('zcmp',lambda b,r,w:b['zcmp'] and b['cyc']<2),
          ('force',lambda b,r,w:b['force'] and b['cyc']<2),('cvgxa',lambda b,r,w:b['cvgxa'] and b['cyc']<2),('rect',lambda b,r,w:r==1 and b['cyc']<2),('w<=8',lambda b,r,w:0<=w<=2 and b['cyc']<2),('w>16',lambda b,r,w:w>=4 and b['cyc']<2)]
    print('%-12s'%'list',' '.join('%6s'%c for c,_ in cols),'  load  g250 chase icache')
    for row in rows:
        print('%-12s'%row['name'][:12],' '.join('%6.3f'%share(row,f) for c,f in cols),' %5.3f %5.2f %5.2f %5.2f'%(row['f']['load']/row['f']['total'],row['hw']['chase_gap250']['loss'],row['hw']['chase']['loss'],row['hw']['icache']['loss']))
