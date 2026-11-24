"""Writes the release README.txt from data/ours/changelog.json (the game's What's new) + tools/release_readme.txt.

Usage: python -I tools/make_readme.py --out README.txt [--version "1.0 Beta 4"]
Without --version it reads MVR_VERSION from app/Version.h. Layout:
  Multiverse Revival <version>
  What's new in <version>      the newest changelog entry not newer than <version>
  <template>                   tools/release_readme.txt ({VERSION}, {TAG}; '#' lines dropped)
  Changelog                    every version up to <version>, newest first
Each change is one sentence; it is wrapped at 78 columns here.
"""
import argparse
import json
import os
import re
import textwrap

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def version_key(v):
    nums = [int(x) for x in re.findall(r'^\d+(?:\.\d+)*', v.strip())[0].split('.')] if re.match(r'\d', v.strip()) else [0]
    nums = (nums + [0, 0, 0])[:3]
    m = re.search(r'beta\s*(\d*)', v, re.I)
    beta = (int(m.group(1)) if m.group(1) else 1) if m else 1000000
    return nums + [beta]


def tag_of(v):
    return re.sub(r'Beta (\d+)', r'Beta\1', v).replace(' ', '-')


def changes(entry):
    return [c for c in entry.get('Changes', []) if isinstance(c, str)]


def bullets(entry):
    lines = []
    for c in changes(entry):
        lines += textwrap.wrap(c, 78, initial_indent='- ', subsequent_indent='  ')
    return lines


def heading(text, ch):
    return [text, ch * len(text)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True)
    ap.add_argument('--version')
    a = ap.parse_args()
    ver = a.version
    if not ver:
        ver = re.search(r'MVR_VERSION "([^"]+)"', open(os.path.join(ROOT, 'app', 'Version.h'), encoding='utf-8').read()).group(1)
    log = json.load(open(os.path.join(ROOT, 'data', 'ours', 'changelog.json'), encoding='utf-8'))['Versions']
    log = [e for e in log if version_key(e['Version']) <= version_key(ver)]
    log.sort(key=lambda e: version_key(e['Version']), reverse=True)
    if not log:
        raise SystemExit('changelog.json has no entry for %s or older' % ver)
    tmpl = open(os.path.join(ROOT, 'tools', 'release_readme.txt'), encoding='utf-8').read()
    tmpl = '\n'.join(l for l in tmpl.splitlines() if not l.startswith('#'))
    tmpl = tmpl.replace('{VERSION}', ver).replace('{TAG}', tag_of(ver)).strip('\n')

    out = heading('Multiverse Revival ' + ver, '=') + ['']
    newest = log[0]
    title = "What's new in " + newest['Version'] + (': ' + newest['Title'] if newest.get('Title') else '')
    out += heading(title, '-') + bullets(newest) + ['', tmpl, '']
    out += heading('Changelog', '-')
    for e in log:
        head = e['Version'] + (' - ' + e['Title'] if e.get('Title') else '') + (' (' + e['Date'] + ')' if e.get('Date') else '')
        out += [head] + bullets(e) + ['']
    with open(a.out, 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('\n'.join(out).rstrip('\n') + '\n')
    print('README: %s (%s, %d versions)' % (a.out, ver, len(log)))


if __name__ == '__main__':
    main()
