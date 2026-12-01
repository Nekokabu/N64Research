#!/usr/bin/env python3
"""v50cmp.py HW PASSRUN FAILRUN: G (console/ares) and F (far vs pass run, near vs fail run)"""
import sys
def load(p):
    g={};f={}
    for l in open(p,encoding='utf-8',errors='replace'):
        c=l.rstrip('\n').split('\t')
        if c[0]=='G' and len(c)>=10: g[(c[1],c[2],int(c[3]))]=float(c[9])
        if c[0]=='F' and len(c)>=9: f[(c[1],c[2],int(c[3]),c[4])]=float(c[8])
    return g,f
hg,hf=load(sys.argv[1]); pg,pf=load(sys.argv[2]); fg,ff=load(sys.argv[3])
print('G: console - ares (clk/primitive)')
cases=[];geos=[]
for k in hg:
    if k[0] not in cases: cases.append(k[0])
    if k[1] not in geos: geos.append(k[1])
for w in (16,64):
    print('w%d %-22s'%(w,'')+''.join('%18s'%c for c in cases))
    for g in geos: print('    %-22s'%g+''.join('  %8.1f %+7.1f'%(hg[(c,g,w)],hg[(c,g,w)]-pg[(c,g,w)]) for c in cases))
ws=[2,4,8,16,32,64]
for lay in ['320_other','640_other','320_same','640_same']:
    print('==',lay); seen=[]
    for k in hf:
        if k[0]!=lay or (k[1],k[3]) in seen: continue
        seen.append((k[1],k[3])); ar=pf if k[3]=='far' else ff
        print('%-19s %-4s'%(k[1],k[3])+''.join(' %6.1f %+5.1f'%(hf[(lay,k[1],w,k[3])],hf[(lay,k[1],w,k[3])]-ar[(lay,k[1],w,k[3])]) for w in ws))
