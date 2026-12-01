import sys, statistics as st, math
def load(p):
    d={}
    for l in open(p,encoding='utf-8',errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='X' and len(f)>=6 and f[3]=='vi_off' and f[4].isdigit(): d[(f[1].replace('.bin','').replace('mgc_',''),f[2])]=int(f[4])
    return d
D='/home/claude/out/mgc/v46an/'
h46=load('/home/claude/out/final_v8/hw/v46_ntsc_001.txt'); h29=load('/home/claude/out/final_v8/hw/v29_ntsc_001.txt')
for T in sys.argv[1:]:
    a46=load(D+'a46_%s.txt'%T); a29=load(D+'a29_%s.txt'%T)
    ds=[]; c0=[]
    for (L,v) in h46:
        if v.startswith('chunk'):
            d=(h46[(L,v)]-h46[(L,'tri_none')])-(a46[(L,v)]-a46[(L,'tri_none')]); ds.append(d)
            if v=='chunk00': c0.append('%s %+dk'%(L[:7],d/1000))
    r=[h29[k]/a29[k] for k in sorted(h29) if k[1]=='full' and k in a29]
    print('%-22s v46 chunks: rms %6.0f mean %+6.0f | chunk00: %s | v29 full hw/ares: %s  mean %.3f sd %.3f'%(T,math.sqrt(st.mean(x*x for x in ds)),st.mean(ds),' '.join(c0),' '.join('%.3f'%x for x in r),st.mean(r),st.pstdev(r)))
