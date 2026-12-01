import sys, statistics as st
def load(fn):
    T={}; Sx={}
    for l in open(fn, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T.setdefault((f[1], f[2]+f[3].replace('idle','')), []).append(int(f[6]))
        elif f[0]=='S' and len(f)>4: Sx.setdefault((f[1], f[2]), []).append({int(c):(int(t),int(d)) for t,d,c in (x.split(':') for x in f[5:])})
    return T,Sx
on_name, off_name = sys.argv[2], 'off_trace+bigfifo+frozen'
for fn in sys.argv[3:]:
    T,Sx=load(fn); print('==', fn.split('/')[-1])
    allr=[]
    for d in sorted({k[0] for k in Sx}):
        a=Sx[(d,off_name)][-1]; b=Sx[(d,on_name)][-1]
        common=[c for c in a if c in b and a[c][0]>0]
        r=[(a[c][1], b[c][1]/a[c][1], b[c][0]) for c in common]
        allr+=r
        soff=sum(a[c][1] for c in common); son=sum(b[c][1] for c in common)
        toff=st.median(T[(d,off_name)]); ton=st.median(T[(d,on_name)])
        print(f'  {d:9s} stands paired {len(common):3d}  sum off {soff:7d} on {son:7d} {100*(son/soff-1):+5.1f}%   rest off {toff-soff:8.0f} on {ton-son:8.0f} {100*((ton-son)/(toff-soff)-1):+5.1f}%   whole {100*(ton/toff-1):+5.1f}%')
    for lo,hi in ((2000,4000),(4000,8000),(8000,20000),(20000,10**9)):
        x=sorted(q for l,q,t in allr if lo<=l<hi)
        if x: print(f'    stands {lo:6d}..{hi if hi<10**9 else 0:6d}: n {len(x):3d}  ratio median {st.median(x):.3f}  p10 {x[len(x)//10]:.3f}  p90 {x[9*len(x)//10]:.3f}')
