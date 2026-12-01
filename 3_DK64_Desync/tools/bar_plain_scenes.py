import re, sys
def scenes(fn):
    g=[]
    for l in open(fn,errors='replace'):
        m=re.match(r'TASK start #(\d+) type (\d+) gfx#(\d+) clock (\d+) vi (\d+) sync (\d+)',l)
        if m and m.group(2)=='1': g.append((int(m.group(3)),int(m.group(5)),int(m.group(6))))
    frames=[]; last=None
    for r in g:
        if r[2]!=last: frames.append(r); last=r[2]
    seg=[[frames[0]]]
    for a,b in zip(frames,frames[1:]):
        if b[1]-a[1]>20: seg.append([])
        seg[-1].append(b)
    return [s for s in seg if len(s)>50][1:]
if __name__=='__main__':
    hw=[231,329,409,367,347,482]
    for fn in sys.argv[1:]:
        s=scenes(fn); n=[len(x) for x in s[:6]]
        import collections
        print(fn.split('/')[-1], 'frames per scene', n, 'console', hw, 'sum', sum(n), '/', sum(hw[:len(n)]))
        for i,x in enumerate(s[:6]):
            d=collections.Counter(b[1]-a[1] for a,b in zip(x,x[1:]))
            print('   scene',i+1,'vi',x[0][1],'..',x[-1][1],'gfx#',x[0][0],'..',x[-1][0],'frame lengths',dict(sorted(d.items())))
