#!/usr/bin/env python3
"""cmp.py HWFILE VARIANT[,VARIANT] run1.txt run2.txt ... : console / ares for the replayed lists (X lines, vi_off)"""
import sys
def loadX(p):
    d={}
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='X' and len(f)>=6:
            try: d[(f[1].replace('.bin',''),f[2],f[3])]=int(f[4])
            except ValueError: pass
    return d
hw=loadX(sys.argv[1]); vs=sys.argv[2].split(','); runs=[(p.split('/')[-1].replace('.txt',''),loadX(p)) for p in sys.argv[3:]]
lists=[]; 
for k in hw:
    if k[0] not in lists: lists.append(k[0])
print('%-14s %-16s %9s '%('list','variant','console')+' '.join('%14s'%t for t,_ in runs))
for L in lists:
    for v in vs:
        k=(L,v,'vi_off')
        if k not in hw: continue
        print('%-14s %-16s %9d '%(L,v,hw[k])+' '.join(('%8d %+5.1f%%'%(r[k],100*(r[k]/hw[k]-1))) if k in r else '%14s'%'-' for _,r in runs))
