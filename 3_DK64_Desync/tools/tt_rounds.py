# tt_rounds.py <console> <model>: tight-loop rows with fills: ticks a round (t_dp / accesses) on the console and in the model,
# and model - console of t_dp and of the number of accesses in %; mean over the lists and runs
import sys, collections
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>10 and int(f[10]): d[f[2]].append((int(f[6]),int(f[10])))
    return {k:[sum(x[i] for x in v)/len(v) for i in range(2)]+[len(v)] for k,v in d.items()}
c=T(sys.argv[1]); m=T(sys.argv[2])
print('row'.ljust(26)+'console ticks/round   model   diff    t_dp%  accesses%')
for k in c:
    if k in m and m[k][2]==c[k][2]:
        a,b=c[k][0]/c[k][1],m[k][0]/m[k][1]
        print(f'{k:26s}{a:10.2f}{b:14.2f}{a-b:+7.2f}{100*(m[k][0]/c[k][0]-1):+8.1f}{100*(m[k][1]/c[k][1]-1):+8.1f}')
