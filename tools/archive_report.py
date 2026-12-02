#!/usr/bin/env python3
"""Aggregate <out>/json/*.json (tools/check_archive.ps1) into discord_levelcheck.md.
usage: python tools/archive_report.py <out dir> [--copy <markdown path>]"""
import json, os, sys, glob, re
out = sys.argv[1]
copy = sys.argv[sys.argv.index('--copy') + 1] if '--copy' in sys.argv else None
rows = []
for p in glob.glob(os.path.join(out, 'json', '*.json')):
    try: rows.append(json.load(open(p, encoding='utf-8-sig')))
    except Exception as e: print('bad', p, e)
N = len(rows)
def num(x): return x if isinstance(x, dict) else {}
agg = {}  # (category, key) -> {levels:set, total:int, example}
def add(cat, key, r, n=1):
    a = agg.setdefault((cat, key), {'levels': set(), 'total': 0, 'ex': r.get('file', '')})
    a['levels'].add(r.get('thread', '') + r.get('file', '')); a['total'] += n if isinstance(n, int) else 1
for r in rows:
    for k, n in num(r.get('unknown')).items(): add('UNKNOWN object (nothing in the code mentions it)', k, r, n)
    for k, n in num(r.get('unbuilt')).items(): add('Unbuilt object (in the palette, behaviour not built)', k, r, n)
    for k, n in num(r.get('partial')).items(): add('Partly built object', k, r, n)
    for k, n in num(r.get('notInPalette')).items(): add('Not in palette, handled (info)', k, r, n)
    for k, n in num(r.get('tilesNoArt')).items(): add('Tile id with no picture in the theme sheet', 'tile ' + k, r, n)
    for k, n in num(r.get('unreadKeys')).items(): add('Key nothing reads', k, r, n)
    seen = set()
    for f in r.get('fallbacks') or []:
        key = f['kind'] + ': ' + f['what']
        if key in seen: continue
        seen.add(key); add('Fallback while playing (' + f['kind'] + ')', f['what'], r)
    for m in r.get('missingArt') or []:
        add('Missing art / music', re.sub(r'\d+', 'N', m)[:110], r)
    for m in r.get('logs') or []:
        add('Log line', re.sub(r'\d+', 'N', m)[:110], r)
    if not r.get('loadOk'): add('Load failure', (r.get('error') or '?')[:100], r)
    if r.get('crash'): add('CRASH', 'exit code %s' % r.get('crashCode'), r)
    if r.get('timedOut'): add('TIMEOUT', 'no result in time', r)
L = ['# Discord archive level check', '',
     f'{N} level files (Demo 2.1 forum archive 2026-12-01), tool `tools/check_archive.ps1` + `tools/archive_report.py`: load, object census, 300-tick auto-play, no bot.', '']
ok = sum(1 for r in rows if r.get('loadOk')); crash = sum(1 for r in rows if r.get('crash')); to = sum(1 for r in rows if r.get('timedOut'))
L += [f'- loads: {ok}/{N}; load failures: {N-ok-crash-to}; crashes: {crash}; timeouts: {to}', '']
order = ['CRASH', 'TIMEOUT', 'Load failure', 'UNKNOWN', 'Unbuilt', 'Partly', 'Fallback', 'Missing', 'Tile', 'Log', 'Key', 'Not in']
def rank(c):
    for i, o in enumerate(order):
        if c.startswith(o): return i
    return 99
cats = sorted({c for c, _ in agg}, key=rank)
L += ['## Aggregate: everything seen in any level that Revival does not support or draws as a stand-in (most levels first)', '']
for c in cats:
    items = sorted(((k, v) for (cc, k), v in agg.items() if cc == c), key=lambda kv: -len(kv[1]['levels']))
    L += [f'### {c}', '', '| what | levels | total | example level |', '|---|---|---|---|']
    for k, v in items[:60]:
        L.append('| %s | %d | %d | %s |' % (k.replace('|', '/'), len(v['levels']), v['total'], v['ex'][:60]))
    if len(items) > 60: L.append(f'| ... {len(items)-60} more | | | |')
    L.append('')
L += ['## Per level', '', '| level | thread | load | style / theme | unknown | unbuilt | missing art | stand-ins | crash | secs |', '|---|---|---|---|---|---|---|---|---|---|']
fm = lambda d: ', '.join(f'{k} x{v}' for k, v in num(d).items())
for r in sorted(rows, key=lambda r: r.get('file', '')):
    L.append('| %s | %s | %s | %s / %s | %s | %s | %s | %s | %s | %s |' % (
        r.get('file', '')[:50], r.get('thread', ''), 'OK' if r.get('loadOk') else 'FAIL: ' + str(r.get('error', ''))[:40], r.get('style', ''), r.get('theme', ''),
        fm(r.get('unknown')), fm(r.get('unbuilt')), '; '.join(r.get('missingArt') or [])[:60],
        len([f for f in (r.get('fallbacks') or []) if f.get('kind') == 'STANDIN']) or '',
        'CRASH' if r.get('crash') else ('TIMEOUT' if r.get('timedOut') else ''), r.get('seconds', '')))
text = '\n'.join(L) + '\n'
open(os.path.join(out, 'discord_levelcheck.md'), 'w', encoding='utf-8').write(text)
if copy:
    os.makedirs(os.path.dirname(copy), exist_ok=True); open(copy, 'w', encoding='utf-8').write(text)
# worst levels: most distinct problems (for the screenshots)
def score(r):
    return (10 if r.get('crash') or r.get('timedOut') else 0) + (10 if not r.get('loadOk') else 0) + 3 * len(num(r.get('unknown'))) + 2 * len(num(r.get('unbuilt'))) + len(r.get('missingArt') or []) + len(r.get('fallbacks') or [])
worst = sorted(rows, key=lambda r: -score(r))[:12]
json.dump([{'file': r['file'], 'source': r.get('source'), 'score': score(r)} for r in worst], open(os.path.join(out, 'worst.json'), 'w'), indent=1)
print('wrote', os.path.join(out, 'discord_levelcheck.md'), N, 'levels')
