# tt93kinds.py <console> <model>: task_timing v93: the list with one kind of drawing kept, alone and with the task's SP DMA
# transfers replayed beside it. For each kind: t_dp alone (ticks), transfers started, RDP clocks lost a transfer: console |
# model; and the loss a transfer while the RDP draws that kind alone (the row less the part without drawing, which the
# _nodraw row gives): console | model
import sys, collections
def load(fn):
    T=collections.defaultdict(list); R=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='R' and len(f)>5: R[(f[2],f[1])].append(int(f[4]))
    return {k:sum(v)/len(v) for k,v in T.items()}, {k:sum(v)/len(v) for k,v in R.items()}
(c,cr),(m,mr)=load(sys.argv[1]),load(sys.argv[2])
names=[]
for k in c:
    if k[1] not in names: names.append(k[1])
for vi in ('q_off','q_game'):
    print(vi,'  kind: alone, transfers, clocks a transfer [while drawing that kind]: console | model')
    for n in names:
        print(' ',n)
        nd={}
        for d,dr,lab in ((c,cr,'c'),(m,mr,'m')):
            k=(vi+'_nodraw',n); nd[lab]=(d[k],(d[(vi+'_nodraw_r',n)]-d[k])*4/3/dr[(vi+'_nodraw_r',n)])
        for kind in ('_full','_nodraw','_a','_b','_c','_x','_rect'):
            s=f'    {kind[1:]:7s}'
            for d,dr,lab in ((c,cr,'c'),(m,mr,'m')):
                k=(vi+kind,n); kr=(vi+kind+'_r',n)
                if k not in d or kr not in d or kr not in dr: s+=' |'+' '*40; continue
                add=(d[kr]-d[k])*4/3; per=add/dr[kr]; part=d[k]-nd[lab][0]
                s+=f' | {d[k]:8.0f} {dr[kr]:6.0f} {per:6.1f}'
                # the time beside the replay splits like the time alone: T = T_nodraw + T_kind
                s+=f' [{(per*d[k]-nd[lab][1]*nd[lab][0])/part:6.1f}]' if kind!='_nodraw' and part>0.05*d[k] else '         '
            print(s)
