# tt80kinds.py <result>...: task_timing v80: t_dp (ticks) of every row and list, one column per result file (console,
# model, ...), the last file as a percentage of the first; then per list what the kinds of command take:
#   loads = _nodraw - _nodraw_noload, syncs = _nodraw - _nodraw_nosync, a No_Op word = _allnop / words (N line),
#   drawing = (none) - _nodraw, loads beside drawing = (none) - _noload, syncs beside drawing = (none) - _nosync
import sys, collections
def load(fn):
    T=collections.defaultdict(list); N={}
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='N' and len(f)>11: N[f[1]]=[int(x) for x in f[3:13]]
    return {k:sum(v)/len(v) for k,v in T.items()}, N
fs=[load(f) for f in sys.argv[1:]]
rows=[]; names=[]
for k in fs[0][0]:
    if k[0] not in rows: rows.append(k[0])
    if k[1] not in names: names.append(k[1])
def cell(vals):
    s=' '.join(f'{v:8.0f}' for v in vals)
    if len(vals)>1 and vals[0]: s+=f' {100*(vals[-1]/vals[0]-1):+5.1f}%'
    return s
print('ticks'.ljust(28)+' | '.join(n[4:].center(9*len(fs)+7) for n in names))
for r in rows: print(f'{r:28s}'+' | '.join(cell([f[0].get((r,n),0) for f in fs]) for n in names))
for pre in ('q_off','q_game'):
    if (pre,names[0]) not in fs[0][0]: continue
    print()
    N=fs[0][1]
    for lab,a,b,div in (('drawing',pre,pre+'_nodraw',None),('loads (no drawing)',pre+'_nodraw',pre+'_nodraw_noload',4),('loads (beside drawing)',pre,pre+'_noload',4),
                        ('syncs (no drawing)',pre+'_nodraw',pre+'_nodraw_nosync',5),('syncs (beside drawing)',pre,pre+'_nosync',5),('other commands',pre+'_nodraw_noload_nosync',pre+'_allnop',6),('all No_Op',pre+'_allnop',None,9)):
        print(f'{pre[2:]+" "+lab:28s}'+' | '.join(cell([f[0][(a,n)]-(f[0][(b,n)] if b else 0) for f in fs]) for n in names))
        if div is not None:
            print(f'{"   ticks each":28s}'+' | '.join(' '.join(f'{(f[0][(a,n)]-(f[0][(b,n)] if b else 0))/max(1,N[n][div]):8.1f}' for f in fs).ljust(9*len(fs)+7) for n in names))
