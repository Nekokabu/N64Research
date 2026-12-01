#!/usr/bin/env python3
"""v52cmp.py HW RUN [RUN...]: R (cycles), S0 (DMA ticks, RDP idle), S (RDP clocks lost per transfer; DMA busy ticks)"""
import sys
def load(p):
    R={};S0={};S={}
    for l in open(p,encoding='utf-8',errors='replace'):
        c=l.rstrip('\n').split('\t')
        if c[0]=='R' and len(c)>=7: R[c[1]]=(int(c[2]),float(c[6]))
        if c[0]=='S0' and len(c)>=8: S0[c[1]]=(float(c[6]),float(c[7]))
        if c[0]=='S' and len(c)>=10 and c[6].isdigit(): S[(c[1].replace('.bin','').replace('mgc_','').replace('dk64_','dk_'),c[2])]=(int(c[6]),int(c[7]),float(c[8]),float(c[9]))
    return R,S0,S
hw=load(sys.argv[1]); runs=[(p.split('/')[-1].replace('.txt','').replace('v52_',''),load(p)) for p in sys.argv[2:]]
if '-r' in sys.argv or True:
    d=[abs(hw[0][k][1]-runs[0][1][0][k][1]) for k in hw[0] if k in runs[0][1][0]]
    print('R: %d tests, largest |console - ares| = %.3f cycles per iteration'%(len(d),max(d)))
print('S0 busy ticks per transfer (RDP idle): console |'+' | '.join(t for t,_ in runs))
for k,v in hw[1].items(): print('  %-20s %7.2f |'%(k,v[0])+' | '.join('%7.2f'%r[1][k][0] if k in r[1] else '   -' for _,r in runs))
lists=[]
for k in hw[2]:
    if k[0] not in lists: lists.append(k[0])
print('S: RDP clocks lost per transfer: console'+''.join(' / '+t for t,_ in runs)+'   [busy ticks console'+''.join(' / '+t for t,_ in runs)+']')
print('%-20s'%''+''.join('%-36s'%L for L in lists))
for c in hw[1]:
    row='%-20s'%c
    for L in lists:
        k=(L,c);b=(L,'none')
        if k not in hw[2]: row+='%-36s'%'-'; continue
        h=hw[2]
        row+='%6.1f'%((h[k][0]-h[b][0])/h[k][1])+''.join(' /%6.1f'%((r[2][k][0]-r[2][b][0])/r[2][k][1]) if k in r[2] and r[2][k][1] else ' /   - ' for _,r in runs)
        row+=' [%5.1f'%h[k][2]+''.join(' /%5.1f'%r[2][k][2] if k in r[2] else ' / -' for _,r in runs)+']  '
    print(row)
