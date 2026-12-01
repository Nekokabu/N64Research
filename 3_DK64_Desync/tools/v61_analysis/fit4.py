import numpy as np, collections
from joint import r61, r62, cat
def slope(h, keys):
    pts=[(h[c]['ops'], h[c]['clock']-h['none']['clock']) for c in keys]
    x=np.array([p[0] for p in pts],float); y=np.array([p[1] for p in pts],float)
    return np.polyfit(x,y,1)[0]
rows=r61+r62
Y={'sparse':[slope(r['hw'],('chase_gap250','chase_gap1000')) for r in r61]+[slope(r['hw'],('chase_gap125','chase_gap250','chase_gap500')) for r in r62],
   'chase':[r['hw']['chase']['loss'] for r in rows],'icache':[r['hw']['icache']['loss'] for r in rows]}
C=[cat(r,0) for r in rows]
sL=np.array([c.get('load',0) for c in C]); sF=np.array([c.get('fill',0) for c in C])
def grp(n):
    if '/' in n: return '62'
    if n.startswith('mgc'): return 'MGC'
    if n.startswith('dk'): return 'DK'
    return 'BAR0' if int(''.join(ch for ch in n if ch.isdigit())[:4]) in (1716,2274,1745,1767,2316,1800,1840,1905) else 'BAR1'
G=[grp(r['name']) for r in rows]
for t,Ll in (('sparse',4.2),('chase',4.1),('icache',4.0)):
    y=np.array(Y[t])
    # model A: B*(1-sL)+Ll*sL
    B=((y-Ll*sL)*(1-sL)).sum()/((1-sL)**2).sum(); res=B*(1-sL)+Ll*sL-y
    print('%-6s load %.1f only: B %.2f rms %.2f | %s'%(t,Ll,B,np.sqrt((res**2).mean()),' '.join('%s %+.2f'%(g,np.mean([e for e,gg in zip(res,G) if gg==g])) for g in ('MGC','BAR0','BAR1','DK','62'))))
    A=np.column_stack([1-sL-sF,sF]); x,*_=np.linalg.lstsq(A,y-Ll*sL,rcond=None); res=A@x+Ll*sL-y
    print('       + fill: B %.2f Lfill %.1f rms %.2f | %s'%(x[0],x[1],np.sqrt((res**2).mean()),' '.join('%s %+.2f'%(g,np.mean([e for e,gg in zip(res,G) if gg==g])) for g in ('MGC','BAR0','BAR1','DK','62'))))
    res=9.95*np.ones(len(y))-y if t!='icache' else 6.1-y
    print('       constant (series v23): rms %.2f | %s'%(np.sqrt((res**2).mean()),' '.join('%s %+.2f'%(g,np.mean([e for e,gg in zip(res,G) if gg==g])) for g in ('MGC','BAR0','BAR1','DK','62'))))
