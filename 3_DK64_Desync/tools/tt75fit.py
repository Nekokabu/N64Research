import sys,collections,pickle,numpy as np
sys.path.insert(0,'/home/claude/out/v46work'); import edge48
PRIM=set(range(8,16))|{0x24,0x25,0x36,0x30,0x33,0x34}
def s14(v):
    v&=0x3fff; return v-0x4000 if v&0x2000 else v
def units():
    U=collections.defaultdict(list); sc={}; om={}; fresh={}
    for l in open('/home/claude/out/v75work/cmdlog_v75.txt'):
        p=l.split(); t=p[0]; c=int(p[2],16); w=[int(x,16) for x in p[4:]]
        if c==0x2d: sc[t]=(w[0]>>44&0xfff,w[0]>>32&0xfff,w[0]>>12&0xfff,w[0]&0xfff)
        if c==0x2f: om[t]=w[0]
        if c==0x29: continue
        if c in PRIM:
            d=dict(code=c,om=om.get(t,0),w0=w[0])
            if 8<=c<=15:
                q=sc.get(t,(0,0,1280,960)); s=(q[0]>>2,q[1]>>2,(q[2]+3)>>2,(q[3]+3)>>2)
                r=edge48.rows_of(w,s); vis=[x for x in r if x['valid']]
                yh,yl=s14(w[0])/4,s14(w[0]>>32)/4
                d.update(n=len(vis),edge=sum(1 for x in vis if not(yh<=x['y']+0.5<yl) and x['lod']>=0),wrap=sum(1 for x in vis if x['lod']<0),
                         px=sum(max(0,x['ex']-x['sx']+1) for x in vis),nov=len(r)-len(vis),widest=max([x['ex']-x['sx']+1 for x in vis] or [0]))
            U[t].append(d)
    return U
def load(p):
    u={}
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='U': u[(f[1],f[2])]=(int(f[4]),int(f[6]),[int(x) for x in f[7:]])
    return u
def behind(u,name):
    n,base,s=u[(name,'single')]; be=[None]*n; pa,pb=u[(name,'pairs_a')][2],u[(name,'pairs_b')][2]
    for q,x in enumerate(pa):
        if 2*q+1<n: be[2*q+1]=(x-s[2*q])*4/3
    for q,x in enumerate(pb[1:]):
        if 2*q+2<n: be[2*q+2]=(x-s[2*q+1])*4/3
    return be
def table(modelfile, U=None):
    U=U or units(); c=load('/home/claude/out/final_v8/hw/v75_ntsc_001.txt'); m=load(modelfile); D=[]
    for t in U:
        bc,bm=behind(c,t),behind(m,t)
        # units.txt index: unit j = j-th primitive (state-only tail excluded)
        for j,d in enumerate(U[t]):
            if j<len(bc) and bc[j] is not None: e=dict(d); e.update(t=t,j=j,c=bc[j],m=bm[j]); D.append(e)
    return D
if __name__=='__main__':
    U=units(); pickle.dump(U,open('/home/claude/out/v75work/units.pkl','wb'))
    for f in sys.argv[1:]:
        D=table(f,U); print('==',f.split('/')[-1])
        fam=lambda d: (d['t'][:3] if not d['t'].startswith('mgc') else 'mgc', d['code'], (d['om']>>52)&3, 'z' if d['om']&0x30 else '-', 'rd' if d['om']&0x40 else '-')
        by=collections.defaultdict(list)
        for d in D:
            if 8<=d['code']<=15 and d['wrap']==0 and d['n']>=1: by[fam(d)].append(d)
        for k,v in sorted(by.items(),key=lambda x:str(x[0])):
            if len(v)<30: continue
            y=np.array([d['m']-d['c'] for d in v]); X=np.array([[1,d['n'],d['px']] for d in v],float); cf,_,_,_=np.linalg.lstsq(X,y,rcond=None)
            cls=[(1,1),(2,2),(3,4),(5,8),(9,16),(17,999)]
            print('  %-26s n %4d  mean %+6.1f rms %5.1f | fit %+6.1f %+5.2f/row %+5.3f/px | by rows: %s'%(str(k),len(v),y.mean(),np.sqrt((y**2).mean()),cf[0],cf[1],cf[2],' '.join('%+.0f(%d)'%(np.mean([d['m']-d['c'] for d in v if a<=d['n']<=b]),sum(1 for d in v if a<=d['n']<=b)) if any(a<=d['n']<=b for d in v) else '-' for a,b in cls)))
        for code,name in ((0x33,'Load_Block'),(0x30,'Load_TLUT'),(0x36,'Fill_Rect'),(0x24,'tex rect')):
            by=collections.defaultdict(list)
            for d in D:
                if d['code']==code: by[d['t'][:3] if not d['t'].startswith('mgc') else 'mgc'].append(d)
            print('  %-10s '%name+'  '.join('%s: n%d console %.0f model %.0f (%+.1f)'%(k,len(v),np.mean([d['c'] for d in v]),np.mean([d['m'] for d in v]),np.mean([d['m']-d['c'] for d in v])) for k,v in sorted(by.items())))
