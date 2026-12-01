import sys, statistics as st, collections
S='/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad/'
N=int(sys.argv[3]) if len(sys.argv)>3 else 32; B=10; OFF=30
def loadP(fn):
    P={}
    for l in open(fn, errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='P' and len(f)>5:
            t=c=0; rows=[]
            for tok in f[5].split():
                a,b=(int(x,16) for x in tok.split('.')); t+=a; c+=b
                if b: rows.append((t,c+OFF))
            P.setdefault((f[1], f[2].replace('+bigfifo+frozen','')),[]).append(rows)
    return P
def loadR(fn):
    runs=[]; cur=None; last=1<<30
    for l in open(fn, errors='replace'):
        if not l.startswith('RANGE'): continue
        f=l.split(); a=int(f[1],16); e=int(f[2],16)
        if not (0x500000 <= a < 0x600000): last=1<<30; cur=None; continue
        if cur is None or a < last - 0x1000: cur=[]; runs.append(cur)
        last=a; kv=dict(x.split('=') for x in f[4:])
        cur.append(dict(s=(a-0x500000)//8, e=(e-0x500000)//8, code=int(f[3],16), work=int(kv['work'])/4.0, sp=int(kv['sp']), px=int(kv['px']), cyc=int(kv['cyc']), ir=int(kv['ir']), zc=int(kv['zc']), zu=int(kv['zu'])))
    return runs
names=['bar_g3395','bar_g2760','bar_f120']
d=sys.argv[1]; row=sys.argv[2]
P=loadP('/home/claude/out/final_v8/hw/task_timing_v56_ntsc_001.txt'); cmds=loadR(S+'range56.err')[names.index(d)*2]
def starts(rows):
    # time at which the pointer first exceeds each level
    out={}; 
    for t,c in rows:
        out[c]=t
    levels=sorted(out)
    return rows
def analyse(rows):
    # a command of 10 words and more starts at the first event with F > its start + 32 (the pointer is at most 32 words past the end of the command in work)
    res=[]; i=0
    for j,c in enumerate(cmds):
        if c['e']-c['s']<10: continue
        while i<len(rows) and rows[i][1]<=c['s']+N: i+=1
        res.append((j, rows[i][0] if i<len(rows) else None, True))
    return res
out=[]
for rows in P[(d,row)]:
    r=analyse(rows); dd={}
    for (j,t,ok),(j2,t2,ok2) in zip(r,r[1:]):
        if t is None or t2 is None: continue
        dd[j]=(t2-t, j2)
    out.append(dd)
common=[j for j in out[0] if all(j in o and o[j][1]==out[0][j][1] for o in out)]
tab=[]
for j in common:
    j2=out[0][j][1]; con=st.mean(o[j][0] for o in out); mod=sum(c['work'] for c in cmds[j:j2])
    tab.append((j, j2-j, con, mod, cmds[j]))
tot_c=sum(x[2] for x in tab); tot_m=sum(x[3] for x in tab)
print(d,row,'commands',len(cmds),'observable groups',len(tab),'console ticks %.0f model work %.0f (%+.1f%%)'%(tot_c,tot_m,100*(tot_m/tot_c-1)), ' run-to-run rms %.0f' % (st.mean((out[0][j][0]-out[-1][j][0])**2 for j in common)**0.5 if len(out)>1 else 0))
import pickle; pickle.dump(tab, open(S+f'tab56_{d}_{row}.pkl','wb'))
# single triangles: group of exactly one command which is a triangle
tri=[x for x in tab if x[1]==1 and 8<=x[4]['code']<16]
print('  single triangles', len(tri))
def show(label, sel):
    if not sel: return
    c=sum(x[2] for x in sel); m=sum(x[3] for x in sel)
    print(f'    {label:34s} n {len(sel):4d}  console {c/len(sel):8.0f}  model {m/len(sel):8.0f}  {100*(m/c-1):+6.1f}%   median ratio {st.median(x[3]/x[2] for x in sel if x[2]>0):.3f}')
for lo,hi in ((0,0),(1,2),(3,4),(5,8),(9,16),(17,32),(33,64),(65,999)):
    show(f'spans {lo}..{hi}', [x for x in tri if lo<=x[4]["sp"]<=hi])
for lo,hi in ((0,0),(1,8),(9,32),(33,128),(129,512),(513,2048),(2049,10**9)):
    show(f'pixels {lo}..{hi}', [x for x in tri if lo<=x[4]["px"]<=hi])
oth=[x for x in tab if not (x[1]==1 and 8<=x[4]['code']<16)]
show('groups that are not one triangle', oth)
