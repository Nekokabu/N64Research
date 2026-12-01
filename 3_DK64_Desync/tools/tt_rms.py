# rms.py <console> <model>...: rms of (model - console) per-transfer loss over all rows with a load, per model file; optional row filter (substring list after --)
import sys, collections
args=sys.argv[1:]; flt=None
if '--' in args: i=args.index('--'); flt=args[i+1:]; args=args[:i]
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[2],f[1])].append(int(f[6]) or int(f[5]))
    return {k:(sum(v)/len(v), sum(L[k])/max(1,len(L[k]))) for k,v in T.items()}
def base(r):
    for x in ('_d16','_d4112','_i32','_i8192','_s16'):
        if x in r: return r.split(x)[0]
    return r
c=load(args[0])
for fn in args[1:]:
    m=load(fn); d=[]
    for (r,n) in c:
        if r==base(r) or (r,n) not in m or (base(r),n) not in c or (base(r),n) not in m: continue
        if flt and not any(x in r for x in flt): continue
        lc=(c[(r,n)][0]-c[(base(r),n)][0])/c[(r,n)][1]*4/3; lm=(m[(r,n)][0]-m[(base(r),n)][0])/m[(r,n)][1]*4/3; d.append(lm-lc)
    print(f'{fn[-14:]:14s} rows {len(d)} mean {sum(d)/len(d):+.2f} rms {(sum(x*x for x in d)/len(d))**0.5:.2f}')
