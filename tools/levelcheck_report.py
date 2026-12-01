#!/usr/bin/env python3
"""Turn <out>/results.json (tools/check_levels.ps1) into <out>/levelcheck.md and a contact sheet <out>/contact_odd.png.
usage: python tools/levelcheck_report.py <out dir> [--copy <markdown copy path>]"""
import json, os, sys, math

out = sys.argv[1]
copy = sys.argv[sys.argv.index('--copy') + 1] if '--copy' in sys.argv else None
rows = json.load(open(os.path.join(out, 'results.json'), encoding='utf-8-sig'))
if isinstance(rows, dict):
    rows = [rows]


def fmt(d):
    if not d:
        return ''
    if isinstance(d, dict):
        return ', '.join(f'{k} x{v}' for k, v in d.items())
    return str(d)


def odd(r):
    return (not r.get('loadOk') or r.get('crash') or r.get('timedOut') or r.get('unknown') or r.get('unbuilt')
            or r.get('missingArt') or r.get('logs') or (r.get('bot') or {}).get('status') in ('TIMEOUT', 'CRASH', 'ERROR'))


lines = ['# Community level check', '',
         f'{len(rows)} level files. Tool: `tools/check_levels.ps1` (load + census + auto-play, snapshots, bot). '
         'The bot is a plain runner: STUCK means the bot did not get through, not that the level is unbeatable.', '',
         '| level | load | style / theme | unknown objects | unbuilt objects | missing art | stand-ins | crash | bot | secs |', '|---|---|---|---|---|---|---|---|---|---|']
for r in rows:
    bot = r.get('bot') or {}
    load = 'OK' if r.get('loadOk') else 'FAIL: ' + str(r.get('error', ''))[:60]
    crash = 'CRASH %s' % r.get('crashCode') if r.get('crash') else ('TIMEOUT' if r.get('timedOut') else '')
    botcell = bot.get('status', '') + (' (%s)' % bot.get('detail', '')[:50] if bot.get('detail') else '')
    standins = len([f for f in (r.get('fallbacks') or []) if f.get('kind') == 'STANDIN'])
    lines.append('| %s | %s | %s / %s | %s | %s | %s | %s | %s | %s | %s |' % (
        r.get('file', ''), load, r.get('style', ''), r.get('theme', ''), fmt(r.get('unknown')), fmt(r.get('unbuilt')),
        '; '.join(r.get('missingArt') or [])[:80], standins or '', crash, botcell, r.get('seconds', '')))
agg = {}
for r in rows:
    for f in (r.get('fallbacks') or []):
        agg.setdefault((f.get('kind'), f.get('what')), []).append(r.get('file', ''))
lines += ['', '## Stand-ins and fallbacks seen while playing (art we drew or borrowed, by design)', '', '| kind | what | levels |', '|---|---|---|']
for (k, w), fs in sorted(agg.items(), key=lambda x: -len(x[1])):
    lines.append('| %s | %s | %d (%s) |' % (k, w[:110], len(fs), ', '.join(sorted(set(fs))[:4])))
lines += ['', '## Details of anything odd', '']
for r in rows:
    if not odd(r):
        continue
    lines.append(f"### {r.get('file')}")
    lines.append(f"- {r.get('title', '')} by {r.get('creator', '')}, {r.get('version', '')}, {r.get('size', '')}, {r.get('stages', 1)} stage(s)")
    for key, label in (('unknown', 'UNKNOWN objects (not in the editor palette and nothing in the code mentions them)'), ('notInPalette', 'Not in the editor palette but handled by the game (info)'), ('unbuilt', 'Unbuilt objects'), ('partial', 'Partly built objects')):
        if r.get(key):
            lines.append(f'- {label}: {fmt(r[key])}')
    if r.get('missingArt'):
        lines.append('- Missing / placeholder art: ' + '; '.join(r['missingArt']))
    if r.get('fallbacks'):
        lines.append('- Fallbacks while playing: ' + '; '.join(f"{f['kind']} {f['what']}" for f in r['fallbacks'])[:600])
    if r.get('logs'):
        lines.append('- Log: ' + ' | '.join(r['logs'])[:600])
    if r.get('crash') or r.get('timedOut'):
        lines.append('- ' + ('crashed, exit code %s' % r.get('crashCode') if r.get('crash') else 'timed out'))
    if r.get('bot'):
        lines.append('- Bot: %s %s' % (r['bot'].get('status'), r['bot'].get('detail', '')))
    lines.append('')
text = '\n'.join(lines) + '\n'
open(os.path.join(out, 'levelcheck.md'), 'w', encoding='utf-8').write(text)
if copy:
    os.makedirs(os.path.dirname(copy), exist_ok=True)
    open(copy, 'w', encoding='utf-8').write(text)

# Contact sheet: start + a middle pan of every odd level
try:
    from PIL import Image, ImageDraw
    items = []
    for r in rows:
        if odd(r):
            d = r.get('shotsDir') or os.path.join(out, os.path.splitext(r.get('file', ''))[0])
            for name in ('start.png', 'pan2.png'):
                p = os.path.join(d, name)
                if os.path.exists(p):
                    items.append((r.get('file', ''), name, p))
    if items:
        cols, tw, th = 3, 416, 240
        rowsN = math.ceil(len(items) / cols)
        sheet = Image.new('RGB', (cols * tw, rowsN * (th + 16)), (20, 20, 30))
        dr = ImageDraw.Draw(sheet)
        for i, (f, n, p) in enumerate(items):
            x, y = (i % cols) * tw, (i // cols) * (th + 16)
            sheet.paste(Image.open(p).convert('RGB'), (x, y + 16))
            dr.text((x + 4, y + 2), f'{f[:44]} {n}', fill=(255, 255, 255))
        sheet.save(os.path.join(out, 'contact_odd.png'))
except Exception as e:  # no PIL or a bad picture: the markdown is still there
    print('contact sheet skipped:', e)
print('wrote', os.path.join(out, 'levelcheck.md'))
