# tt87classes.py <console> <model>: task_timing v87: time of the triangles by height class (the row less the row without
# drawing), in RDP clocks a triangle: console, model, model - console; and the class totals in ticks
import sys, collections
def load(fn):
    T=collections.defaultdict(list); C={}
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='C' and len(f)>12: C[f[1]]=[int(x) for x in f[3:13]]
    return {k:sum(v)/len(v) for k,v in T.items()}, C
(c,C),(m,_)=load(sys.argv[1]),load(sys.argv[2])
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
cls=['_t2','_t4','_t8','_t16','_tbig']
for pre in ('q_off','q_game'):
    print(pre, '  clocks a triangle: console model diff (triangles) | sum of the classes: ticks model - console')
    tot={n:[0,0] for n in names}
    for i,k in enumerate(cls):
        s=f'  {k[1:]:5s}'
        for n in names:
            cnt=C[n][i]; pc=(c[(pre+k,n)]-c[(pre+'_nodraw',n)]); pm=(m[(pre+k,n)]-m[(pre+'_nodraw',n)])
            tot[n][0]+=pc; tot[n][1]+=pm
            s+=f' | {n[4:]} {pc/cnt*4/3:7.1f} {pm/cnt*4/3:7.1f} {(pm-pc)/cnt*4/3:+6.1f} ({cnt:3d}) {100*(pm/pc-1):+5.1f}%'
        print(s)
    print('  all  '+''.join(f' | {n[4:]} {tot[n][0]:8.0f} {tot[n][1]:8.0f} {tot[n][1]-tot[n][0]:+7.0f} ticks {100*(tot[n][1]/tot[n][0]-1):+5.1f}%' for n in names))
    print('  nodraw'+''.join(f' | {n[4:]} {c[(pre+"_nodraw",n)]:8.0f} {m[(pre+"_nodraw",n)]:8.0f} {100*(m[(pre+"_nodraw",n)]/c[(pre+"_nodraw",n)]-1):+5.1f}%' for n in names))
