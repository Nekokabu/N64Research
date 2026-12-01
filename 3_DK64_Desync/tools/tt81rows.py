# tt81rows.py <console> <model>: task_timing v80 to v82: t_dp (ticks) of every row and list, console and model; then the
# line through the _allnop rows (ticks = a + b x words turned into No_Op) and what a sync costs (_synconly - _allnop)
import sys, collections
def load(fn):
    T=collections.defaultdict(list); N={}
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='N' and len(f)>12: N[(f[2],f[1])]=[int(x) for x in f[3:]]
    return {k:sum(v)/len(v) for k,v in T.items()}, N
(c,N),(m,_)=load(sys.argv[1]),load(sys.argv[2])
names=[]; rows=[]
for k in c:
    if k[1] not in names: names.append(k[1])
    if k[0] not in rows: rows.append(k[0])
print('row (console model)'.ljust(24)+' | '.join(n[4:].center(15) for n in names))
for r in rows: print(f'{r:24s}'+' | '.join(f'{c[(r,n)]:7.0f} {m.get((r,n),0):7.0f}' for n in names))
for pre in ('q_off','q_game'):
    r=pre+'_allnop'
    if (r,names[0]) not in c or (r,names[0]) not in N or len(names)<2: continue
    for lab,d in (('console',c),('model',m)):
        xs=[N[(r,n)][9] for n in names]; ys=[d[(r,n)] for n in names]
        mx=sum(xs)/len(xs); my=sum(ys)/len(ys); b=sum((x-mx)*(y-my) for x,y in zip(xs,ys))/sum((x-mx)**2 for x in xs); a=my-b*mx
        print(f'{r} {lab}: ticks = {a:.0f} + {b:.3f} x words; residuals '+' '.join(f'{y-a-b*x:+.0f}' for x,y in zip(xs,ys)))
    if (pre+'_synconly',names[0]) in c:
        print(f'{pre} a sync (console model): '+' | '.join(f'{(c[(pre+"_synconly",n)]-c[(r,n)])/N[(r,n)][5]:.1f} {(m[(pre+"_synconly",n)]-m[(r,n)])/N[(r,n)][5]:.1f}' for n in names))
