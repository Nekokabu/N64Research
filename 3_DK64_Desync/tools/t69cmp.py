# t69cmp.py <console> <model>...: whole-list task time, RDP time and number of fills of the v69 rows, model - console in %
import sys, collections
def T(fn):
    d=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>10: d[(f[1],f[2])].append((int(f[5]),int(f[6]),int(f[10])))
    return {k:[sum(x[i] for x in v)/len(v) for i in range(3)] for k,v in d.items()}
c=T(sys.argv[1]); ms=[T(f) for f in sys.argv[2:]]
tot=[[0,0,0,0] for m in ms]
for k in sorted(c):
    if 'game' not in k[1]: continue
    s=f'{k[0][4:]+"|"+k[1][5:]:24s}{c[k][0]:8.0f}{c[k][1]:8.0f}{c[k][2]:7.0f} |'
    for i,m in enumerate(ms):
        a=[100*(m[k][j]/c[k][j]-1) if c[k][j] else 0 for j in range(3)]
        s+=f' {a[0]:+5.1f} {a[1]:+5.1f} {a[2]:+5.1f} |'
        if c[k][2]:
            b=(k[0],'game_tight_task' if 'task' in k[1] else 'game_tight')
            g=int('task' in k[1]); tot[i][g*2]+=a[1]-100*(m[b][1]/c[b][1]-1); tot[i][g*2+1]+=1
    print(s)
print('RDP time with fills, relative to the row without fills, mean: halted / beside the task')
for t in tot: print(f'  {t[0]/t[1]:+5.2f} / {t[2]/t[3]:+5.2f}')
