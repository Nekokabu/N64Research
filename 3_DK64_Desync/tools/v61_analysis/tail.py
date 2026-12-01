import struct,sys,glob,os
ln=[1]*64
for c,l in zip(range(8,16),(4,6,12,14,12,14,20,22)): ln[c]=l
ln[0x24]=ln[0x25]=2
def layout(path):
    d=open(path,'rb').read()
    lb,prefix=struct.unpack('>I',d[8:12])[0],struct.unpack('>I',d[56:60])[0]
    total=prefix*8+lb; src=d[64:64+total]
    out=[]; i=0; sync=None
    while i<total:
        c=src[i]&0x3F; n=ln[c]*8
        used=len(out)*8%1024
        if used+n>1024: out+= [0]*((1024-used)//8)
        if c==0x29: sync=len(out)*8
        out+=[struct.unpack('>Q',src[i+k:i+k+8])[0] for k in range(0,n,8)]
        i+=n
    used=len(out)*8%1024
    if used: out+=[0]*((1024-used)//8)
    return out,sync
L={}
for p in sorted(glob.glob((os.environ.get('LISTS') or 'rdp_timing_v61/filesystem') + '/*.bin')):
    n=os.path.basename(p)[:-4]; w,s=layout(p); L[n]=(w,s)
if len(sys.argv)==1:
    for n,(w,s) in L.items(): print('%-12s len %7d  Sync_Full at +%7d  words after it %3d'%(n,len(w)*8,s,(len(w)*8-s)//8-1))
else:
    old,new=sys.argv[1],sys.argv[2]
    wo,so=L[old]; wn,sn=L[new]
    print('%s -> %s: old Sync_Full at +%d, old end +%d; new len %d'%(old,new,so,len(wo)*8,len(wn)*8))
    names={0x24:'TexRect',0x25:'TexRectFlip',0x26:'Sync_Load',0x27:'Sync_Pipe',0x28:'Sync_Tile',0x29:'Sync_Full',0x2D:'Set_Scissor',0x2F:'Set_Other_Modes',0x30:'Load_TLUT',0x32:'Set_Tile_Size',0x33:'Load_Block',0x34:'Load_Tile',0x35:'Set_Tile',0x36:'Fill_Rect',0x37:'Set_Fill_Color',0x3C:'Set_Combine',0x3D:'Set_Texture_Image',0x3E:'Set_Mask_Image',0x3F:'Set_Color_Image'}
    for i in range(so//8+1,len(wo)):
        if i<len(wn):
            w=wn[i]; c=(w>>56)&0x3F
            print('  +%6d %016X  as a command: %s'%(i*8,w,names.get(c,'tri%02X'%c if 8<=c<16 else 'no-op' if c<8 or 0x10<=c<0x24 else 'set%02X'%c)))
        else: print('  +%6d beyond the new list'%(i*8)); break
