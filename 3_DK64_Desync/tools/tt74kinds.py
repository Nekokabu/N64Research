# tt74kinds.py <result>...: task_timing v74: RDP clocks lost per CPU data fill beside one kind of drawing.
# row X (X = big, small, rect; the kind left in the list) and nodraw: dt = t_dp(X_d16) - t_dp(X), N = rounds of X_d16 (L line).
# beside the kind = (dt_X - dt_nodraw) / (N_X - N_nodraw) x 4/3; "whole" and "nodraw" = dt / N x 4/3. One column per file.
import sys, collections
def load(fn):
    T=collections.defaultdict(list); L=collections.defaultdict(list)
    for l in open(fn,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and len(f)>7: T[(f[2],f[1])].append(int(f[6]))
        if f[0]=='L' and len(f)>6: L[(f[2],f[1])].append(int(f[6]))
    return {k:(sum(v)/len(v), sum(L[k])/max(1,len(L[k]))) for k,v in T.items()}
fs=[load(f) for f in sys.argv[1:]]
names=[]
for k in fs[0]:
    if k[1] not in names: names.append(k[1])
print("list       kind      "+"   ".join(f"file{i+1}: clocks/fill (share of the time of the list)" for i in range(len(fs))))
for n in names:
    for kind in ('whole','nodraw','big','small','rect'):
        s=f'{n[4:]:10s} {kind:8s}'
        for f in fs:
            def d(x):
                r='q_game'+('' if x=='whole' else '_'+x); return f[(r+'_d16',n)][0]-f[(r,n)][0], f[(r+'_d16',n)][1], f[(r,n)][0]
            dt,N,t=d(kind); tw=d('whole')[2]; dn,Nn,tn=d('nodraw')
            v=dt/N*4/3 if kind in ('whole','nodraw') else (dt-dn)/(N-Nn)*4/3
            sh=100*(t if kind in ('whole','nodraw') else t-tn)/tw
            s+=f'   {v:6.2f} ({sh:4.0f}%)'
        print(s)
