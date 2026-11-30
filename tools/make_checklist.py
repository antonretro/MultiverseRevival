#!/usr/bin/env python3
"""Build site/data/checklist.json: ONE master checklist of everything left to do.

Reads (stdlib only, missing files are skipped):
  docs/RELEASE_1_0.md      - the 1.0 list (- [ ] / [x] / [~], IDs A1..G5)
  docs/QUEUE.md            - the work order (numbered, NOW marker, Done section)
  docs/demo21_parity.md    - per-class parity tables (same / partial / missing)
  docs/changelog_gaps.md   - devlog features F1-F57 (shown as DL-F<n>)
  docs/gameflow_parity.md  - same table format as demo21_parity.md (optional)
  docs/qa*.md              - optional QA report; else the raw QA findings TSVs
  site/data/tracker_status.json - working / landed sessions

Usage:  python tools/make_checklist.py [--qa-dir E:/mvr_qa_out2]
Rerun after every landing; it only rewrites site/data/checklist.json.
"""
import argparse, glob, json, os, re, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'site', 'data', 'checklist.json')

AREAS = ['Gameplay & objects', 'Game flow', 'Menus & UI', 'Editor', 'Styles & themes',
         'Online', 'Platforms', 'Tools / Release', 'Bugs (QA)']

ID_AREA = {
    'A1': 'Tools / Release', 'A2': 'Gameplay & objects', 'A3': 'Online', 'A4': 'Platforms',
    'A5': 'Menus & UI', 'A6': 'Bugs (QA)', 'A7': 'Tools / Release', 'A8': 'Gameplay & objects',
    'B0': 'Tools / Release', 'B1': 'Game flow', 'B2': 'Menus & UI', 'B3': 'Gameplay & objects',
    'B4': 'Gameplay & objects', 'B5': 'Gameplay & objects', 'B6': 'Editor', 'B7': 'Menus & UI',
    'B8': 'Game flow', 'B9': 'Menus & UI',
    'C1': 'Menus & UI', 'C1b': 'Menus & UI', 'C2': 'Online', 'C3': 'Gameplay & objects',
    'D1b': 'Tools / Release', 'D4': 'Game flow', 'D5': 'Game flow', 'D6': 'Game flow',
    'D7': 'Editor', 'D7b': 'Editor', 'D7c': 'Editor', 'D8': 'Online', 'D10': 'Platforms',
    'D14': 'Game flow', 'D17': 'Platforms', 'D18': 'Platforms',
    'E1': 'Gameplay & objects', 'E2': 'Editor', 'E3': 'Tools / Release', 'E4': 'Gameplay & objects',
    'E5': 'Online', 'E6': 'Menus & UI', 'E9b': 'Online', 'E15': 'Editor', 'E16': 'Tools / Release',
    'E17': 'Gameplay & objects', 'E18': 'Gameplay & objects', 'E19': 'Gameplay & objects',
    'G2': 'Platforms',
}
LETTER_AREA = {'A': 'Tools / Release', 'B': 'Gameplay & objects', 'C': 'Gameplay & objects',
               'D': 'Menus & UI', 'E': 'Styles & themes', 'F': 'Styles & themes', 'G': 'Tools / Release'}
PARITY_AREA = {'A': 'Game flow', 'B': 'Gameplay & objects', 'C': 'Gameplay & objects',
               'D': 'Gameplay & objects', 'E': 'Gameplay & objects', 'F': 'Gameplay & objects',
               'G': 'Gameplay & objects', 'H': 'Menus & UI', 'I': 'Editor', 'J': 'Editor',
               'K': 'Gameplay & objects'}
STATUS_WORDS = {'same': 'done', 'have': 'done', 'done': 'done', 'partial': 'partial',
                'missing': 'missing', 'wrong': 'wrong', 'different': 'wrong'}
ID_RE = r'[A-G]\d+[a-z]?'


def rel(p):
    return os.path.relpath(p, ROOT).replace('\\', '/')


def read(path):
    try:
        with open(path, encoding='utf-8', errors='replace', newline='') as f:
            return f.read().splitlines()
    except OSError:
        return None


def clean(s):
    s = re.sub(r'\*\*|`', '', s)
    return re.sub(r'\s+', ' ', s).strip()


def area_for_text(t, default='Gameplay & objects'):
    t = t.lower()
    for kw, a in (('editor', 'Editor'), ('dialog', 'Editor'), ('ribbon', 'Editor'),
                  ('online', 'Online'), ('gallery', 'Online'), ('lobby', 'Online'), ('server', 'Online'),
                  ('hud', 'Menus & UI'), ('menu', 'Menus & UI'), ('screen', 'Menus & UI'),
                  ('3ds', 'Platforms'), ('wii u', 'Platforms'), ('android', 'Platforms'),
                  ('style', 'Styles & themes'), ('theme', 'Styles & themes'),
                  ('stage clear', 'Game flow'), ('intro', 'Game flow'), ('death', 'Game flow')):
        if kw in t:
            return a
    return default


def trunc(s, n):
    return s if len(s) <= n else s[:n - 1].rstrip() + '\u2026'


# ---------------------------------------------------------------- RELEASE_1_0
def parse_release(items):
    path = os.path.join(ROOT, 'docs', 'RELEASE_1_0.md')
    lines = read(path)
    if lines is None:
        return
    cur = None
    for n, line in enumerate(lines, 1):
        m = re.match(r'^- \[( |x|~)\] (.*)', line)
        if m:
            mark, text = m.groups()
            status = {'x': 'done', '~': 'partial', ' ': 'todo'}[mark]
            # one line may hold several IDs: "E1 Icicle. E2 Custom Blocks. E3 ..."
            parts = re.split(r'(?<=[.;])\s+(?=%s\s)' % ID_RE, text)
            for k, part in enumerate(parts):
                im = re.match(r'(%s)\s*(.*)' % ID_RE, part)
                if not im:
                    cur = None
                    continue
                iid, rest = im.groups()
                it = dict(id=iid, title=trunc(clean(rest), 170), status=status,
                          area=ID_AREA.get(iid) or LETTER_AREA.get(iid[0], 'Tools / Release'),
                          source='docs/RELEASE_1_0.md', line=n, queue=None, now=False,
                          note='', links=[], kind='release')
                items.append(it)
                cur = it
            continue
        if cur and re.match(r'^\s{2,}\S', line):
            if len(cur['note']) < 320:
                cur['note'] = trunc((cur['note'] + ' ' + clean(line.lstrip('- '))).strip(), 320)
        elif line.strip() and not line.startswith(' '):
            cur = None


# ---------------------------------------------------------------- QUEUE
def parse_queue(items):
    path = os.path.join(ROOT, 'docs', 'QUEUE.md')
    lines = read(path)
    if lines is None:
        return
    by_id = {i['id']: i for i in items if i['kind'] == 'release'}
    section = None
    cur_q = None
    for n, line in enumerate(lines, 1):
        h = re.match(r'^## (.+)', line)
        if h:
            section = h.group(1).strip().lower()
            continue
        if section and section.startswith('queue'):
            m = re.match(r'^(\d+[a-z]?)\.\s+(.*)', line)
            if m:
                qn, text = m.groups()
                cur_q = qn
                now = bool(re.search(r'\bNOW\b', text))
                ids = [x for x in re.findall(r'\b(%s)\b' % ID_RE, text) if x in by_id]
                if ids:
                    for x in ids:
                        it = by_id[x]
                        it.setdefault('queue_all', [])
                        if qn not in it['queue_all']:
                            it['queue_all'].append(qn)
                        if it['queue'] is None:
                            it['queue'] = qn
                        if now:
                            it['now'] = True
                else:
                    t = clean(text)
                    if (t.startswith('(') and 'moved' in t) or qn == '2' or t.startswith('G release'):
                        continue  # '2' is a header over its sub-bullets; G is G1
                    items.append(dict(id='Q' + qn, title=trunc(re.sub(r'^NOW\s*', '', t), 170),
                                      status='todo', area=area_for_text(t), source='docs/QUEUE.md',
                                      line=n, queue=qn, now=now, note='', links=[], kind='queue'))
                continue
            sm = re.match(r'^\s+- (.*)', line)
            if sm and cur_q == '2':
                t = clean(sm.group(1))
                items.append(dict(id='Q2.%d' % (sum(1 for i in items if i['id'].startswith('Q2.')) + 1),
                                  title=trunc(t, 170), status='todo',
                                  area='Bugs (QA)', source='docs/QUEUE.md', line=n, queue='2',
                                  now=False, note='', links=[], kind='queue'))
        elif section and section.startswith('done'):
            m = re.match(r'^- (.*)', line)
            if m:
                items.append(dict(id='QD%d' % (sum(1 for i in items if i['id'].startswith('QD')) + 1),
                                  title=trunc(clean(m.group(1)), 170), status='done',
                                  area=area_for_text(m.group(1), 'Tools / Release'),
                                  source='docs/QUEUE.md', line=n, queue=None, now=False,
                                  note='landed', links=[], kind='queue'))


# ---------------------------------------------------------------- parity tables
def parse_parity(items, fname, prefix):
    path = os.path.join(ROOT, 'docs', fname)
    lines = read(path)
    if lines is None:
        return 0
    sect = 'K'
    seen = set()
    count = 0
    for n, line in enumerate(lines, 1):
        h = re.match(r'^###\s+([A-Z])\.', line)
        if h:
            sect = h.group(1)
            continue
        if not line.startswith('|'):
            continue
        cells = [c.strip() for c in line.strip().strip('|').split('|')]
        if len(cells) < 4 or set(cells[0]) <= set('-: '):
            continue
        st = None
        for c in cells[2:]:
            w = re.sub(r'[*`]', '', c).strip().lower()
            if w in STATUS_WORDS:
                st = STATUS_WORDS[w]
                break
        if st is None:
            continue
        name = clean(cells[0])
        iid = '%s-%s' % (prefix, name.split(' ')[0] if prefix == 'P' and not name[:1].isdigit() else name)
        base, k = iid, 2
        while iid in seen:
            iid = '%s~%d' % (base, k)
            k += 1
        seen.add(iid)
        what = clean(cells[1]) if len(cells) > 1 else ''
        note = ''
        if len(cells) >= 6:
            note = trunc(clean(cells[-1]) if cells[-1] else clean(cells[2]), 200)
        a = PARITY_AREA.get(sect, 'Gameplay & objects') if prefix == 'P' else area_for_text(name + ' ' + what, 'Game flow')
        items.append(dict(id=iid, title=trunc(name + (': ' + what if what else ''), 170), status=st,
                          area=a, source='docs/' + fname, line=n, queue=None, now=False,
                          note=note, links=[], kind='parity'))
        count += 1
    return count


# ---------------------------------------------------------------- changelog gaps
def parse_gaps(items):
    path = os.path.join(ROOT, 'docs', 'changelog_gaps.md')
    lines = read(path)
    if lines is None:
        return
    by_id = {i['id']: i for i in items if i['kind'] == 'release'}
    for n, line in enumerate(lines, 1):
        m = re.match(r'^\|\s*(F\d+)\s*\|(.*)', line)
        if not m:
            continue
        cells = [c.strip() for c in line.strip().strip('|').split('|')]
        if len(cells) < 8:
            continue
        fid, feat, status_txt, link_txt = cells[0], cells[1], cells[3], cells[7]
        s = re.sub(r'[*`]', '', status_txt).strip().lower()
        if s.startswith(('done', 'have')):
            st = 'done'
        elif s.startswith('partial'):
            st = 'partial'
        elif s.startswith('missing'):
            st = 'missing'
        elif s.startswith('wrong'):
            st = 'wrong'
        else:
            st = 'todo'  # "check" or unknown: not verified
        links = [x for x in re.findall(r'\b(%s)\b' % ID_RE, link_txt)]
        links = [x for x in links if x in by_id]
        area = ID_AREA.get(links[0]) if links else None
        area = area or area_for_text(feat + ' ' + status_txt)
        it = dict(id='DL-' + fid, title=trunc(clean(feat), 170), status=st, area=area,
                  source='docs/changelog_gaps.md', line=n, queue=None, now=False,
                  note=trunc(clean(status_txt), 220), links=links, kind='devlog')
        items.append(it)
        for x in links:
            if 'DL-' + fid not in by_id[x]['links']:
                by_id[x]['links'].append('DL-' + fid)


# ---------------------------------------------------------------- QA findings
def parse_qa(items, qa_dir):
    docs = sorted(glob.glob(os.path.join(ROOT, 'docs', 'qa*.md')))
    if docs:
        # a written QA report: table rows with a status word, or checkbox lines
        for d in docs:
            for n, line in enumerate(read(d) or [], 1):
                m = re.match(r'^- \[( |x|~)\] (.*)', line)
                if m:
                    st = {'x': 'done', '~': 'partial', ' ': 'todo'}[m.group(1)]
                    items.append(dict(id='QA%d' % n, title=trunc(clean(m.group(2)), 170), status=st,
                                      area='Bugs (QA)', source=rel(d), line=n, queue=None, now=False,
                                      note='', links=[], kind='qa'))
        if any(i['kind'] == 'qa' for i in items):
            return 'docs'
    files = sorted(glob.glob(os.path.join(qa_dir, 'findings_*.tsv'))) if qa_dir else []
    if not files:
        return None
    rank = {'low': 0, 'medium': 1, 'high': 2}
    agg = {}
    total = 0
    for f in files:
        for line in read(f) or []:
            c = line.split('\t')
            if len(c) < 9:
                continue
            total += 1
            kind, obj, sev = c[5], c[6], c[7]
            try:
                cnt = int(c[8])
            except ValueError:
                cnt = 1
            a = agg.setdefault((kind, obj), dict(n=0, levels=set(), sev='low', ex=c[9] if len(c) > 9 else ''))
            a['n'] += cnt
            a['levels'].add((c[0], c[2]))
            if rank.get(sev, 0) > rank.get(a['sev'], 0):
                a['sev'] = sev
    order = {'high': 0, 'medium': 1, 'low': 2}
    for (kind, obj), a in sorted(agg.items(), key=lambda kv: (order[kv[1]['sev']], -kv[1]['n'])):
        title = 'QA %s: %s (%d in %d levels)' % (kind, obj or '(level)', a['n'], len(a['levels']))
        items.append(dict(id='QA-%s-%s' % (kind, (obj.split(' ')[0] if obj else 'level')), title=title,
                          status='wrong', area='Bugs (QA)', source=os.path.basename(qa_dir.rstrip('/\\')) + '/findings_*.tsv',
                          line=0, queue='7', now=False, note='severity %s; %s' % (a['sev'], trunc(clean(a['ex']), 140)),
                          links=[], kind='qa', severity=a['sev']))
    return 'tsv:%d rows' % total


# ---------------------------------------------------------------- tracker sessions
def parse_tracker(items):
    path = os.path.join(ROOT, 'site', 'data', 'tracker_status.json')
    try:
        with open(path, encoding='utf-8') as f:
            st = json.load(f)
    except (OSError, ValueError):
        return [], []
    by_id = {i['id']: i for i in items if i['kind'] == 'release'}
    sessions = []
    for s in st.get('sessions', []):
        sessions.append(dict(title=s.get('title', ''), status=s.get('status', ''), items=s.get('items', []), note=s.get('note', '')))
        if s.get('status') in ('working', 'waiting'):
            for x in s.get('items', []):
                if x in by_id:
                    by_id[x]['session'] = s.get('status')
    return sessions, st.get('landed', [])


def release_tags():
    """ID -> '1.1' / 'after' from RELEASE_1_0.md (the '**1.1 IDs (open):**' line and the '## After 1.0' section)."""
    lines = read(os.path.join(ROOT, 'docs', 'RELEASE_1_0.md')) or []
    tags, after = {}, False
    for line in lines:
        if line.startswith('**1.1 IDs'):
            for iid in re.findall(ID_RE, line.split(':', 1)[1].split('(')[0]):
                tags[iid] = '1.1'
        if line.startswith('## '):
            after = line.startswith('## After 1.0')
        m = re.match(r'^- \[[ x~]\] (%s)' % ID_RE, line)
        if after and m:
            tags[m.group(1)] = 'after'
    return tags


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--qa-dir', default=os.environ.get('MVR_QA_DIR', 'E:/mvr_qa_out2'))
    args = ap.parse_args()
    items = []
    parse_release(items)
    parse_queue(items)
    n_par = parse_parity(items, 'demo21_parity.md', 'P')
    n_gf = parse_parity(items, 'gameflow_parity.md', 'GF')
    parse_gaps(items)
    qa_src = parse_qa(items, args.qa_dir)
    sessions, landed = parse_tracker(items)

    for it in items:
        it.setdefault('session', '')
    # Release tag (Anthony 2026-12-01 "Yes, lock it"): RELEASE_1_0.md's LOCKED section lists the 1.1 IDs; changelog gaps
    # are 1.1; After-1.0 section items are "after"; everything else is 1.0.
    tags = release_tags()
    for it in items:
        if it['source'] == 'docs/changelog_gaps.md':
            it['release'] = '1.1'
        else:
            it['release'] = tags.get(it['id'], '1.0') if it['kind'] == 'release' else '1.0'
    counts = {'by_status': {}, 'by_source': {}, 'by_area': {}, 'by_release': {}}
    for it in items:
        counts['by_release'][it['release']] = counts['by_release'].get(it['release'], 0) + 1
    for it in items:
        counts['by_status'][it['status']] = counts['by_status'].get(it['status'], 0) + 1
        counts['by_source'][it['source']] = counts['by_source'].get(it['source'], 0) + 1
        a = counts['by_area'].setdefault(it['area'], {'done': 0, 'total': 0})
        a['total'] += 1
        a['done'] += it['status'] == 'done'
    out = dict(generated=time.strftime('%Y-%m-%d %H:%M'), areas=AREAS, counts=counts,
               qa_source=qa_src, items=items, sessions=sessions, landed=landed)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8', newline='') as f:
        f.write(json.dumps(out, indent=1, ensure_ascii=False) + '\n')
    done = counts['by_status'].get('done', 0)
    print('wrote %s: %d items, %d done (%d%%)' % (rel(OUT), len(items), done, 100 * done // max(1, len(items))))
    print('by source:', json.dumps(counts['by_source']))
    print('by status:', json.dumps(counts['by_status']))
    if qa_src is None:
        print('note: no QA findings found (looked in docs/qa*.md and %s)' % args.qa_dir)
    if not os.path.exists(os.path.join(ROOT, 'docs', 'gameflow_parity.md')):
        print('note: docs/gameflow_parity.md not present yet (skipped)')


if __name__ == '__main__':
    main()
