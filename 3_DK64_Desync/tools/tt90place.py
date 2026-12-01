# tt90place.py <console> <model>: task_timing v90: the list read from megabyte 5, megabyte 4, a frame buffer of the game
# (megabyte 1 or 2), and the game's own FIFO: t_sp and t_dp of each row, console and model, and the differences between
# the places; and the lines of the place test (No_Op lists at six addresses)
import sys, collections
def load(fn):
    T=collections.defaultdict(list); P=[]
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append((int(f[5]),int(f[6])))
        if l.startswith('# v90 place test'): P.append(l.rstrip('\n'))
    return {k:(sum(a for a,b in v)/len(v),sum(b for a,b in v)/len(v)) for k,v in T.items()}, P
(c,P),(m,Pm)=load(sys.argv[1]),load(sys.argv[2])
print('console:'); [print(' ',l[2:]) for l in P]
print('model:'); [print(' ',l[2:]) for l in Pm[:1]+Pm[-1:]]
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
for vi in ('q_off','q_game'):
    print(vi,' ticks: console / model (model - console)')
    for n in names:
        print(' ',n)
        for row in ('','_bigfifo_m5','_bigfifo_m4','_bigfifo_fb','_frozen_m5','_frozen_m4','_frozen_fb'):
            k=(vi+row,n)
            if k not in c or k not in m: continue
            ref=(vi+row[:-3]+'_m5',n) if row else None
            s=f'    {(row or "(own FIFO)"):14s} t_sp {c[k][0]:8.0f} / {m[k][0]:8.0f} ({100*(m[k][0]/c[k][0]-1):+5.2f}%)  t_dp {c[k][1]:8.0f} / {m[k][1]:8.0f} ({100*(m[k][1]/c[k][1]-1):+5.2f}%)'
            if ref and ref!=k and ref in c: s+=f'   against _m5: t_sp {c[k][0]-c[ref][0]:+6.0f} / {m[k][0]-m[ref][0]:+6.0f}  t_dp {c[k][1]-c[ref][1]:+6.0f} / {m[k][1]-m[ref][1]:+6.0f}'
            print(s)
