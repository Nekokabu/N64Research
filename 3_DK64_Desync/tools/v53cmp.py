#!/usr/bin/env python3
"""v53cmp.py HW RUN [RUN...]: rdp_timing v53 (placement in RDRAM), console and each run.
P: clocks more than the list read from 0x700000. F: the RSP feed minus P at the same place, per 1 KiB chunk.
Q: RDP clocks lost per CPU-started transfer. V: clocks more than with the VI showing the ROM's own buffer."""
import sys
def load(p):
    d={}; ch={}
    for l in open(p,encoding='utf-8',errors='replace'):
        c=l.rstrip('\n').split('\t')
        if c[0]=='P' and len(c)>=6 and c[4].isdigit(): d[(c[1],'P',c[2])]=int(c[4])
        if c[0]=='F' and len(c)>=7 and c[5].isdigit(): d[(c[1],'F',c[2],'paced' if c[4]!='0' else 'b2b')]=int(c[5])
        if c[0]=='Q' and len(c)>=8 and c[5].isdigit(): d[(c[1],'Q',c[2],c[3])]=(int(c[5]),int(c[6]))
        if c[0]=='V' and len(c)>=7 and c[4].isdigit(): d[(c[1],'V',c[2])]=int(c[4])
    return d
hw=load(sys.argv[1]); runs=[(p.split('/')[-1].replace('.txt','').replace('v53_',''),load(p)) for p in sys.argv[2:]]
allr=[('console',hw)]+runs
lists=[]
for k in hw:
    if k[0] not in lists: lists.append(k[0])
far='far(0x700000)'; places=['color_mib','depth_mib','other_mib']
print('P: clocks more than the list at 0x700000 (VI off)        '+' | '.join(t for t,_ in allr))
for L in lists:
    for pl in places:
        print('  %-18s %-10s '%(L.replace('.bin',''),pl)+' | '.join('%+8d'%(r[(L,'P',pl)]-r[(L,'P',far)]) if (L,'P',pl) in r else '     -  ' for _,r in allr))
print('F: RSP feed minus P at the same place, clocks per 1 KiB chunk (back to back / paced); chunks from the pace the ROM chose')
import re
pace={}
for l in open(sys.argv[1],encoding='utf-8',errors='replace'):
    c=l.rstrip('\n').split('\t')
    if c[0]=='F' and len(c)>=7 and c[4]!='0' and c[4].isdigit(): pace[c[1]]=int(c[4])
for L in lists:
    ch=round(hw[(L,'P',far)]*0.6/(pace[L]*4+452)) if L in pace else 0
    for pl in places:
        row='  %-18s %-10s (%d chunks) '%(L.replace('.bin',''),pl,ch)
        for _,r in allr:
            if (L,'F',pl,'b2b') in r and ch: row+='%6.1f /%6.1f | '%((r[(L,'F',pl,'b2b')]-r[(L,'P',pl)])/ch,(r[(L,'F',pl,'paced')]-r[(L,'P',pl)])/ch)
        print(row)
print('Q: RDP clocks lost per CPU-started SP DMA (buffer at 0x7D0000 / in the colour buffer megabyte)')
for L in lists:
    for q in ('rd1024','wr1024','rd168_wr344_gap400'):
        row='  %-18s %-20s'%(L.replace('.bin',''),q)
        for _,r in allr:
            b=r[(L,'P',far)]; a=r.get((L,'Q',q,far)); c=r.get((L,'Q',q,'color_mib'))
            row+='%6.1f /%6.1f | '%((a[0]-b)/a[1],(c[0]-b)/c[1]) if a and c else '   -   | '
        print(row)
print('V: VI on: the list over VI off, then clocks more than with the VI showing the ROM buffer: megabyte of the list / colour / depth / another')
for L in lists:
    row='  %-18s'%L.replace('.bin','')
    for _,r in allr:
        b=r[(L,'V','console_buffer')]
        row+=' x%.4f %+7d %+7d %+7d %+7d |'%(b/r[(L,'P',far)],r[(L,'V',far)]-b,r[(L,'V','color_mib')]-b,r[(L,'V','depth_mib')]-b,r[(L,'V','other_mib')]-b)
    print(row)
