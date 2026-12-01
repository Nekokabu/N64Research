# tt96sum.py <console> <model>: task_timing v96 in short: console - model by VI state, drawing / no drawing and load,
# averaged over the two lists and the two pause ranges (and the range of the four values): rest and wait in ticks of
# Count, the RDP's loss in clocks a transfer. Uses tt96cpu.py's numbers.
import sys, subprocess, os, collections
out=subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)),'tt96cpu.py'), sys.argv[1], sys.argv[2]], capture_output=True, text=True).stdout
A=collections.defaultdict(list)
for l in out.splitlines():
    p=l.split()
    if len(p)<12 or p[2]!='load': continue
    r=p[1]; c=[float(x) for x in p[3:7]]; m=[float(x) for x in p[8:12]]
    ld=r.rsplit('_',1)[1]; st=r.rsplit('_',2)[0] if 'task' not in r else 'q_task'
    A[(st,ld)].append((c[0]-m[0],c[2]-m[2],c[3]-m[3],c[2],c[3]))
print('state           load    rest c-m        wait c-m (range)        wait c    rdp c-m (range)         rdp c')
for (st,ld),v in A.items():
    f=lambda i: sum(x[i] for x in v)/len(v)
    r=lambda i: f'{min(x[i] for x in v):+5.2f}..{max(x[i] for x in v):+5.2f}'
    print(f'{st:15s} {ld:6s} {f(0):+6.2f}    {f(1):+6.2f} ({r(1)})   {f(3):6.2f}   {f(2):+6.2f} ({r(2)})  {f(4):6.2f}')
