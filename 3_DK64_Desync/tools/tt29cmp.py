import sys, collections
VI=781250.0
def load(p):
    d=collections.OrderedDict()
    for l in open(p,errors='replace'):
        f=l.rstrip('\n').split('\t')
        if f[0]=='T' and f[4]=='2': d.setdefault(f[1],collections.OrderedDict())[f[2].replace('game_own+ai_l44','') or 'poll']=(int(f[5])/VI,int(f[6])/VI,int(f[10]))
    return d
h=load(sys.argv[1]); a=load(sys.argv[2])
ks=list(next(iter(h.values())).keys())
print('ares - console, RSP done [%]:  '+'  '.join(k.replace('_spin_','s:')[:8].rjust(8) for k in ks))
for n in h:
    print('%-10s                    '%n+'  '.join('%+8.2f'%(100*(a[n][k][0]-h[n][k][0])/h[n][k][0]) for k in ks))
print('row minus spin_none [% of the task], console / ares')
for n in h:
    print('%-10s '%n+'  '.join('%s %+.2f/%+.2f'%(k.replace('_spin_','s:')[:6],100*(h[n][k][0]-h[n]['_spin_none'][0])/h[n]['_spin_none'][0],100*(a[n][k][0]-a[n]['_spin_none'][0])/a[n]['_spin_none'][0]) for k in ks if k!='_spin_none'))
print('rounds console / ares: '+'  '.join('%s %d/%d'%(k[6:],h['bar_s1716'][k][2],a['bar_s1716'][k][2]) for k in ks if 'spin' in k))
