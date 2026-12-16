"""Beta 7 theme pack server check: is what themes.antonretro.com serves what its signed list says? Report only: it never
uploads, writes or deletes anything on the server (HEAD requests, plus GETs of the two small lists).

  python -I tools/check_pack_server.py [--url https://themes.antonretro.com/] [--wii-url http://themes.antonretro.com/wii/]
         [--local E:\\mvr_theme_packs] [--sha] [--jobs 8]

Checks, the game's own rules (game/packs/PackDownload.cpp, PackKey.h):
  1. packs.json and packs.json.sig (and the Wii's plain-http copies) download, and the signature verifies with one of
     the public keys in game/packs/PackKey.h (tools/ed25519_ref.py), on the exact bytes.
  2. The Wii list (console builds: other sizes by design) lists only packs of the https list, has everything its packs
     require, and serves its own urls at its own sizes. Packs it does not offer are a note, not a problem.
  3. Every pack url (relative to the list's folder, or absolute) answers HEAD 200 with Content-Length = the list's size;
     every icon answers 200. Ids are unique; every "requires" id is in the list.
  4. --local DIR (the folder make_theme_packs.py wrote): its packs.json is byte-identical to the server's, and every
     pack file it holds has the list's size and sha256 (hashed locally: no download).
  5. --sha: also downloads every pack once (streamed, nothing kept) and compares its sha256 with the list. Several GB.
Exit 1 and a list of problems when anything is off.
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import sys
import urllib.error
import urllib.parse
import urllib.request

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, 'tools'))
import ed25519_ref  # noqa: E402

AGENT = 'MultiverseRevival-server-check/1'


def public_keys():
    """The 32-byte keys of game/packs/PackKey.h, the ones the game trusts."""
    text = open(os.path.join(REPO, 'game', 'packs', 'PackKey.h'), encoding='utf-8').read()
    keys = []
    for block in re.findall(r'\{((?:\s*0x[0-9a-fA-F]{2}\s*,?){32})\}', text):
        keys.append(bytes(int(h, 16) for h in re.findall(r'0x([0-9a-fA-F]{2})', block)))
    return keys


def get(url, timeout=60):
    req = urllib.request.Request(url, headers={'User-Agent': AGENT})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read()


def head(url, timeout=30):
    """(status, content length or None, error text)."""
    req = urllib.request.Request(url, method='HEAD', headers={'User-Agent': AGENT})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            n = r.headers.get('Content-Length')
            return r.status, int(n) if n is not None else None, ''
    except urllib.error.HTTPError as e:
        return e.code, None, str(e)
    except Exception as e:  # timeouts, DNS, TLS
        return 0, None, str(e)


def resolve(base, u):
    """A list url (relative to the list's folder, or absolute) as a request url: spaces and other characters encoded."""
    return urllib.parse.urljoin(base, urllib.parse.quote(u, safe="/:%?=&~+@!$,;'()*"))


def sha256_url(url):
    h, n = hashlib.sha256(), 0
    req = urllib.request.Request(url, headers={'User-Agent': AGENT})
    with urllib.request.urlopen(req, timeout=120) as r:
        for chunk in iter(lambda: r.read(1 << 20), b''):
            h.update(chunk)
            n += len(chunk)
    return h.hexdigest(), n


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def load_list(base, keys, label, problems):
    """(bytes, parsed list) of base + packs.json, its signature checked; (None, None) when it cannot be read."""
    try:
        body = get(urllib.parse.urljoin(base, 'packs.json'))
    except Exception as e:
        problems.append('%s: packs.json does not download (%s)' % (label, e))
        return None, None
    try:
        sig = get(urllib.parse.urljoin(base, 'packs.json.sig'))
    except Exception as e:
        problems.append('%s: packs.json.sig does not download (%s)' % (label, e))
        sig = b''
    if len(sig) != 64:
        problems.append('%s: packs.json.sig is %d bytes, an ed25519 signature is 64' % (label, len(sig)))
    elif not any(ed25519_ref.verify(k, body, sig) for k in keys):
        problems.append('%s: packs.json.sig does not verify with any key in game/packs/PackKey.h (the game refuses it)'
                        % label)
    else:
        print('%s: packs.json (%d bytes) signature OK' % (label, len(body)))
    try:
        return body, json.loads(body.decode('utf-8'))
    except Exception as e:
        problems.append('%s: packs.json is not valid JSON (%s)' % (label, e))
        return body, None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--url', default='https://themes.antonretro.com/')
    ap.add_argument('--wii-url', default='http://themes.antonretro.com/wii/', help="'' to skip the Wii list")
    ap.add_argument('--local', help="make_theme_packs.py's output folder, compared with the server")
    ap.add_argument('--sha', action='store_true', help='download every pack once to check its sha256 (several GB)')
    ap.add_argument('--jobs', type=int, default=8)
    a = ap.parse_args()
    problems = []
    keys = public_keys()
    if not keys:
        sys.exit('no public keys found in game/packs/PackKey.h')
    body, lst = load_list(a.url, keys, 'https list', problems)
    if lst is None:
        print('SERVER CHECK FAILED: %d problem(s)' % len(problems))
        for p in problems:
            print('  ' + p)
        sys.exit(1)
    packs = lst.get('packs', [])
    ids = [p.get('id') for p in packs]
    for i in sorted({i for i in ids if ids.count(i) > 1}):
        problems.append('list: id %s is listed %d times' % (i, ids.count(i)))
    for p in packs:
        for r in p.get('requires', []):
            if r not in ids:
                problems.append('list: %s requires %s, which is not in the list' % (p.get('id'), r))
        if not p.get('urls'):
            problems.append('list: %s has no urls' % p.get('id'))
        if not re.fullmatch(r'[0-9a-f]{64}', p.get('sha256', '')):
            problems.append('list: %s has no valid sha256' % p.get('id'))

    notes = []
    wpacks = []
    if a.wii_url:
        wbody, wlst = load_list(a.wii_url, keys, 'Wii list', problems)
        if wlst is not None:
            # The Wii list offers the console builds (packs/3ds/..., smaller pictures): other sizes and hashes by design.
            # What must hold: every pack it lists is in the https list, everything a Wii pack requires is on the Wii list
            # (else the style cannot be installed there), and its own urls serve its own sizes (checked below).
            wpacks = wlst.get('packs', [])
            wids = {p.get('id') for p in wpacks}
            for p in wpacks:
                if p.get('id') not in ids:
                    problems.append('Wii list: %s is not in the https list' % p.get('id'))
                for r in p.get('requires', []):
                    if r not in wids:
                        problems.append('Wii list: %s requires %s, which the Wii list does not have (cannot be installed '
                                        'on the Wii)' % (p.get('id'), r))
            missing = sorted(set(ids) - wids)
            if missing:
                notes.append('not offered on the Wii: %s' % ', '.join(missing))

    # Every pack url and icon, HEAD only (the Wii list's against its own folder: /wii/packs/ is an alias).
    jobs = []
    for base, lst_packs, tag in ((a.url, packs, ''), (a.wii_url, wpacks, 'Wii ')):
        for p in lst_packs:
            for u in p.get('urls', []):
                jobs.append((tag + 'pack', p, resolve(base, u)))
            if p.get('icon'):
                jobs.append((tag + 'icon', p, resolve(base, p['icon'])))
    ok_packs, ok_icons, total = 0, 0, 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, a.jobs)) as ex:
        for (kind, p, url), (status, length, err) in zip(jobs, ex.map(lambda j: head(j[2]), jobs)):
            if status != 200:
                problems.append('%s %s: %s -> %s %s' % (kind, p.get('id'), url, status or 'no answer', err))
            elif kind.endswith('pack') and length != p.get('size'):
                problems.append('%s %s: %s is %s bytes, the list says %s' % (kind, p.get('id'), url, length, p.get('size')))
            elif kind.endswith('pack'):
                ok_packs += 1
                total += length
            else:
                ok_icons += 1
    print('server: %d / %d pack urls OK (%.1f GB), %d / %d icons OK (https + Wii lists)' % (
        ok_packs, sum(1 for j in jobs if j[0].endswith('pack')), total / 1024 ** 3, ok_icons,
        sum(1 for j in jobs if j[0].endswith('icon'))))

    if a.local:
        lp = os.path.join(a.local, 'packs.json')
        if not os.path.isfile(lp):
            problems.append('local: no %s' % lp)
        elif open(lp, 'rb').read() != body:
            problems.append('local: %s differs from the server\'s packs.json (not uploaded yet, or edited there)' % lp)
        else:
            print('local: packs.json is the one on the server')
        checked = 0
        for p in packs:
            for u in p.get('urls', []):
                if urllib.parse.urlparse(u).scheme:
                    continue
                f = os.path.join(a.local, *u.split('/'))
                if not os.path.isfile(f):
                    continue
                checked += 1
                if os.path.getsize(f) != p.get('size'):
                    problems.append('local: %s is %d bytes, the list says %s' % (f, os.path.getsize(f), p.get('size')))
                elif sha256_file(f) != p.get('sha256'):
                    problems.append('local: %s sha256 differs from the list' % f)
        print('local: %d pack file(s) hashed against the list' % checked)

    if a.sha:
        for p in packs:
            for u in p.get('urls', []):
                url = resolve(a.url, u)
                try:
                    h, n = sha256_url(url)
                except Exception as e:
                    problems.append('sha %s: %s does not download (%s)' % (p.get('id'), url, e))
                    continue
                if h != p.get('sha256') or n != p.get('size'):
                    problems.append('sha %s: %s has sha256 %s (%d bytes), the list says %s (%s)'
                                    % (p.get('id'), url, h[:16], n, p.get('sha256', '')[:16], p.get('size')))
        print('sha: every pack downloaded and hashed')

    for n in notes:
        print('note: ' + n)
    if problems:
        print('SERVER CHECK FAILED: %d problem(s)' % len(problems))
        report(problems, ids)
        sys.exit(1)
    print('server check: %d packs, all as the signed list says' % len(packs))


def report(problems, ids):
    """Problems grouped by kind (the pack id taken out): how many, then up to 5 of each."""
    groups = {}
    pat = re.compile('|'.join(re.escape(i) for i in sorted(ids, key=len, reverse=True) if i)) if ids else None
    for p in problems:
        key = pat.sub('<id>', p) if pat else p
        key = re.sub(r'\d+ bytes', 'N bytes', re.sub(r'says \d+', 'says N', key))
        groups.setdefault(key, []).append(p)
    for key, rows in sorted(groups.items(), key=lambda kv: -len(kv[1])):
        if len(rows) == 1:
            print('  ' + rows[0])
            continue
        print('  [%d x] %s' % (len(rows), key))
        for r in rows[:5]:
            print('      ' + r)


if __name__ == '__main__':
    main()
