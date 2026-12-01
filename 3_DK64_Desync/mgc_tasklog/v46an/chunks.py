import struct, sys, collections, math
CAPS=(128,256,512,1024,2048,1e9)
LEN={0x08:4,0x09:6,0x0A:12,0x0B:14,0x0C:12,0x0D:14,0x0E:20,0x0F:22,0x24:2,0x25:2}
def s32(v): return v-(1<<32) if v&(1<<31) else v
def s16(v): return v-(1<<16) if v&(1<<15) else v
def parse(path, nch=12):
    d=open(path,'rb').read()
    # list length from header? the .bin starts with the list; find Sync_Full
    n=len(d)//8; w=struct.unpack('>%dQ'%n,d[:n*8])
    tris=[]; st=dict(om=0,comb=0,timg=None,tile={},sc=(0,0,640,480),cimg=None)
    i=0; cur_load=None
    while i<n:
        c=(w[i]>>56)&0x3f; L=LEN.get(c,1)
        if c==0x29: break
        if c==0x2f: st['om']=w[i]&0x00FFFFFFFFFFFFFF
        elif c==0x3c: st['comb']=w[i]&0x00FFFFFFFFFFFFFF
        elif c==0x3d: st['timg']=((w[i]>>53)&7,(w[i]>>51)&3,((w[i]>>32)&0x3ff)+1,w[i]&0x3ffffff)
        elif c==0x35: st['tile'][(w[i]>>24)&7]=((w[i]>>53)&7,(w[i]>>51)&3,(w[i]>>41)&0x1ff,(w[i]>>14)&0xf,(w[i]>>4)&0xf)  # fmt,size,line,maskT,maskS
        elif c==0x32: st.setdefault('tsz',{})[(w[i]>>24)&7]=(((w[i]>>12)&0xfff)/4+1,((w[i])&0xfff)/4+1)
        elif c==0x2d: st['sc']=(((w[i]>>44)&0xfff)/4,((w[i]>>32)&0xfff)/4,((w[i]>>12)&0xfff)/4,(w[i]&0xfff)/4)
        elif 8<=c<=15:
            ops=w[i:i+L]
            yl=ops[0]>>32&0x3fff; ym=ops[0]>>16&0x3fff; yh=ops[0]&0x3fff
            yl,ym,yh=[(v-0x4000 if v&0x2000 else v)/4 for v in (yl,ym,yh)]
            xl=s32(ops[1]>>32)/65536; dxl=s32(ops[1]&0xffffffff)/65536
            xh=s32(ops[2]>>32)/65536; dxh=s32(ops[2]&0xffffffff)/65536
            xm=s32(ops[3]>>32)/65536; dxm=s32(ops[3]&0xffffffff)/65536
            tile=(ops[0]>>48)&7
            q=dict(sw=0.0,nsw=0,sp=0.0,nsp=0,fw=0.0,nfw=0,fp=0.0,nfp=0,L1=0.0,R1=0.0,L0=0.0,R0=0.0); cs={c_:0.0 for c_ in CAPS}; cf={c_:0.0 for c_ in CAPS}; gs={c_:0.0 for c_ in CAPS}; gf={c_:0.0 for c_ in CAPS}; spans=0; px=0; wmax=0; sx0,sy0,sx1,sy1=st['sc']; cl=cr=0; ncl=ncr=0; rows_y=0; rows_x=0; allrows=int(math.ceil(yl))-int(math.floor(yh))
            for row in range(max(int(math.floor(yh)),int(sy0)),min(int(math.ceil(yl)),int(sy1))):
                yc=row+0.5
                if yc<yh or yc>=yl: continue
                a=xh+dxh*(yc-yh); b=(xm+dxm*(yc-yh)) if yc<ym else (xl+dxl*(yc-ym))
                x0,x1=min(a,b),max(a,b)
                if x0<sx0: cl+=min(x1,sx0)-x0; ncl+=1
                if x1>sx1: cr+=x1-max(x0,sx1); ncr+=1
                lft=(ops[0]>>55)&1
                Lc=(min(x1,sx0)-x0) if x0<sx0 else 0; Rc=(x1-max(x0,sx1)) if x1>sx1 else 0
                wholeL = x1<=sx0; wholeR = x0>=sx1
                S,F=(Lc,Rc) if lft else (Rc,Lc); wS,wF=(wholeL,wholeR) if lft else (wholeR,wholeL)
                if wS: q['sw']+=S; q['nsw']+=1
                elif S>0: q['sp']+=S; q['nsp']+=1
                if wF: q['fw']+=F; q['nfw']+=1
                elif F>0: q['fp']+=F; q['nfp']+=1
                if lft: q['L1']+=Lc; q['R1']+=Rc
                else: q['L0']+=Lc; q['R0']+=Rc
                for cap in CAPS:
                    L_=min(cap,(min(x1,sx0)-x0) if x0<sx0 else 0); R_=min(cap,(x1-max(x0,sx1)) if x1>sx1 else 0)
                    cs[cap]+= L_ if lft else R_; cf[cap]+= R_ if lft else L_
                    # alternative: start side = XH side geometrically
                    xs = a  # major edge x
                    ms = (L_ if a<=b else R_); mf=(R_ if a<=b else L_)
                    gs[cap]+=ms; gf[cap]+=mf
                x0=max(x0,sx0); x1=min(x1,sx1)
                if x1<=x0: rows_x+=1; continue
                p=max(1,int(x1-x0+0.5)); spans+=1; px+=p; wmax=max(wmax,p)
            dsdx=dtdx=0; wq=0
            if c&2:
                o=4+(8 if c&4 else 0)
                dsdx=s16(ops[o+1]>>48)+ (ops[o+3]>>48&0xffff)/65536; dtdx=s16(ops[o+1]>>32&0xffff)+(ops[o+3]>>32&0xffff)/65536
                dwdx=s16(ops[o+1]>>16&0xffff)+(ops[o+3]>>16&0xffff)/65536
                wq=dwdx
            tris.append(dict(q=q,cs=cs,cf=cf,gs=gs,gf=gf,lft=(ops[0]>>55)&1,cl=cl,cr=cr,ncl=ncl,ncr=ncr,rows_x=rows_x,allrows=allrows,imrd=(st['om']>>6)&1,z=(st['om']>>4)&3,c=c,spans=spans,px=px,wmax=wmax,rows=yl-yh,om=st['om'],comb=st['comb'],tile=st['tile'].get(tile),tsz=st.get('tsz',{}).get(tile),timg=st['timg'],dsdx=dsdx/32,dtdx=dtdx/32,dwdx=wq))
        i+=L
    size=(len(tris)+nch-1)//nch
    return tris,size
if __name__=='__main__':
    for path in sys.argv[1:]:
        tris,size=parse(path)
        print('==',path.split('/')[-1],len(tris),'tris, chunk',size)
        for ch in range(12):
            t=tris[ch*size:(ch+1)*size]
            if not t: continue
            px=sum(x['px'] for x in t); sp=sum(x['spans'] for x in t)
            big=[x for x in t if x['wmax']>=64]
            keys=collections.Counter()
            for x in t: keys[(hex(x['om']),hex(x['comb']),x['tile'],x['tsz'])]+=x['px']
            step=sum((abs(x['dsdx'])+abs(x['dtdx']))*x['px'] for x in t)/max(1,px)
            print('  ch%02d tris %4d spans %6d px %7d px/span %5.1f  wide(>=64) tris %3d px %7d  empty tris %3d  texel step %.2f'%(ch,len(t),sp,px,px/max(1,sp),len(big),sum(x['px'] for x in big),sum(1 for x in t if x['spans']==0),step))
            if ch==0 or '-v' in sys.argv:
                for k,v in keys.most_common(5): print('        ',v,k)
