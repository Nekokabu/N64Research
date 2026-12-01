import struct, sys, collections
TRI={0x08:4,0x09:6,0x0a:12,0x0b:14,0x0c:12,0x0d:14,0x0e:20,0x0f:22}
def parse(path):
    d=open(path,'rb').read()
    assert d[:4]==b'RDPL'
    h=struct.unpack('>15I',d[4:64]); lsize=h[1]; npre=h[13]
    off=64; words=[struct.unpack('>Q',d[off+i*8:off+i*8+8])[0] for i in range(npre+lsize//8)]
    return words, npre
def hist(path):
    w,npre=parse(path); i=0; om=0; comb=0; H=collections.Counter(); ops=collections.Counter(); tex=collections.Counter(); timg=None; tile={}
    while i<len(w):
        op=w[i]; c=(op>>56)&0x3f; n=TRI.get(c, 2 if c in(0x24,0x25) else 1)
        if c==0x2f: om=op
        elif c==0x3c: comb=op
        elif c in TRI: H[(om,'tri%02x'%c)]+=1
        elif c in (0x24,0x25): H[(om,'texrect')]+=1
        elif c==0x36: H[(om,'fillrect')]+=1
        elif c==0x3d: timg=((op>>53)&7,(op>>51)&3)
        elif c in (0x33,0x34,0x30): tex[(c,timg)]+=1
        ops[c]+=1
        i+=n
    return H,ops,tex
def desc(om):
    cyc=(om>>52)&3; b=lambda n:(om>>n)&1
    return 'cyc%d%s%s%s%s%s%s%s%s zmode%d cvgdst%d%s%s%s%s%s%s%s' % (cyc, ' persp' if b(51) else '', ' detail' if b(50) else '', ' sharp' if b(49) else '', ' lod' if b(48) else '', ' tlut' if b(47) else '',
        ' samp%d'%((om>>44)&3), ' midtex' if b(45) and 0 else '', ' bilerp%d%d'%(b(43),b(42)), (om>>10)&3, (om>>8)&3,
        ' colcvg' if b(7) else '', ' imrd' if b(6) else '', ' zupd' if b(5) else '', ' zcmp' if b(4) else '', ' aa' if b(3) else '', ' zprim' if b(2) else '', ' acmp' if b(0) else '') + ' atomic%d'%b(55) + ' force%d'%b(14) + ' cvgxa%d'%b(12)
if __name__=='__main__':
    for p in sys.argv[1:]:
        H,ops,tex=hist(p); print('==',p.split('/')[-1], 'tris', sum(v for (o,k),v in H.items() if k.startswith('tri')), 'loads', dict(tex))
        agg=collections.Counter()
        for (om,k),v in H.items(): agg[(desc(om), 'tri' if k.startswith('tri') else k)]+=v
        for (dsc,k),v in sorted(agg.items(), key=lambda x:-x[1])[:12]: print('   %5d %-8s %s'%(v,k,dsc))
