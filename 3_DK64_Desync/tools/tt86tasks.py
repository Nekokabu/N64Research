# tt86tasks.py <console> <model>: task_timing v86: RSP time (t_sp) and time to the DP interrupt (t_dp) of every task, the
# three ways of running it, console and model (ticks; model - console in %)
import sys, collections
def load(fn):
    T=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append((int(f[5]),int(f[6])))
    return {k:(sum(x[0] for x in v)/len(v), sum(x[1] for x in v)/len(v)) for k,v in T.items()}
c,m=load(sys.argv[1]),load(sys.argv[2])
names=[]; rows=[]
for k in c:
    if k[1] not in names: names.append(k[1])
    if k[0] not in rows: rows.append(k[0])
p=lambda a,b: f'{100*(b/a-1):+5.1f}%'
for r in rows:
    print(r)
    for n in names:
        if (r,n) not in m: continue
        cs,cd=c[(r,n)]; ms,md=m[(r,n)]
        print(f'  {n[4:]:6s} t_sp {cs:8.0f} {ms:8.0f} {p(cs,ms)}   t_dp {cd:8.0f} {md:8.0f} {p(cd,md)}')
for pre in ('q_off','q_game'):
    print(pre,'RSP beside the running RDP (1 MiB FIFO) less the RSP alone, ticks: console model')
    for n in names:
        print(f'  {n[4:]:6s} {c[(pre+"_bigfifo",n)][0]-c[(pre+"_frozen",n)][0]:7.0f} {m[(pre+"_bigfifo",n)][0]-m[(pre+"_frozen",n)][0]:7.0f}   RDP beside the RSP less the RDP alone: {c[(pre+"_bigfifo",n)][1]-c[(pre+"_frozen",n)][1]:7.0f} {m[(pre+"_bigfifo",n)][1]-m[(pre+"_frozen",n)][1]:7.0f}')
