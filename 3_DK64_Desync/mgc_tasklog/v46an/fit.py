import sys, numpy as np
sys.path.insert(0,'.')
import chunks
def load(p):
    d={}
    for l in open(p,encoding='utf-8',errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='X' and len(f)>=6 and f[4].isdigit(): d[(f[1],f[2])]=int(f[4])
    return d
hw=load('/home/claude/out/final_v8/hw/v46_ntsc_001.txt'); ar=load(sys.argv[1] if len(sys.argv)>1 else '/home/claude/out/rdp_timing_v46/ares_reference.txt')
rows=[]
for L in ['mgc_p4_3794.bin','mgc_p4_4055.bin','mgc_p4_4316.bin','mgc_p4_4772.bin','mgc_p1_0152.bin','mgc_p5_5075.bin','mgc_p2_1802.bin']:
    tris,size=chunks.parse('/home/claude/out/rdp_timing_v46/filesystem/'+L)
    for ch in range(12):
        t=tris[ch*size:(ch+1)*size]
        if not t: continue
        h=hw[(L,'chunk%02d'%ch)]-hw[(L,'tri_none')]; a=ar[(L,'chunk%02d'%ch)]-ar[(L,'tri_none')]
        f=lambda k: sum(x[k] for x in t)
        blend=[x for x in t if x['imrd']]
        rows.append(dict(L=L[4:11],ch=ch,h=h,a=a,d=h-a,tris=len(t),spans=f('spans'),px=f('px'),cl=f('cl'),cr=f('cr'),ncl=f('ncl'),ncr=f('ncr'),rows_x=f('rows_x'),extra=f('allrows')-f('spans'),bl_sp=sum(x['spans'] for x in blend),bl_px=sum(x['px'] for x in blend),z=sum(1 for x in t if x['z'])))
if '-p' in sys.argv:
    for r in rows: print(r)
sel=[r for r in rows if r['L'].startswith('p4') or r['L'].startswith('p1')]
for cols in (['tris','spans','px'],['tris','spans','px','cl','cr'],['tris','spans','px','cl','cr','ncl','ncr'],['tris','spans','px','ncl','ncr','rows_x'],['tris','spans','px','cl','cr','ncl','ncr','rows_x','extra']):
    A=np.array([[r[c] for c in cols] for r in sel],float); y=np.array([r['d'] for r in sel],float)
    co,res,_,_=np.linalg.lstsq(A,y,rcond=None); pred=A@co
    print(cols,' coef',' '.join('%.3f'%c for c in co),' rms %.0f (raw rms %.0f) max %.0f'%(np.sqrt(np.mean((y-pred)**2)),np.sqrt(np.mean(y**2)),np.abs(y-pred).max()))
print('chunk00 rows:')
for r in rows:
    if r['ch']==0: print('  ',r)
