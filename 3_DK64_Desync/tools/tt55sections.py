import sys, collections
def F(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='F' and f[1]=='bar_g3395': d[f[2].replace('+bigfifo+frozen','')].append([int(x,16) for x in f[5].split()])
    return {k:[sum(c)/len(c) for c in zip(*v)] for k,v in d.items()}
c=F(sys.argv[1]); ms=[F(f) for f in sys.argv[2:]]; SEC=64
n=len(c['off_trace'])
print('bar_g3395, the RDP alone, 16 dear data fills a round: time with the fills / without, per 8 KiB of the list; console | '+' | '.join(sys.argv[2:]))
tot=[[0,0] for _ in range(1+len(ms))]
for a in range(0,n,SEC):
    def r(x):
        b=sum(x['off_trace'][a:a+SEC]); ch=sum(x['off_trace_chase'][a:a+SEC]); return b,ch
    b,ch=r(c); s=f'{a*128:6d} base {b:7.0f} ticks  console {ch/b:.3f}'; tot[0][0]+=b; tot[0][1]+=ch
    for i,m in enumerate(ms):
        mb,mc=r(m); s+=f' | {mc/mb:.3f} (base {100*(mb/b-1):+.1f}%)'; tot[i+1][0]+=mb; tot[i+1][1]+=mc
    print(s)
print(' all   console %.3f'%(tot[0][1]/tot[0][0])+''.join(' | %.3f'%(t[1]/t[0]) for t in tot[1:]))
