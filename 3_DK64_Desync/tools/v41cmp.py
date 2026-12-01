#!/usr/bin/env python3
"""v41cmp.py FILE...: RDP clocks lost per chunk pair (SP DMA read + write of one chunk) when the RSP feeds the list (fifo2k / 1k / 512 / 256 minus pad1k),\nand what is left of it, as a share of the list, after the losses of CPU-started transfers (rdp_timing v52: reads 3.5 + 1.11 per 8 B, writes 2.4 + 1.07)."""
import re,sys
def load(p):
    sz={};d={}
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='XI':
            m=re.search(r"list (\d+) B",f[2])
            if m: sz[f[1]]=int(m.group(1))
        if f[0]=='X' and len(f)>=5 and f[4].isdigit(): d[(f[1],f[2])]=int(f[4])
    return sz,d
def model(n): return (3.5+1.11*((n+8)//8)) + (2.4+1.07*((n+8)//8))
for p in sys.argv[1:]:
    sz,d=load(p)
    print(p.split('/')[-1]); print('%-18s %7s %9s | loss per chunk pair (clk): 2k 1k 512 256 | minus v52 back-to-back figure (%.0f/%.0f/%.0f/%.0f) as %% of the list: 2k 1k 512 256'%('list','KiB','pad1k',model(2048),model(1024),model(512),model(256)))
    for L in sz:
        b=d.get((L,'pad1k'))
        if not b: continue
        row='%-18s %7.1f %9d |'%(L,sz[L]/1024,b); r2=''
        for v,n in (('fifo2k',2048),('fifo1k',1024),('fifo512',512),('fifo256',256)):
            k=(L,v)
            row+=' %7.1f'%((d[k]-b)/(sz[L]/n)) if k in d else '      - '
            r2+=' %+6.2f'%(100*((d[k]-b)-model(n)*sz[L]/n)/b) if k in d else '     - '
        print(row+' |'+r2)
