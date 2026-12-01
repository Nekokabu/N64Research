import sys,re,pickle,collections,subprocess,numpy as np
sys.path.insert(0,'/home/claude/out/v46work'); import edge48
ev,cmds=pickle.load(open('/home/claude/out/v46work/v48tri.pkl','rb'))
def s14(v):
    v&=0x3fff; return v-0x4000 if v&0x2000 else v
def load(ref):
    out=subprocess.run(['python3','/home/claude/out/task_timing_v49/compare.py','/home/claude/out/final_v8/hw/task_timing_v49_ntsc_001.txt',ref,'-v'],capture_output=True,text=True).stdout
    D=[]
    for l in out.split('\n'):
        m=re.match(r'^\s+(bar_\w+)\s+(\d+)\s+(\d+)\s+(tri shade tex z), .*?([0-9a-f]{16})\s+(-?\d+) \|\s+(-?\d+) \(\s*([+-]?\d+)\)\s+(-?\d+) \|\s+(-?\d+)',l)
        if not m: continue
        t,off,cb,mb=m.group(1),int(m.group(3)),int(m.group(6)),int(m.group(7))
        code,w,s,c=cmds[t][off]; r=edge48.rows_of(w,s); vis=[x for x in r if x['valid']]
        yh,yl=s14(w[0])/4,s14(w[0]>>32)/4
        edge=sum(1 for x in vis if not (yh<=x['y']+0.5<yl) and x['lod']>=0)
        D.append(dict(t=t,off=off,cb=cb,mb=mb,n=len(vis),edge=edge,wrap=sum(1 for x in vis if x['lod']<0),px=sum(max(0,x['ex']-x['sx']+1) for x in vis),widest=max([x['ex']-x['sx']+1 for x in vis] or [0])))
    whole=[l for l in out.split('\n') if re.match(r'^\s+bar_\w+\s+[\d.]+ \| ',l)]
    return D,whole
if __name__=='__main__':
    D,whole=load(sys.argv[1]); print(' '.join(w.split('(')[-1].rstrip(')') for w in whole))
    D0=[d for d in D if d['wrap']==0]
    cls=lambda n: n if n<=6 else 8 if n<=8 else 12 if n<=12 else 20 if n<=20 else 99
    by=collections.defaultdict(list)
    for d in D0: by[cls(d['n'])].append(d)
    print('rows: count, console, model, model-console (sd), mean edge rows, mean px, widest')
    for k,v in sorted(by.items()): print('  <=%2d %4d  %7.1f %7.1f  %+6.1f (%5.1f)  edge %.2f px %6.1f widest %5.1f'%(k,len(v),np.mean([d['cb'] for d in v]),np.mean([d['mb'] for d in v]),np.mean([d['mb']-d['cb'] for d in v]),np.std([d['mb']-d['cb'] for d in v]),np.mean([d['edge'] for d in v]),np.mean([d['px'] for d in v]),np.mean([d['widest'] for d in v])))
    by=collections.defaultdict(list)
    for d in D0: by[(min(d['n'],3) if d['n']<3 else 3 if d['n']<=6 else 7, d['edge'])].append(d)
    print('by (rows class 1 / 2 / 3-6 / 7+, edge rows): '+'  '.join('%s: n%d %+.0f'%(k,len(v),np.mean([d['mb']-d['cb'] for d in v])) for k,v in sorted(by.items())))
    y=np.array([d['mb']-d['cb'] for d in D0],float); print('all: mean %+.1f rms %.1f; wrap triangles: %s'%(y.mean(),np.sqrt((y**2).mean()),[d['mb']-d['cb'] for d in D if d['wrap']]))
