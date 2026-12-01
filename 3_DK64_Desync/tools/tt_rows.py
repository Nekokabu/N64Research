import sys, collections
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: d[(f[2],f[3])].append((int(f[5]),int(f[6])))
    return {k:(sum(x[0] for x in v)/len(v),sum(x[1] for x in v)/len(v),len(v)) for k,v in d.items()}
c=T(sys.argv[1]); ms=[T(f) for f in sys.argv[2:]]
print('row (mean over the dumps and runs)'.ljust(48)+'console t_sp    t_dp | model - console: t_sp t_dp for each model file')
for k in sorted(c):
    if not all(k in m and m[k][2]==c[k][2] for m in ms): continue
    s=f'{k[0]+"|"+k[1]:48s}{c[k][0]:9.0f} {c[k][1]:9.0f} |'
    for m in ms: s+=f'  {100*(m[k][0]/c[k][0]-1) if c[k][0] else 0:+5.1f}% {100*(m[k][1]/c[k][1]-1) if c[k][1] else 0:+5.1f}%'
    print(s)
