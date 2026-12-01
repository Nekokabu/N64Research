import sys
def load(p):
    f={}
    for l in open(p,encoding='utf-8',errors='replace'):
        c=l.rstrip('\n').split('\t')
        if c[0]=='F' and len(c)>=9: f[(c[1],c[2],int(c[3]),c[4])]=float(c[8])
    return f
hw=load('/home/claude/out/final_v8/hw/v50_ntsc_001.txt'); ar=load(sys.argv[1])
def mix(fbw,w):
    rnd=(0x1234567+w)&0xffffffff; cov=[[False]*fbw for _ in range(240)]; n=[0,0,0]; phi=0.0; anyf=0
    for t in range(512):
        rnd=(rnd*1664525+1013904223)&0xffffffff
        x0=(rnd>>8)%(fbw-w-1); y0=(rnd>>20)%(240-8)
        for y in range(y0,y0+8):
            row=cov[y]; c=sum(row[x0:x0+w])
            n[0 if c==0 else 2 if c==w else 1]+=1; phi+=c/w
            for x in range(x0,x0+w): row[x]=True
    return n[2]/4096, phi/4096
ws=[2,4,8,16,32,64]
print('console far - prediction; H1: partial span = pass; H2: linear in the failed pixels (pass = ares table, fail = console near)')
for lay in ['320_other','640_other','320_same','640_same']:
    fbw=int(lay[:3]); M={w:mix(fbw,w) for w in ws}
    for case in ['mgc_zcmp_zupd_imrd','mgc_zcmp_zupd','dk_zcmp_zupd_imrd','bar_zcmp_zupd_imrd']:
        o1=[];o2=[]
        for w in ws:
            pf,phi=M[w]; far=hw[(lay,case,w,'far')]; near=hw[(lay,case,w,'near')]; p=ar[(lay,case,w,'far')]
            o1.append('%+6.1f'%(far-(p*(1-pf)+near*pf))); o2.append('%+6.1f'%(far-(p*(1-phi)+near*phi)))
        print('%-9s %-19s H1 %s | H2 %s'%(lay,case,' '.join(o1),' '.join(o2)))
print('failed pixel fraction', {int(l[:3]):[round(mix(int(l[:3]),w)[1],2) for w in ws] for l in ['320','640']})
