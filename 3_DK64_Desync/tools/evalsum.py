import sys,math
R='/home/claude/out/rb_runs/'; H='/home/claude/out/final_v8/hw/'
import os
def loadX(p):
    d={};t={};order=[]
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='X' and len(f)>=6 and f[4].isdigit():
            k=(f[1].replace('.bin',''),f[2],f[3])
            if k not in d: order.append(k)
            d[k]=int(f[4])
        if f[0]=='XT': t[f[1].replace('.bin','')]=(int(f[2]),int(f[3]))
    if os.path.exists(p+'.cyc'):
        #ares only: the pass-rate estimator carries over from the previous list, so the first of the 3 runs can be cheaper
        #than the steady state; scale the reported minimum to the third run
        cyc=[int(l.split()[1]) for l in open(p+'.cyc')]
        if len(cyc)>=3+3*len(order):
            for i,k in enumerate(order):
                c=cyc[3+3*i:6+3*i]
                if min(c)>0: d[k]=int(round(d[k]*c[2]/min(c)))
        else: print('   (no steady-state correction for',p,len(cyc),len(order),')')
    return d,t
for tag in sys.argv[1:]:
    out=[]
    for v,hwf in (('v29','v29_ntsc_001.txt'),('v38','v38_ntsc_001.txt')):
        hw,_=loadX(H+hwf); ar,_=loadX(R+'%s_%s.txt'%(v,tag))
        for k in hw:
            if k[1]=='full' and k[2]=='vi_off' and k in ar and not (v=='v38' and k[0].startswith('mgc')): out.append((k[0],100*(ar[k]/hw[k]-1)))
    print(tag,'lists full:',' '.join('%s %+.1f'%(n.replace('mgc_','').replace('dk64_','dk_'),p) for n,p in out))
    mg=[p for n,p in out if n.startswith('mgc')]; print('   mgc mean %+.2f rms %.2f'%(sum(mg)/len(mg),math.sqrt(sum(p*p for p in mg)/len(mg))))
    for v,hwf in (('v46','v46_ntsc_001.txt'),('v51','v51_ntsc_001.txt')):
        hw,tt=loadX(H+hwf); ar,_=loadX(R+'%s_%s.txt'%(v,tag))
        for L in tt:
            hn,an=hw[(L,'tri_none','vi_off')],ar[(L,'tri_none','vi_off')]; res=[];sh=sa=0
            for c in range(12):
                k=(L,'chunk%02d'%c,'vi_off'); h,a=hw[k]-hn,ar[k]-an; res.append(h-a); sh+=h; sa+=a
            print('   %s %-12s full %+5.1f%% none %+5.1f%% chunks sum %+5.1f%% rms %5.0f | %s'%(v,L.replace('mgc_',''),100*(ar[(L,'full','vi_off')]/hw[(L,'full','vi_off')]-1),100*(an/hn-1),100*(sa/sh-1),math.sqrt(sum(r*r for r in res)/12),' '.join('%+d'%(-r/100) for r in res)))
