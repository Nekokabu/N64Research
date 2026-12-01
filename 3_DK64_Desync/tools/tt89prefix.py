# tt89prefix.py <console> <model> [triangle log of the model]: task_timing v89: the list cut after the first n drawing
# commands. The time of each step of 16 (row p(n+16) - row p(n)), in ticks: console, model, model - console, and what the
# step holds (triangles of mode a / b / c / x, texture rectangles, fill rectangles); with the model's triangle log
# (ARES_TRI_LOG=1 ARES_CMD_LOG=1) also the spans, pixels and share of pixels passing the depth test. Then the sums by the
# kind a step is made of, and the difference in clocks a command for the steps of one kind.
import sys, collections
def load(fn):
    T=collections.defaultdict(list); P={}; order=[]
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7:
            if (f[1],f[2]) not in T: order.append((f[1],f[2]))
            T[(f[1],f[2])].append(int(f[6]))
        if f[0]=='P' and len(f)>10: P[(f[1],f[2])]=[int(x) for x in f[3:12]]
    return {k:sum(v)/len(v) for k,v in T.items()}, P, order, {k:len(v) for k,v in T.items()}
c,P,_,_=load(sys.argv[1]); m,Pm,order,runs=load(sys.argv[2])
if not P: P=Pm
tri={}
if len(sys.argv)>3:
    segs=[]; cur=[]
    for l in open(sys.argv[3],errors='replace'):
        if l.startswith('CMD'): segs.append(cur); cur=[]
        elif l.startswith('TRI'): cur.append({k:float(v) for k,v in (x.split('=') for x in l.split()[1:])})
    i=0
    for key in order:
        tri[key]=segs[i]; i+=runs[key]
names=[]
for k in order:
    if k[0] not in names: names.append(k[0])
kinds=['a','b','c','x','tex','fill']
tot=collections.defaultdict(lambda:[0,0.0,0.0,0.0,0.0])
for n in names:
    rows=sorted(r for (d,r) in c if d==n and (d,r) in m)
    print(n, f'  no drawing: console {c[(n,rows[0])]:.0f} model {m[(n,rows[0])]:.0f} ({100*(m[(n,rows[0])]/c[(n,rows[0])]-1):+.1f}%)   whole list: console {c[(n,rows[-1])]:.0f} model {m[(n,rows[-1])]:.0f} ({100*(m[(n,rows[-1])]/c[(n,rows[-1])]-1):+.1f}%)')
    for r0,r1 in zip(rows,rows[1:]):
        k0,k1=P[(n,r0)],P[(n,r1)]; comp=[k1[2+i]-k0[2+i] for i in range(6)]; nn=sum(comp)
        dc=c[(n,r1)]-c[(n,r0)]; dm=m[(n,r1)]-m[(n,r0)]
        s=f'  {r0[-3:]}-{min(k1[0],k1[1]):3d} '+' '.join(f'{kinds[i]}{comp[i]}' for i in range(6) if comp[i]).ljust(22)+f' console {dc:8.0f} model {dm:8.0f} diff {dm-dc:+7.0f} ({100*(dm/dc-1) if dc>0 else 0:+6.1f}%) {(dm-dc)*4/3/max(nn,1):+7.1f} clk/cmd'
        extra=(0,0,0.0)
        if tri:
            t0,t1=tri[(n,r0)],tri[(n,r1)]; new=t1[len(t0):]
            if new:
                sp=sum(t['spans'] for t in new); px=sum(t['px'] for t in new); zp=sum(t['zpass'] for t in new)/max(1,sum(t['zpx'] for t in new))
                s+=f'  [spans {sp/len(new):5.1f} px {px/len(new):7.1f} zpass {zp:.2f}]'; extra=(sp,px,zp)
        print(s)
        pure=[i for i in range(6) if comp[i]]
        key=kinds[pure[0]] if len(pure)==1 else 'mixed'
        if key in 'abc' and tri and extra[2]<0.5: key+=' (most pixels failing)'
        t=tot[key]; t[0]+=nn; t[1]+=dc; t[2]+=dm; t[3]+=extra[0]; t[4]+=extra[1]
print('steps of one kind, all lists: commands, console ticks, model ticks, model - console, clocks a command')
for k,t in sorted(tot.items()):
    print(f'  {k:28s} {t[0]:4d} {t[1]:9.0f} {t[2]:9.0f} {t[2]-t[1]:+8.0f} ({100*(t[2]/t[1]-1) if t[1] else 0:+5.1f}%) {(t[2]-t[1])*4/3/max(t[0],1):+7.1f} clk/cmd'+(f'  spans {t[3]/t[0]:.1f} px {t[4]/t[0]:.1f}' if t[3] else ''))
