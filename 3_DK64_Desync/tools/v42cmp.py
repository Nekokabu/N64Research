#!/usr/bin/env python3
"""v42cmp.py HW RUN [RUN...]: RDP clocks lost per load operation (CPU cache line fills, write-backs, uncached writes, SP DMA)
beside a replayed list: console and each run, averaged over the lists (full variant), VI off and the title's VI mode."""
import sys
def load(p):
    d={}
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='X' and len(f)>=13 and f[4].isdigit(): d[(f[1],f[2],f[3],f[10].split('(')[0])]=(int(f[4]),int(f[12]) if f[12].isdigit() else 0)
    return d
hw=load(sys.argv[1]); runs=[(p.split('/')[-1].replace('.txt','').replace('v42_',''),load(p)) for p in sys.argv[2:]]
conds=[]
for k in hw:
    if k[3] not in conds: conds.append(k[3])
for var in ('full','fifo1k'):
  for mode in ('vi_off','game'):
    print('== %s %s: clocks lost per operation, console | %s   (lists; operations per list on the console)'%(var,mode,' | '.join(t for t,_ in runs)))
    for c in conds:
        if c=='none': continue
        h=[];a=[[] for _ in runs];n=0;ops=[]
        for k in hw:
            if k[1]!=var or k[2]!=mode or k[3]!=c: continue
            b=(k[0],var,mode,'none')
            if b not in hw or not hw[k][1]: continue
            ok=all(k in r and b in r and r[k][1] for _,r in runs)
            if not ok: continue
            h.append((hw[k][0]-hw[b][0])/hw[k][1]); ops.append(hw[k][1]); n+=1
            for i,(_,r) in enumerate(runs): a[i].append((r[k][0]-r[b][0])/r[k][1])
        if n: print('   %-22s %7.2f | %s   (%d; %d)'%(c,sum(h)/n,' | '.join('%7.2f'%(sum(x)/n) for x in a),n,sum(ops)/n))
