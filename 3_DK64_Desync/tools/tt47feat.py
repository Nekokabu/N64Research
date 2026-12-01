import pickle, numpy as np, sys
rows,cmds=pickle.load(open('v46work/v47.pkl','rb'))
def s14(v):
    v&=0x3fff; return v-0x4000 if v&0x2000 else v
def s32(v): return v-(1<<32) if v&(1<<31) else v
def tri(w,sc):
    yl,ym,yh=s14(w[0]>>32),s14(w[0]>>16),s14(w[0]); left=w[0]>>55&1
    xl,dxl=s32(w[1]>>32),s32(w[1]&0xffffffff); xh,dxh=s32(w[2]>>32),s32(w[2]&0xffffffff); xm,dxm=s32(w[3]>>32),s32(w[3]&0xffffffff)
    x0,y0,x1,y1=sc; ycur=yh&~3
    f=dict(rows_novis=0,novis_px=0,far=0,near=0,above=0,above_px=0,below=0,below_px=0,inside=0,rows_in=0,novis_near=0,novis_far=0)
    k0=ycur; n=0
    while k0<yl and n<2100:
        n+=1; row=k0>>2; lx=rx=None
        for k in range(k0,k0+4):
            if k<yh or k>=yl: continue
            xr=xh+(dxh>>2)*(k-ycur); xe=xm+(dxm>>2)*(k-ycur) if k<ym else xl+(dxl>>2)*(k-ym)
            a,b=min(xr,xe)>>16,max(xr,xe)>>16
            lx=a if lx is None else min(lx,a); rx=b if rx is None else max(rx,b)
        k0+=4
        if lx is None: continue
        wd=min(rx-lx+1,4096)
        if row<y0: f['above']+=1; f['above_px']+=wd; continue
        if row>=y1: f['below']+=1; f['below_px']+=wd; continue
        cl,cr=max(lx,x0),min(rx,x1-1)
        if cr<cl:
            f['rows_novis']+=1; f['novis_px']+=wd
            # is the hidden span on the major-edge side of the scissor (the walk starts outside and never reaches it) or beyond the far side
            onleft = rx<x0
            if (left and onleft) or (not left and not onleft): f['novis_near']+=wd
            else: f['novis_far']+=wd
            continue
        f['rows_in']+=1; f['inside']+=cr-cl+1
        cutl=max(0,min(x0,rx+1)-lx); cutr=max(0,rx-max(x1-1,lx-1))
        if left: f['near']+=cutl; f['far']+=cutr
        else: f['near']+=cutr; f['far']+=cutl
    return f
KEYS=['rows_novis','novis_px','novis_near','novis_far','far','near','above','above_px','below','below_px','inside','rows_in']
data=[]
for t,r in rows.items():
    sc=(0,0,320,240); L=cmds[t]; i=0
    for k,(a,b,con,mod,d) in sorted(r.items()):
        f=dict.fromkeys(KEYS,0); f['tris']=0; f['loads']=0
        while i<len(L) and L[i][0]<b:
            off,code,cost,w=L[i]; i+=1; wi=[int(x,16) for x in w]; c=int(code,16)
            if c==0x2d: sc=((wi[0]>>44&0xfff)>>2,(wi[0]>>32&0xfff)>>2,(wi[0]>>12&0xfff)>>2,(wi[0]&0xfff)>>2)
            if off<a: continue
            if 8<=c<=15:
                g=tri(wi,sc); f['tris']+=1
                for q in KEYS: f[q]+=g[q]
            if c in(0x33,0x34,0x30): f['loads']+=1
        data.append((t,k,con,mod,d,f))
pickle.dump(data,open('v46work/v47feat.pkl','wb'))
for t,k in (('bar_f300',8),('bar_f135',10),('bar_f120',16),('bar_f120',32),('bar_f120',43),('bar_f120',53),('bar_f135',33),('bar_s1716',19)):
    x=[z for z in data if z[0]==t and z[1]==k][0]; print(t,k,'console-model',-x[4],{q:v for q,v in x[5].items() if v})
names=['novis_near','novis_far','far','near','above','above_px','rows_novis','tris','loads']
A=np.array([[z[5][q] for q in names] for z in data],float); y=np.array([-z[4] for z in data],float)
for sel in (['novis_near','novis_far','far'],['novis_near','novis_far','far','near','above','above_px','rows_novis','tris','loads']):
    idx=[names.index(q) for q in sel]; X=A[:,idx]; c,res,_,_=np.linalg.lstsq(X,y,rcond=None); pred=X@c
    print(sel,'->',np.round(c,3),'rms before %.0f after %.0f'%(np.sqrt((y**2).mean()),np.sqrt(((y-pred)**2).mean())))
