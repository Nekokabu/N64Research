# tt95plain.py <result>...: task_timing v95: what a CPU transfer costs the RDP beside the write-only triangles of
# bar_h2414 = (loss of the _x list - loss of the _nodraw list) / (rounds of the _x list - rounds of the _nodraw list),
# RDP clocks a transfer; and the same for all the drawing (whole list - _nodraw). One column per result file
import sys, collections
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[1],f[2])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[1],f[2])].append(int(f[6]))
    return {k:(sum(v)/len(v), sum(L[k])/len(L[k])) for k,v in T.items() if L[k]}
fs=[load(f) for f in sys.argv[1:]]
for d in ('bar_h2414','bar_s1716'):
    for vi in ('q_off','q_game'):
        for part,sfx in (('write-only triangles','_x'),('all drawing','')):
            if sfx=='_x' and d!='bar_h2414': continue
            s=f'{d[4:]:6s} {vi:7s} {part:21s}'
            for ld in ('_d16','_d4112','_i32','_s16'):
                s+=f' {ld[1:]:>6s}'
                for f in fs:
                    try:
                        a=f[(d,vi+sfx+ld)]; a0=f[(d,vi+sfx)]; n=f[(d,vi+'_nodraw'+ld)]; n0=f[(d,vi+'_nodraw')]
                        s+=f' {((a[0]-a0[0])-(n[0]-n0[0]))/(a[1]-n[1])*4/3:6.2f}'
                    except KeyError: s+='      -'
            print(s)
