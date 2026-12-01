#!/usr/bin/env python3
"""clkratio.py FILE...: DPC_CLOCK of a list over the CPU count it took (S lines of rdp_timing v52; 1.0006 on the console)."""
import sys
def load(p):
    S={}
    for l in open(p,encoding='utf-8',errors='replace'):
        c=l.rstrip('\n').split('\t')
        if c[0]=='S' and len(c)>=10 and c[6].isdigit(): S[(c[1],c[2])]=(int(c[6]),int(c[7]),float(c[8]),float(c[9]))
    return S
for p in sys.argv[1:]:
    S=load(p); r=[]
    for k,(clk,n,busy,per) in S.items():
        if n>=40: r.append((clk/(n*per*4/3),k,n))
    r.sort()
    v=[x[0] for x in r]
    print('%-40s n=%d  DPC_CLOCK / (transfers x ticks x 4/3): mean %.4f  min %.4f  max %.4f'%(p.split('/')[-1],len(v),sum(v)/len(v),v[0],v[-1]))
