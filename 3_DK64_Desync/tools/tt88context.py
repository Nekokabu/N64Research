# tt88context.py <model result> <triangle log .gz>: task_timing v88: what the model charges the triangles of each mode and class in the row with
# every triangle against the rows with one cell alone, and the share of pixels passing the depth test in both
import gzip,collections
import sys
order=[]
for l in open(sys.argv[1],errors='replace'):
    f=l.rstrip('\n').split('\t')
    if f[0]=='T' and len(f)>7: order.append((f[2],f[1]))
segs=[];cur=[]
for l in gzip.open(sys.argv[2],'rt'):
    if l.startswith('CMD'): segs.append(cur); cur=[]
    else: cur.append({k:float(v) for k,v in (x.split('=') for x in l.split()[1:])})
feat={}
for key,sg in zip(order,segs):
    feat.setdefault(key,sg)
md=lambda t:'a' if t['ir'] and t['zu'] and t['zc'] else 'b' if t['ir'] and t['zc'] else 'c' if t['zu'] and t['zc'] else 'x'
kc=lambda t:0 if t['lines']<=2 else 1 if t['lines']<=4 else 2 if t['lines']<=8 else 3 if t['lines']<=16 else 4
cls=['2','4','8','16','big']
for n in ('bar_s1716','bar_h2414','bar_g2760','bar_g3395'):
    al=feat[('q_off_tri',n)]
    print(n)
    for mo in 'abc':
        s=' '+mo
        for k in range(5):
            cell=feat[('q_off_'+mo+cls[k],n)]; sub=[t for t in al if md(t)==mo and kc(t)==k]
            if not cell: s+=' | -'; continue
            assert len(sub)==len(cell)
            d=sum(t['cyc'] for t in sub)-sum(t['cyc'] for t in cell)
            zp_c=sum(t['zpass'] for t in cell)/max(1,sum(t['zpx'] for t in cell)); zp_a=sum(t['zpass'] for t in sub)/max(1,sum(t['zpx'] for t in sub))
            s+=f' | {cls[k]:>3s} n={len(cell):3d} all-cell {d:+8.0f} clk ({d/len(cell):+6.1f}/tri) zpass {zp_c:.2f}->{zp_a:.2f}'
        print(s)
