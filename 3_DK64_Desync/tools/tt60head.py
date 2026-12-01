import sys, collections
sys.path.insert(0,'/tmp/claude-0/-home-claude/766f644c-4b77-531b-8d0d-9e22ad937d77/scratchpad')
import cls56, kind60 as k
from kind60 import names, ROWS, BASE, R, c, m
def starts(fn, N):
    cls56.N=N; P=cls56.loadP(fn); out={}
    for i,d in enumerate(names):
        cm=R[i*2]; tri=[q for q in cm if q['e']-q['s']>=10]; first=tri[0]; last=tri[-1]
        for r in ROWS:
            res=[]
            for rows in P[(d,r)]:
                tf=next(t for t,w in rows if w>first['s']+N); tl=next((t for t,w in rows if w>last['s']+N), rows[-1][0])
                res.append((tf,tl))
            out[(d,r)]=(sum(x[0] for x in res)/len(res), sum(x[1] for x in res)/len(res))
    return out
C=starts(sys.argv[1],32); M=starts(sys.argv[2],0)
print('head = start to the first triangle (the clears), middle = first to last triangle, tail = after the last triangle starts; ratio to the row without fills, console / model')
for d in names:
    for r in ROWS:
        b=BASE[r]
        def parts(X,T,row): h,l=X[(d,row)]; return h, l-h, T[(d,row)][0]-l
        cp=parts(C,c,r); cb=parts(C,c,b); mp=parts(M,m,r); mb=parts(M,m,b)
        print(f'{d:10s} {r:16s} head c {cp[0]:6.0f} m {mp[0]:6.0f}  {cp[0]/cb[0]:.3f} {mp[0]/mb[0]:.3f} | middle {cp[1]/cb[1]:.3f} {mp[1]/mb[1]:.3f} | tail c {cp[2]:6.0f} m {mp[2]:6.0f}  {cp[2]/cb[2]:.3f} {mp[2]/mb[2]:.3f}')
