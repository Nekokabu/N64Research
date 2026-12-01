import re, collections
def feats(path):
    out=[]
    for l in open(path, errors='replace'):
        if not l.startswith('FEAT'): continue
        f=l.split(); d={'sp':{}}
        for t in f[2:]:
            k,v=t.split('=')
            if k[0].isdigit() and len(k)==4:
                c,n=v.split(':'); d['sp'][tuple(int(x) for x in k)]=(float(c),int(n))
            else: d[k]=float(v)
        out.append(d)
    return out
def j61(path):
    d=collections.OrderedDict()
    for l in open(path, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]!='J' or len(f)<12: continue
        d.setdefault(f[1].replace('.bin',''),{})[f[2]]=dict(clock=int(f[4]),ops=int(f[5]),loss=float(f[6]),ticks=int(f[7]),pipebusy=int(f[8]),tmem=int(f[9]),bufbusy=int(f[10]))
    return d
def i60(path):
    d=collections.OrderedDict()
    for l in open(path, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]!='I' or len(f)<9: continue
        d[f[1],int(f[2]),f[3],f[5]]=(float(f[8]),int(f[6]))
    return d
import os
D=os.path.dirname(os.path.abspath(__file__)); R=D+'/'; H=D+'/../../hw/'
def load61():
    F=feats(R+'v61_feat.txt'); hw=j61(H+'v61_ntsc_001.txt'); rows=[]
    for i,(n,v) in enumerate(hw.items()):
        rows.append((n, F[3+i*18+2], v))
    return rows
if __name__=='__main__':
    for n,f,v in load61():
        t=f['total']; sp=f['sp']
        tri_sp=sum(c for k,(c,_) in sp.items() if k[0]==0); rect_sp=sum(c for k,(c,_) in sp.items() if k[0]==1)
        def sh(sel): return sum(c for k,(c,_) in sp.items() if sel(k))/t
        print('%-12s tot %8.0f hwclk %8d | trifix %.3f load %.3f (hw tmem %.3f) rect %.3f other %.3f | spans: noZ %.3f zcmp %.3f zupd %.3f zboth %.3f copy %.3f fill %.3f | imrd %.3f | zfail %.3f zpass %.2f | chase %.2f g250 %.2f' % (
            n[:12], t, v['none']['clock'], (f['tri']-tri_sp)/t, f['load']/t, v['none']['tmem']/v['none']['clock'], f['rect']/t, (t-f['tri']-f['rect']-f['load'])/t,
            sh(lambda k:k[1]==0), sh(lambda k:k[1]==1), sh(lambda k:k[1]==2), sh(lambda k:k[1]==3), sh(lambda k:k[1]==4), sh(lambda k:k[1]==5), sh(lambda k:k[1]<4 and k[2]==1), f['zfail']/t, f['zpass'], v['chase']['loss'], v['chase_gap250']['loss']))
