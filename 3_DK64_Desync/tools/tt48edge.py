import re, collections, sys
def sext(v,b):
    v&=(1<<b)-1; return v-(1<<b) if v>>(b-1) else v
def rows_of(w, sc):
    w0=w[0]; flip=w0>>55&1
    yl,ym,yh=sext(w0>>32,14),sext(w0>>16,14),sext(w0,14)
    xl=sext(w[1]>>32,28)>>1; dxl=sext((w[1]&0xffffffff)>>2,28)>>1
    xh=sext(w[2]>>32,28)>>1; dxh=sext((w[2]&0xffffffff)>>2,28)>>1
    xm=sext(w[3]>>32,28)>>1; dxm=sext((w[3]&0xffffffff)>>2,28)>>1
    sign_dxhdy=(w[2]>>31)&1; do_offset = flip==sign_dxhdy
    x0,y0,x1,y1=sc   # scissor in pixels (approx: quarter-pixel values >> 2)
    ylo=max(yh,y0*4); yhi=min(yl,y1*4)
    yhb=yh&~3; out=[]
    def q(x):
        x=sext(x,27)          # bitfieldExtract on a signed int sign-extends
        return (x>>12)|(1 if x&0xfff else 0)
    for y in range(yh>>2, ((yl-1)>>2)+1 if yl>yh else (yh>>2)):
        if y - (yh>>2) > 1100: break
        dy=y-(yh>>2)
        bx=xh+dy*(dxh<<2)+(3*dxh if do_offset else 0); base_x=bx>>15
        L=[];R=[];inv=[];cross=[]
        for k in range(4):
            ys=y*4+k
            a=xh+(ys-yhb)*dxh
            b=xm+(ys-yhb)*dxm if ys<ym else xl+(ys-ym)*dxl
            qa,qb=q(a),q(b)
            xleft,xright=(qa,qb) if flip else (qb,qa)
            clipy = ys<ylo or ys>=yhi
            cr = (xleft>>1)>(xright>>1)
            L.append(xleft);R.append(xright);inv.append(clipy or cr);cross.append(cr and not clipy)
        lo,hi=x0*8,x1*8
        all_over=all(min(a,b)>=hi for a,b in zip(L,R)); all_under=all(max(a,b)<lo for a,b in zip(L,R))
        Lc=[min(max(a,lo),hi) if not i else 0xffff for a,i in zip(L,inv)]
        Rc=[min(max(a,lo),hi) if not i else 0 for a,i in zip(R,inv)]
        sx=min(Lc)>>3; ex=max(Rc)>>3
        valid=(not all(inv)) and not all_over and not all_under
        lod=(ex-base_x) if flip else (base_x-sx)
        out.append(dict(y=y,valid=valid,sx=sx,ex=ex,base=base_x,lod=lod,cross=sum(cross),ninv=sum(inv),allinv=all(inv),over=all_over,under=all_under,flip=flip,
                        rawL=min(L)>>3,rawR=max(R)>>3))
    return out
if __name__=='__main__':
    cmds=collections.defaultdict(dict); sc={}
    cur=(0,0,320,240)
    for l in open('v46work/cmdlog_v29_full.txt'):
        p=l.split(); off=int(p[1],16)-0x500000; w=[int(x,16) for x in p[4:]]
        if off==0: cur=(0,0,320,240)
        if p[2]=='2d': cur=((w[0]>>44&0xfff)>>2,(w[0]>>32&0xfff)>>2,(w[0]>>12&0xfff)>>2,(w[0]&0xfff)>>2)
        cmds[p[0]][off]=(p[2],w,cur,float(p[3]))
    ev=[]
    for l in open('final_v8/rdp_timing/replay_v32/compare_v48_all.txt'):
        m=re.match(r'^\s+(bar_\w+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(0[89a-f]) .*?([0-9a-f]{16})\s+(-?\d+) \(\s*(-?\d+)\)\s+(-?\d+)\s+([+-]\d+)',l)
        if m: ev.append((m.group(1),int(m.group(4)),int(m.group(7)),int(m.group(9)),int(m.group(10))))
    print(len(ev),'triangles measured one by one')
    import pickle; pickle.dump((ev,dict(cmds)),open('v46work/v48tri.pkl','wb'))
    for t,off,con,mod,d in sorted(ev,key=lambda x:x[4])[:12]:
        code,w,s,cost=cmds[t][off]; r=rows_of(w,s)
        print(t,off,'console',con,'model',mod,'scissor',s)
        for x in r[:6]+r[-2:]: print('    y %4d valid %d sx %5d ex %5d base %5d lod %5d cross %d inv %d over %d under %d flip %d'%(x['y'],x['valid'],x['sx'],x['ex'],x['base'],x['lod'],x['cross'],x['ninv'],x['over'],x['under'],x['flip']))
def detail(w, sc, ys_show):
    w0=w[0]; flip=w0>>55&1
    yl,ym,yh=sext(w0>>32,14),sext(w0>>16,14),sext(w0,14)
    xl=sext(w[1]>>32,28)>>1; dxl=sext((w[1]&0xffffffff)>>2,28)>>1
    xh=sext(w[2]>>32,28)>>1; dxh=sext((w[2]&0xffffffff)>>2,28)>>1
    xm=sext(w[3]>>32,28)>>1; dxm=sext((w[3]&0xffffffff)>>2,28)>>1
    yhb=yh&~3
    print('   flip',flip,'yh ym yl',yh/4,ym/4,yl/4,'do_offset',flip==((w[2]>>31)&1))
    for y in ys_show:
        s=[]
        for k in range(4):
            ysub=y*4+k; a=xh+(ysub-yhb)*dxh; b=xm+(ysub-yhb)*dxm if ysub<ym else xl+(ysub-ym)*dxl
            s.append('%s h %.3f m/l %.3f'%('.' if yh<=ysub<yl else 'x',a/32768,b/32768))
        print('   y',y,' | '.join(s))
