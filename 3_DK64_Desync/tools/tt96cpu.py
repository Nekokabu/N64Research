# tt96cpu.py <result>...: task_timing v96: transfers at uneven intervals. Per row and result file (console, model, ...):
#   rest = ticks of Count one load takes the CPU with the RCP at rest (W line), busy = the same beside the RDP alone
#   (or, q_task rows, beside the real task while the RSP runs), wait = busy - rest, rdp = RDP clocks lost per load.
# A round's time is taken less its pause (1.5 ticks x pause rounds, J and W lines) and less the row without a load.
import sys, collections
PAUSE=1.5
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list); W=collections.defaultdict(list); J=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[1],f[2])].append((int(f[5]),int(f[6])))
        if f[0]=='L' and len(f)>6: L[(f[1],f[2])].append((int(f[5]),int(f[6])))
        if f[0]=='W' and len(f)>6: W[(f[1],f[2])].append((int(f[4]),int(f[5]),int(f[6])))
        if f[0]=='J' and len(f)>5: J[(f[1],f[2])].append((int(f[4]),int(f[5])))
    out={}
    for k in T:
        if not L[k] or not J[k]: continue
        task='q_task' in k[1]; i=0 if task else 1
        t=sum(x[i] for x in T[k]); n=sum(x[i] for x in L[k]); p=sum(x[i] for x in J[k])
        if not n: continue
        busy=(t-PAUSE*p)/n
        rest=sum(a-PAUSE*c for a,b,c in W[k])/sum(b for a,b,c in W[k]) if W[k] else float('nan')
        out[k]=(rest,busy,sum(x[1] for x in T[k])/len(T[k]),n/len(L[k]))
    return out
fs=[load(f) for f in sys.argv[1:]]
def base(r):
    for x in ('_d16','_d4112','_i32','_s16'):
        if r.endswith(x): return r[:-len(x)]
    return r
print('list   row                      '+'  '.join(f'file{i+1}: rest   busy   wait    rdp' for i in range(len(fs))))
for k in fs[0]:
    d,r=k; kb=(d,base(r)); s=f'{d[4:]:6s} {r:24s}'
    for f in fs:
        if k not in f or kb not in f: s+='        -      -      -      -  '; continue
        w,b,t,n=f[k]; w0,b0,t0,n0=f[kb]
        if kb==k: s+=f' round{w:6.2f} {b:6.2f} {"":6s} {"":6s}  '
        else: s+=f' load {w-w0:6.2f} {b-b0:6.2f} {(b-b0)-(w-w0):+6.2f} {(t-t0)/n*4/3:6.2f}  '
    print(s)
