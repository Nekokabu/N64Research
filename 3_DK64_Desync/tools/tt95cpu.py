# tt95cpu.py <result>...: task_timing v95: how long a transfer takes the CPU. Ticks of Count a round of the load loop
# with the RCP at rest (W line) and beside the RDP alone (t_dp / rounds of the L line), each less the row without a
# load (same pause); one column per result file (console, model, ...)
import sys, collections
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list); W=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[1],f[2])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[1],f[2])].append(int(f[6]))
        if f[0]=='W' and len(f)>5: W[(f[1],f[2])].append(int(f[4])/int(f[5]))
    return {k:(sum(T[k])/sum(L[k]), sum(W[k])/len(W[k]) if W[k] else float('nan')) for k in T if sum(L[k])}
fs=[load(f) for f in sys.argv[1:]]
def base(r):
    p=''
    for x in ('_p8','_p32'):
        if r.endswith(x): p=x; r=r[:-len(x)]
    for x in ('_d16','_d4112','_i32','_s16'):
        if r.endswith(x): r=r[:-len(x)]
    return r+p
print('list   row                         '+'   '.join(f'file{i+1}: rest  busy  busy-rest' for i in range(len(fs))))
for k in fs[0]:
    d,r=k; kb=(d,base(r)); s=f'{d[4:]:6s} {r:26s}'
    for f in fs:
        if k not in f or kb not in f: s+='        -      -      -   '; continue
        b,w=f[k]; b0,w0=f[kb]
        if kb==k: s+=f'  round {w:6.2f} {b:6.2f} {b-w:+6.2f}   '
        else: s+=f'  load  {w-w0:6.2f} {b-b0:6.2f} {(b-b0)-(w-w0):+6.2f}   '
    print(s)
