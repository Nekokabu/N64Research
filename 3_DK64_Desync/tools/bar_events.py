import sys, statistics as st
sys.path.insert(0,'bar_tasklog')
import decode_tasklog as D
VI=D.VI_TICKS
def analyse(path, nframes=200):
    s,c,ent=D.load(path)
    # walk events; state: gfx on RSP (between GO gfx and SP gfx event), waiting-for-frame
    out={'aud_idle':[], 'aud_busy':[], 'aud2load':[], 'load2go':[], 'yreq2y':[], 'vi2yreq':[], 'aud_resume':[], 'spdone2dp':[]}
    gfx=False; lastvi=None; frames=0; lastaud=None; lastload=None; yreq=None; gfxdone=None; busy_at_vi=False; rdp=False; rdp_at_vi=False
    for t,k,p in ent:
        if frames>nframes: break
        if k==1:
            if not (p&1) and p>>8==1: frames+=1
            lastload=t
            if lastaud is not None and t-lastaud<0.05*VI: out['aud2load'].append((t-lastaud))
        elif k==2:
            if lastload is not None: out['load2go'].append(t-lastload)
            gfx=True; rdp=True
        elif k==4:
            yreq=t
            if lastvi is not None: out['vi2yreq'].append(t-lastvi)
        elif k==3:
            ev=p>>8; ex=p&0xff
            if ev==7: lastvi=t; busy_at_vi=gfx; rdp_at_vi=rdp
            elif ev==9: 
                rdp=False
                if gfxdone is not None: out['spdone2dp'].append(t-gfxdone)
            elif ev==4:
                typ=(ex>>5)&3
                if typ==2:
                    lastaud=t
                    if lastvi is not None and t-lastvi<0.5*VI:
                        key='aud_busy' if busy_at_vi else ('aud_rdp' if rdp_at_vi else 'aud_idle')
                        out.setdefault(key,[]).append(t-lastvi)
                else:
                    gfx=False
                    if ex&0x08 and yreq is not None: out['yreq2y'].append(t-yreq)
                    if ex&0x10 and not ex&0x08: gfxdone=t
    return out
def show(name,a,b):
    print(name)
    for k in sorted(set(a)|set(b)):
        x=a.get(k,[]);y=b.get(k,[])
        f=lambda v: ('n %4d mean %8.0f med %8.0f p10 %8.0f p90 %8.0f'%(len(v),st.mean(v),st.median(v),sorted(v)[len(v)//10],sorted(v)[len(v)*9//10])) if v else 'n 0'
        r=(st.mean(y)/st.mean(x)-1)*100 if x and y else float('nan')
        print('  %-10s console %s | model %s | %+.1f%%'%(k,f(x),f(y),r))
S=sys.argv[1] if len(sys.argv) > 1 else 'bar_tasklog'
show('waiting run (ticks of Count, 781250 per VI)',analyse('hw/bar_tasklog_hw_006_idle.srm'),analyse(S+'/ares_v31_idle.srm'))
show('normal run',analyse('hw/bar_tasklog_hw_005_normal.srm'),analyse(S+'/ares_v31.srm'))
