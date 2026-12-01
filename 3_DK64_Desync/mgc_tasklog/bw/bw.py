#!/usr/bin/env python3
"""RDRAM traffic of the MGC 2011 demo per part, from the harness SYNC/BYTES log (ares series v13).
VI index = t / 3,125,000 (t at 187.5 MHz, NTSC 60 Hz); hook VI = harness VI - 64."""
import re, sys
CLK_VI = 3.125e6   # the SYNC t= counter runs at 187.5 MHz (2 x CPU clock): 3,125,000 per NTSC VI frame
syncs = []
cur = None
for line in open(sys.argv[1]):
    if line.startswith('SYNC'):
        d = dict(re.findall(r'(\w+)=(-?\d+)', line)); cur = d
    elif line.startswith('BYTES') and cur is not None:
        d = dict(re.findall(r'(\w+)=([\d/]+)', line)); cur.update(d); syncs.append(cur); cur = None
# parts in hook-VI units (ares v13 run): see parts.py / REPORT
parts = [('part 1', 10, 1426), ('part 2', 1426, 3257), ('(load 2->3)', 3257, 3608), ('part 3', 3608, 5823), ('part 4', 5823, 7605), ('part 5', 7605, 9022), ('logo', 9022, 9391), ('part 6 (end)', 9391, 11199)]
prev = None
rows = []
for s in syncs:
    t = int(s['t']); vi = t / CLK_VI - 64
    r = dict(vi=vi, t=t, cyc=int(s['cyc']), wr=int(s['wr']), rd=int(s['rd']), zrd=int(s['zrd']), zwr=int(s['zwr']), load=int(s['load']), px=int(s['px']), fill=int(s['fill']),
             cmd=int(s['cmd']), spdma=int(s['spdma']), ic=int(s['icache']), dc=int(s['dcache']), wb=int(s['wback']), ucr=int(s['ucrd']), ucw=int(s['ucwr']))
    rows.append(r)
def tot(rs, k): return sum(r[k] for r in rs)
def delta(a, b, k): return b[k] - a[k]
RDP_CLK = 62.5e6
print('RDRAM traffic per part (ares series v13; bytes from the timing model: colour writes incl. fills, colour reads (IMAGE_READ), depth, TMEM loads, RDP command fetch; SP DMA; CPU line fills (icache 32 B, dcache 16 B, write-back 16 B) and uncached words (4 B); VI 640x2x240 per field)')
print('%-14s %6s %6s %7s | %7s %7s %6s %6s %6s %6s %6s %6s %6s %6s | %7s %6s %6s | %6s' % ('part', 'lists', 'VI', 'rdp%', 'MB/s', 'rdpWr', 'rdpRd', 'Zrd', 'Zwr', 'TMEM', 'cmd', 'spDMA', 'cpu', 'VI', 'rdpMB/s', 'bytes/', 'rdpclk', 'wr/fr'))
for name, a, b in parts:
    rs = [r for r in rows if a <= r['vi'] < b]
    if len(rs) < 2: continue
    secs = (b - a) / 60.0
    first, last = rs[0], rs[-1]
    rdp_s = tot(rs, 'cyc') / RDP_CLK
    rdp_bytes = tot(rs, 'wr') + tot(rs, 'rd') + tot(rs, 'zrd') + tot(rs, 'zwr') + tot(rs, 'load')
    cmd = delta(first, last, 'cmd'); sp = delta(first, last, 'spdma')
    cpu = delta(first, last, 'ic') * 32 + delta(first, last, 'dc') * 16 + delta(first, last, 'wb') * 16 + (delta(first, last, 'ucr') + delta(first, last, 'ucw')) * 4
    vi_b = 640 * 2 * 240 * 60 * secs
    total = rdp_bytes + cmd + sp + cpu + vi_b
    print('%-14s %6d %6d %6.1f%% | %7.1f %7.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f | %7.1f %6.2f %6s | %6.0fk' % (name, len(rs), b - a, 100 * rdp_s / secs, total / secs / 1e6,
          tot(rs, 'wr') / secs / 1e6, tot(rs, 'rd') / secs / 1e6, tot(rs, 'zrd') / secs / 1e6, tot(rs, 'zwr') / secs / 1e6, tot(rs, 'load') / secs / 1e6, cmd / secs / 1e6, sp / secs / 1e6, cpu / secs / 1e6, vi_b / secs / 1e6,
          rdp_bytes / rdp_s / 1e6 if rdp_s else 0, rdp_bytes / tot(rs, 'cyc') if tot(rs, 'cyc') else 0, '', tot(rs, 'wr') / len(rs) / 1e3))
print('\nRDRAM peak: 500 MB/s (9-bit bytes at 500 M/s, 8-bit payload; 562.5 MB/s with the 9th bit) = 8 B per RCP clock (62.5 MHz). N64 Programming Manual 3.7 "Clock Speeds and Bus Bandwidth".')
# per-list distribution: the heaviest lists
print('\nheaviest lists by RDP bytes per RDP clock (B/clk):')
hv = sorted(rows, key=lambda r: -(r['wr'] + r['rd'] + r['zrd'] + r['zwr'] + r['load']) / max(1, r['cyc']))[:8]
for r in hv: print('  hookVI %6.0f  cyc %7d  wr %7d rd %7d z %7d load %6d  -> %.2f B/clk' % (r['vi'], r['cyc'], r['wr'], r['rd'], r['zrd'] + r['zwr'], r['load'], (r['wr'] + r['rd'] + r['zrd'] + r['zwr'] + r['load']) / max(1, r['cyc'])))
# timeline per 5 s
print('\ntimeline (5 s bins): MB/s total | RDP busy % | RDP B/clk while busy')
import math
bins = {}
for r in rows:
    k = int(((r['vi'] + 64) / 60.0) // 5)
    bins.setdefault(k, []).append(r)
for k in sorted(bins):
    rs = bins[k]
    if len(rs) < 2: continue
    rb = tot(rs, 'wr') + tot(rs, 'rd') + tot(rs, 'zrd') + tot(rs, 'zwr') + tot(rs, 'load')
    cmd = delta(rs[0], rs[-1], 'cmd'); sp = delta(rs[0], rs[-1], 'spdma')
    cpu = delta(rs[0], rs[-1], 'ic') * 32 + delta(rs[0], rs[-1], 'dc') * 16 + delta(rs[0], rs[-1], 'wb') * 16 + (delta(rs[0], rs[-1], 'ucr') + delta(rs[0], rs[-1], 'ucw')) * 4
    vi_b = 640 * 2 * 240 * 60 * 5
    print('  %3d-%3ds  %6.1f MB/s  (rdp %5.1f  sp %4.1f  cpu %4.1f  vi %4.1f  cmd %4.1f)  rdp busy %5.1f%%  %.2f B/clk  %d lists' % (k * 5, k * 5 + 5, (rb + cmd + sp + cpu + vi_b) / 5e6, rb / 5e6, sp / 5e6, cpu / 5e6, vi_b / 5e6, cmd / 5e6, 100 * tot(rs, 'cyc') / RDP_CLK / 5, rb / max(1, tot(rs, 'cyc')), len(rs)))
