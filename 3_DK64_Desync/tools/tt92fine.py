# tt92fine.py <console> <model> [parts]: task_timing v92, the Q lines of the polled real task (one entry whenever the RSP
# had handed over more or the RDP had fetched more): the time at which the RDP had fetched, and the RSP handed over, each
# 1/parts of the list (default 16): console, model - console; and the same differences step by step
import sys, collections
def load(fn):
    Q={}
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='Q' and len(f)>5:
            t=p=c=0; cur=[]
            for e in f[5].split():
                a,b,d=(int(x,16) for x in e.split('.')); t+=a; p+=b; c+=d; cur.append((t,p,c))
            Q[(f[2],f[1])]=cur
    return Q
def cross(q,i,level):
    pt=(0,0,0)
    for e in q:
        if e[i]>=level:
            return pt[0]+(e[0]-pt[0])*(level-pt[i])/(e[i]-pt[i]) if e[i]>pt[i] else e[0]
        pt=e
    return None
c=load(sys.argv[1]); m=load(sys.argv[2]); parts=int(sys.argv[3]) if len(sys.argv)>3 else 16
for k in c:
    if k not in m: continue
    total=min(c[k][-1][2],m[k][-1][2])
    print(k[1],k[0],f'list {total} bytes')
    for i,lab in ((2,'fetched    '),(1,'handed over')):
        a=[cross(c[k],i,total*q/parts) for q in range(1,parts+1)]; b=[cross(m[k],i,total*q/parts) for q in range(1,parts+1)]
        print('  '+lab+' console (kiloticks): '+' '.join(f'{x/1000:6.0f}' for x in a))
        print('  '+lab+' model - console    : '+' '.join(f'{y-x:+6.0f}' for x,y in zip(a,b)))
        d=[(y-x) for x,y in zip(a,b)]
        print('  '+lab+' step by step       : '+' '.join(f'{v-w:+6.0f}' for v,w in zip(d,[0]+d[:-1])))
