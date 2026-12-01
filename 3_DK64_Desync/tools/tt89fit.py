# tt89fit.py <console> <model> <draw log of the model (.gz)>: task_timing v89: least-squares fits of model - console over the steps of 16
# drawing commands, in RDP clocks: a term per passing mode c triangle, per passing span of mode b, per triangle whose spans all fail, the
# share of the model's time for mode a and for texture rectangles, and others. The log: ARES_TRI_LOG=1 ARES_CMD_LOG=1 (lines TRI, RECT, CMD .. 29)
import sys, collections, numpy as np
def load(fn):
    T=collections.defaultdict(list); order=[]
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7:
            if (f[1],f[2]) not in T: order.append((f[1],f[2]))
            T[(f[1],f[2])].append(int(f[6]))
    return {k:sum(v)/len(v) for k,v in T.items()}, order
c,_=load(sys.argv[1]); m,order=load(sys.argv[2])
segs=[];cur=[]
import gzip
for l in (gzip.open(sys.argv[3],'rt') if sys.argv[3].endswith('.gz') else open(sys.argv[3])):
    if l.startswith('CMD'): segs.append(cur); cur=[]
    else:
        d={k:float(v) for k,v in (x.split('=') for x in l.split()[1:])}; d['k']=l[:3]; cur.append(d)
full={}
for i,key in enumerate(order): full[key[0]]=segs[2*i]   # the last row of a list ends up here
def mode(t):
    if t['k']=='REC': return 'fill' if t['fill'] else 'tex'
    return 'a' if t['ir'] and t['zu'] and t['zc'] else 'b' if t['ir'] and t['zc'] else 'c' if t['zu'] and t['zc'] else 'x'
chunks=[]
for n in full:
    rows=sorted(r for (d,r) in c if d==n); dr=full[n]
    for r0,r1 in zip(rows,rows[1:]):
        a=int(r0[-3:]); ds=dr[a:a+16]
        chunks.append(dict(list=n,a=a,ds=ds,res=((m[(n,r1)]-m[(n,r0)])-(c[(n,r1)]-c[(n,r0)]))*4/3,con=(c[(n,r1)]-c[(n,r0)])*4/3))
def F(ch,name):
    v=0.0
    for t in ch['ds']:
        mo=mode(t)
        if mo in 'abcx':
            sp=t['spans']; hid=t['hid']; ps=t['zpass']/t['zpx'] if t['zpx'] else 1.0
            allfail = sp>0 and hid>=sp
            if name==mo+'_n': v+=1
            if name==mo+'_pass_n' and not allfail: v+=1
            if name==mo+'_fail_n' and allfail: v+=1
            if name==mo+'_tiny' and sp<=2 and not allfail: v+=1
            if name==mo+'_spans': v+=sp
            if name==mo+'_pspans': v+=sp-hid
            if name==mo+'_hid': v+=hid
            if name==mo+'_px': v+=t['px']
            if name==mo+'_ppx': v+=t['zpass'] if t['zpx'] else t['px']
            if name==mo+'_cyc': v+=t['cyc']
            if name==mo+'_big_cyc' and t['px']>=200: v+=t['cyc']
            if name==mo+'_wide' : v+=max(0.0,t['px']-16*sp)
        else:
            if name==mo+'_n': v+=1
            if name==mo+'_rows': v+=t['rows']
            if name==mo+'_px': v+=t['rows']*t['w']
            if name==mo+'_cyc': v+=t['cyc']
    return v
def fit(names,sel=lambda ch:True,show=False):
    cs=[ch for ch in chunks if sel(ch)]
    A=np.array([[F(ch,nm) for nm in names] for ch in cs]); y=np.array([ch['res'] for ch in cs])
    x=np.linalg.lstsq(A,y,rcond=None)[0]; r=y-A@x
    print(f'{len(cs):3d} steps rms {np.sqrt(np.mean(y**2)):7.1f} -> {np.sqrt(np.mean(r**2)):7.1f} clk/step | '+'  '.join(f'{nm} {v:+.3f}' for nm,v in zip(names,x)))
    if show:
        for ch,rr,yy in zip(cs,r,y): print(f"   {ch['list'][4:]} {ch['a']:3d} before {yy:+8.0f} after {rr:+8.0f}")
    return x
if __name__=='__main__':
    small=lambda ch: ch['con']<20000
    print('all steps'); fit([])
    print('small steps (under 20000 clocks)'); fit([],small)
    fit(['c_pass_n'],small); fit(['c_pass_n','b_pass_n'],small); fit(['c_pass_n','c_tiny','b_pass_n','b_tiny'],small)
    fit(['c_pass_n','c_pspans','b_pass_n','b_pspans'],small)
    fit(['c_pspans','b_pspans'],small)
    fit(['c_pass_n','b_pspans'],small)
    fit(['c_pass_n','b_pspans','a_fail_n'],small)
    fit(['c_pass_n','b_pspans','a_fail_n','a_hid'],small)
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc'],small)
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_n','tex_cyc'],small)
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_cyc'],small)
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_cyc','c_fail_n','b_fail_n'],small)
    print('all steps'); fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_cyc'])
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_cyc','a_hid'])
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_cyc','a_wide'])
    fit(['c_pass_n','b_pspans','a_fail_n','a_cyc','tex_cyc','x_cyc','fill_cyc'])
