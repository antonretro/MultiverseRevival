"""Build the Beta 7 theme packs (docs/BETA7_MODULAR_PLAN.md sections 1-3b): one .mvrpack per style, MarioCore, Music,
plus icons/ and packs.json, ready to upload to themes.antonretro.com (only with Anthony's OK).

Usage:
  python -I tools/make_theme_packs.py --play "<play folder>" --out E:\\mvr_theme_packs [--only SMB3 MarioCore ...]
         [--dry-run] [--version 1.0] [--game-version "1.0 Beta 7"] [--drive-ids drive_ids.json] [--no-png-opt]
         [--base CandyArcade]

<play folder> is a play copy (data_folders.txt + Data\\..., Music\\), e.g. %USERPROFILE%\\Downloads\\Multiverse Revival.

Packs (paths inside stay relative to the game folder, like MultiverseRevival.Wonder.pak, so a mounted pack lays its folders
over the base data with no new loader; its manifest is ThemePacks/<id>/pack.json):
  MarioCore   every Nintendo data folder's shared Resources (Sprite, Sound, BGM, Soundfont, Map, Font, Text...) and the SMB
              style (+ SMB1E). Every Mario pack requires it.
  <Style>     an official style from Demo 2.1 / v7.25 / v7.8 / Classic 2019: all its copies, its E add-on, its "<Style> DEMO2"
              twin and the fan packs folded into it (SML2 Up-To-Date -> SML2, SMM -> MegaSMM, SMWE DEMO2 -> SMW). The game's
              StyleCatalog::winnerOf still picks the best copy at run time (the fan pack authors' "best version wins").
  Wonder, SM64, SML1, SML2Color   our ROM-built data folders, each whole.
  <fan pack>  every other Data\\Styles\\<folder> (Canvas, DELTARUNE, Construct SMW, Candy, ...).
  Music       the Music library folder.
  --base      styles that go in the base game instead (default CandyArcade): not built as packs.

Shrinking (section 3b), exact - nothing the game reads changes:
  - only file types the game reads go in (KEEP_EXT); everything else (.psd .szs .rar .aseprite ...) is listed in the report.
  - a file whose bytes equal a MarioCore file becomes a LINK entry (index method 2: its bytes are the MarioCore path). The
    game mounts it as that file under its own path (engine/platform/Vfs.cpp), so listings, sizes and lookups are as before.
  - identical files inside one pack are stored once; PNGs are losslessly optimized (tools/make_pack.py optimize_png).

Pak layout = tools/make_pack.py's MVRPACK1 with no exe in front: blobs, index (u32 count; per file u16 len, utf-8 path,
u64 offset, u64 stored, u64 raw, u8 method), footer (u64 pack start, u64 index offset, u64 index size, b"MVRPACK1").
Method 0 stored, 1 zlib, 2 link.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(REPO, 'recovery', 'tools'))

NINTENDO_FOLDERS = ['Data/Demo 2.1', 'Data/v7.25', 'Data/v7.8', 'Data/Classic 2019']  # newest first (data_folders order)
OWN_DATA_PACKS = {'Wonder': 'Data/Wonder', 'SM64': 'Data/SM64', 'SML1': 'Data/SML1', 'SML2Color': 'Data/SML2Color'}
KEEP_EXT = {'.png', '.sprite', '.wav', '.ogg', '.mp3', '.bgm', '.sf2', '.sfmb_theme', '.json', '.map', '.sfmb_map',
            '.sfmb_stagepack', '.bmp', '.jpg', '.mid', '.txt', '.otf', '.ttf', '.mvb3', '.ui'}
STORE_EXT = {'.png', '.ogg', '.mp3', '.jpg'}
HIDDEN_STYLES = {'SMB2v3', 'SMB3v3', 'SMASv3', 'SML2v3', 'SMWv3', 'MegaSMMv3'}  # 2019 copies the game hides
ADDONS = {'SMB1E': 'SMB', 'SMB2E': 'SMB2', 'SMB3E': 'SMB3', 'SMASE': 'SMAS', 'SMWE': 'SMW'}
FOLDED_FAN = {'SML2 Up-To-Date': 'SML2', 'SMM': 'MegaSMM', 'SMWE DEMO2': 'SMW'}  # fan packs folded into an official style
FULL_NAMES = {  # = StyleCatalog::fullName
    'SMB': 'Super Mario Bros.', 'SMB2': 'Super Mario Bros. 2', 'SMB3': 'Super Mario Bros. 3',
    'SMBLL': 'Super Mario Bros.: The Lost Levels', 'SMBS': 'Super Mario Bros. Special', 'SMAS': 'Super Mario All-Stars',
    'SMA4': 'Super Mario Advance 4', 'SMW': 'Super Mario World', 'YoshiIsland': "Yoshi's Island",
    'NSMB': 'New Super Mario Bros.', 'NSMBWii': 'New Super Mario Bros. Wii', 'NSMBU': 'New Super Mario Bros. U',
    'SM64': 'Super Mario 64', 'SMO': 'Super Mario Odyssey', 'SML1': 'Super Mario Land', 'SML2': 'Super Mario Land 2',
    'SMEW': 'Super Mario Eternal World', 'WL2': 'Wario Land 2', 'WarioLand': 'Wario Land', 'MegaSMM': 'Mega Super Mario Maker',
    'MarioArcade': 'Mario Bros. Arcade', 'MarioInKA': 'Mario in Kaizo Land', 'CandyArcade': 'Candy Arcade', 'City': 'City',
    'ASMB': 'All-Stars SMB', 'Wonder': 'Super Mario Bros. Wonder', 'SML2Color': 'Super Mario Land 2 Color',
    'MarioCore': 'Mario Core (shared sounds, music and SMB)', 'Music': 'Music library',
}
ID_OK = re.compile(r'^[A-Za-z0-9 ._+-]{1,48}$')


def safe_id(name):
    s = re.sub(r'[^A-Za-z0-9 ._+-]', '', name).strip(' .')
    return s[:48] or 'Pack'


def game_version():
    try:
        with open(os.path.join(REPO, 'app', 'Version.h'), encoding='utf-8') as fh:
            m = re.search(r'#define MVR_VERSION "([^"]+)"', fh.read())
            return m.group(1) if m else ''
    except OSError:
        return ''


def read_theme_settings(folder):
    """ThemeSettings (.json or the encrypted .sfmb_theme) as a dict, {} when unreadable."""
    for name in ('ThemeSettings.json', 'ThemeSettings.sfmb_theme'):
        p = os.path.join(folder, name)
        if not os.path.isfile(p):
            continue
        try:
            import sfmb_json
            b = open(p, 'rb').read()
            if sfmb_json.is_encrypted(b):
                b = sfmb_json.decrypt(b)
            if b.startswith(b"Neoarc's bJson"):  # v7.25 / Styles: binary json (ASMB's BaseTheme was never read)
                import sfmb_map
                j = sfmb_map.load(p)
            else:
                j = json.loads(b.decode('utf-8-sig'))
            return j if isinstance(j, dict) else {}
        except Exception:
            return {}
    return {}


def walk(root, rel_root):
    """(relative path with '/', absolute path) for every file under root, sorted (root may be one file)."""
    if os.path.isfile(root):
        return [(rel_root.replace('\\', '/'), root)]
    out = []
    for dp, dn, fn in os.walk(root):
        dn.sort()
        for f in sorted(fn):
            p = os.path.join(dp, f)
            out.append(((rel_root + '/' + os.path.relpath(p, root).replace('\\', '/')).strip('/'), p))
    return out


def left_out(kind, rel):
    """Files a pack of this kind never carries: the costume sheets are one pack per costume (Anthony, Dec 14: "each
    costume will be its separate thing. I don't want them bundled together"), never inside a style's shared Resources."""
    return kind != 'costume' and '/resources/sprite/costumes/' in rel.lower()


# MarioCore's pack.json "notice": the game shows it on the title, the credits and the pack's info only while MarioCore is
# installed (by UI language; "en" when the language has none). The base game has no Nintendo line at all.
# A pack whose content changed after its first upload gets a higher version, or installed copies never update (review:
# Mario Core 1.0 had no notice; 1.1 adds it and the Classic icons). --version still sets every other pack's.
PACK_VERSIONS = {'MarioCore': '1.2'}


def pack_version(pack_id, default):
    v = PACK_VERSIONS.get(pack_id)
    if not v:
        return default
    as_tuple = lambda t: tuple(int(x) for x in t.split('.') if x.isdigit())
    return v if as_tuple(v) > as_tuple(default) else default


NINTENDO_NOTICE = {
    'en': 'Mario and related characters are trademarks of Nintendo. This is a free fan project, not affiliated with or endorsed by Nintendo.',
    'es': 'Mario y los personajes relacionados son marcas registradas de Nintendo. Este es un proyecto de fans gratuito, sin afiliación ni respaldo de Nintendo.',
    'pt': 'Mario e personagens relacionados são marcas registradas da Nintendo. Este é um projeto gratuito de fãs, sem afiliação ou endosso da Nintendo.',
    'fr': 'Mario et les personnages associés sont des marques de Nintendo. Ceci est un projet de fans gratuit, ni affilié ni approuvé par Nintendo.',
    'de': 'Mario und verwandte Figuren sind Marken von Nintendo. Dies ist ein kostenloses Fanprojekt, nicht mit Nintendo verbunden oder von Nintendo unterstützt.',
    'it': 'Mario e i personaggi correlati sono marchi di Nintendo. Questo è un progetto amatoriale gratuito, non affiliato né approvato da Nintendo.',
    'nl': 'Mario en verwante personages zijn handelsmerken van Nintendo. Dit is een gratis fanproject, niet verbonden aan of goedgekeurd door Nintendo.',
    'ja': 'マリオおよび関連キャラクターは任天堂の商標です。これは無料のファンプロジェクトであり、任天堂とは関係がなく、承認も受けていません。',
    'ko': '마리오 및 관련 캐릭터는 닌텐도의 상표입니다. 이것은 무료 팬 프로젝트이며 닌텐도와 제휴하거나 보증받지 않았습니다.',
    'zh-Hans': '马力欧及相关角色是任天堂的商标。这是一个免费的粉丝项目，与任天堂无关，也未获其认可。',
    'zh-Hant': '瑪利歐及相關角色是任天堂的商標。這是一個免費的粉絲專案，與任天堂無關，也未獲其認可。',
    'ar': 'ماريو والشخصيات المرتبطة به علامات تجارية لشركة نينتندو. هذا مشروع مجاني من المعجبين، غير تابع لنينتندو ولا معتمد منها.',
}


class Group:
    def __init__(self, pid, kind, name, folders, styles, credits, description=''):
        self.id, self.kind, self.name = pid, kind, name
        self.folders = folders      # relative folders (to the play folder) whose files go in
        self.styles = styles
        self.credits = credits
        self.description = description


def credits_of(folder, extra=()):
    ts = read_theme_settings(folder)
    out = list(extra)
    for key in ('Manager', 'Contributors'):
        for n in re.split(r'[,;/]|\band\b', str(ts.get(key) or '')):
            n = n.strip()
            if n and n not in out:
                out.append(n)
    pj = os.path.join(folder, 'pack.json')
    if os.path.isfile(pj):
        try:
            a = json.load(open(pj, encoding='utf-8-sig')).get('author', '')
            if a and a not in out:
                out.append(a)
        except Exception:
            pass
    return out


def plan_groups(play, base_styles, stages=False):
    """Every style is its own download (Anthony, Dec 14), and the shared data they all fall back on (sounds, jingles,
    music, soundfonts, fonts, text, shared sprites + the SMB art) is ONE pack, MarioCore, that every style requires and
    the game downloads first (Anthony, Dec 14: "Yes, shared core"). Copying it into every style made the set 6.5 GB
    instead of 3.7 GB. Stages are their own downloads (one per stage pack), never inside a style."""
    def exists(rel):
        return os.path.isdir(os.path.join(play, rel))
    groups = []
    shared, smb = [], []
    for f in NINTENDO_FOLDERS:
        res = f + '/Resources'
        if not exists(res):
            continue
        for top in sorted(os.listdir(os.path.join(play, res))):
            if top not in ('GameThemes', 'Map') and exists(res + '/' + top):
                shared.append(res + '/' + top)
        for s in ('SMB', 'SMB1E'):
            if exists(res + '/GameThemes/' + s):
                smb.append(res + '/GameThemes/' + s)
    # Nintendo-derived Ours files the base game leaves out (Dec 14) come back with MarioCore, i.e. with any Mario style:
    # the Revival ability cards (Demo 2.1 art, tools/make_ability_cards.py) and the world map art (SMB Deluxe cut).
    nin_ours = [f for f in ('Ours/Resources/Sprite/AbilityCard%s.png' % c for c in ('DoubleJump', 'LongJump', 'SlopeSlide', 'TripleJump'))
                if os.path.isfile(os.path.join(play, f))]
    if exists('Ours/WorldMap/Art'):
        nin_ours.append('Ours/WorldMap/Art')
    if exists('Ours/Resources/EnemyLibrary'):  # the editor's Creatures shelf (2.0)
        nin_ours.append('Ours/Resources/EnemyLibrary')
    groups.append(Group('MarioCore', 'core', FULL_NAMES['MarioCore'], shared + smb + nin_ours, ['SMB'], ['neoarc']))

    styles_dir = os.path.join(play, 'Data', 'Styles')
    fan = sorted(os.listdir(styles_dir)) if os.path.isdir(styles_dir) else []
    official = []
    for f in NINTENDO_FOLDERS:
        gt = os.path.join(play, f, 'Resources', 'GameThemes')
        if os.path.isdir(gt):
            official += [s for s in os.listdir(gt) if os.path.isdir(os.path.join(gt, s))]
    official = sorted(set(official) - HIDDEN_STYLES - set(ADDONS) - {'SMB'} - set(OWN_DATA_PACKS))
    used_fan = set()
    for s in official:
        if s in base_styles:
            continue
        folders = [f + '/Resources/GameThemes/' + s for f in NINTENDO_FOLDERS if exists(f + '/Resources/GameThemes/' + s)]
        for addon, b in ADDONS.items():
            if b == s and addon != 'SMB1E':
                folders += [f + '/Resources/GameThemes/' + addon for f in NINTENDO_FOLDERS if exists(f + '/Resources/GameThemes/' + addon)]
        extra = []
        for fp in fan:
            if fp == s + ' DEMO2' or FOLDED_FAN.get(fp) == s:
                folders.append('Data/Styles/' + fp)
                used_fan.add(fp)
                extra += credits_of(os.path.join(play, 'Data', 'Styles', fp))
        creds = ['neoarc'] + credits_of(os.path.join(play, folders[0]))
        for c in extra:
            if c not in creds:
                creds.append(c)
        groups.append(Group(s, 'style', FULL_NAMES.get(s, s), folders, [s], creds))
    for pid, rel in OWN_DATA_PACKS.items():
        if exists(rel) and pid not in base_styles:
            groups.append(Group(pid, 'style', FULL_NAMES.get(pid, pid), [rel], [pid], ['Anthony (AntonRetro)']))
    for fp in fan:
        if fp in used_fan or fp.endswith(' DEMO2') or fp in base_styles or not os.path.isdir(os.path.join(styles_dir, fp)):
            continue
        folder = os.path.join(styles_dir, fp)
        meta = {}
        try:
            meta = json.load(open(os.path.join(folder, 'pack.json'), encoding='utf-8-sig'))
        except Exception:
            pass
        style = meta.get('style') or fp
        name = meta.get('name') or fp
        if fp == 'SMWVanilla' and name == fp:
            name = 'SMW Vanilla (SMWFix)'
        groups.append(Group(safe_id(fp), 'style', name, ['Data/Styles/' + fp], [style],
                            credits_of(folder), meta.get('description', '')))

    # Stages: one download per stage pack folder (all its copies from 2.1 / 7.8 / 2019 together), and the loose 2.1
    # demo stages as one more. They are not in any style pack.
    stage_folders = {}
    loose = []
    for f in NINTENDO_FOLDERS:
        m = f + '/Resources/Map'
        if not exists(m):
            continue
        for n in sorted(os.listdir(os.path.join(play, m))):
            if n.startswith('.'):  # .AutoSave: the original editor's own scratch files
                continue
            if exists(m + '/' + n):
                stage_folders.setdefault(n, []).append(m + '/' + n)
            else:
                loose.append(m + '/' + n)
    # Stages go to the levels server (Anthony, Dec 14: tools/make_level_upload.py), so they are only built as packs on request.
    if not stages:
        stage_folders, loose = {}, []
    for n, folders in sorted(stage_folders.items()):
        groups.append(Group(safe_id('Stages ' + n), 'levels', 'Stages: ' + n, folders, [], ['neoarc']))
    if loose:
        groups.append(Group('Stages Demo 2.1', 'levels', 'Stages: Demo 2.1 levels', loose, [], ['neoarc']))
    if exists('Music'):
        groups.append(Group('Music', 'music', FULL_NAMES['Music'], ['Music'], [], []))
    # Costumes (Anthony, Dec 14): one small pack per custom costume, Costumes tab on the site and the Theme Packs screen.
    # The game reads Ours/Resources/Sprite/Costumes/Costume<id> (or its Beta 5 name, see Costume.cpp oursStem).
    names = costume_names()
    seen_nums = set()
    for f in NINTENDO_FOLDERS:  # the originals' costumes, newest copy of each number (2.1 wins)
        sdir = f + '/Resources/Sprite'
        cd = os.path.join(play, sdir, 'Costumes')
        if not os.path.isdir(cd):
            continue
        for fn in sorted(os.listdir(cd)):
            m = re.fullmatch(r'Costume(\d{3})\.png', fn)
            if not m or int(m.group(1)) in seen_nums:
                continue
            num = int(m.group(1))
            seen_nums.add(num)
            files = [sdir + '/Costumes/' + fn]
            if os.path.isfile(os.path.join(cd, 'Costume%03d@2x.png' % num)):
                files.append(sdir + '/Costumes/Costume%03d@2x.png' % num)
            if os.path.isfile(os.path.join(cd, 'Costume%03d.sprite' % num)):
                files.append(sdir + '/Costumes/Costume%03d.sprite' % num)
            if os.path.isfile(os.path.join(play, sdir, 'Costume.sprite')):
                files.append(sdir + '/Costume.sprite')  # the shared layout, so the pack works alone
            nm = names.get(num) or 'Costume %03d' % num
            groups.append(Group('Costume%03d' % num, 'costume', 'Costume: ' + nm, files, [], ['neoarc'],
                                'Mystery Mushroom costume #%d (%s).' % (num, f.split('/')[-1])))
    cdir = 'Ours/Resources/Sprite/Costumes'
    for pid, name, stems, creds, desc in COSTUME_PACKS:
        for st in stems:
            if exists(cdir + '/' + st + '.png') or os.path.isfile(os.path.join(play, cdir, st + '.png')):
                files = [cdir + '/' + st + e for e in ('.png', '.sprite') if os.path.isfile(os.path.join(play, cdir, st + e))]
                if len(files) == 2:
                    groups.append(Group(pid, 'costume', name, files, [], creds, desc))
                break
    # Profile icon sets (Beta 7): the 28 built-in icons stay in the base game (Ours/.../ProfileIcons/*.png); each SUBFOLDER
    # there is one more set, its own download (Icons tab), joining the avatar picker when installed.
    idir = 'Ours/Resources/Sprite/ProfileIcons'
    if os.path.isdir(os.path.join(play, idir)):
        for sub in sorted(os.listdir(os.path.join(play, idir))):
            if os.path.isdir(os.path.join(play, idir, sub)):
                n = len([f for f in os.listdir(os.path.join(play, idir, sub)) if f.lower().endswith('.png')])
                groups.append(Group(safe_id('Icons' + sub), 'icons', 'Icons: ' + sub.replace('_', ' '), [idir + '/' + sub], [],
                                    ['Anthony (AntonRetro)'], '%d profile icons for your player card.' % n))
    return groups


def costume_names():
    """number -> name from game/player/Costume.cpp's table (its position is the number)."""
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'game', 'player', 'Costume.cpp')
    try:
        s = open(src, encoding='utf-8').read()
        i = s.index('static const std::vector<Entry> t = {')
        return {n: name for n, (_, name) in enumerate(re.findall(r'\{(-?\d+), "([^"]*)"', s[i:s.index('};', i)]))}
    except (OSError, ValueError):
        return {}


# (pack id, name, file stems newest first, credits, description). Beta 5 numbering: Noob #165, Yumetaro #166, Hotel Mario #167.
# Anthony (Dec 14): "No costumes are in by default except for Tomataro. That's the default costume." Tomataro (Costume1000,
# from his game Paintra) stays in the base game's Ours folder; every other costume is one of these downloads.
BASE_COSTUMES = ['Costume1000', 'Costume164']  # Tomataro (and its Beta 5 name)
COSTUME_PACKS = [
    ('CostumeNoob', 'Costume: Noob', ['Costume1003', 'Costume165'], ['Anthony (AntonRetro)'], 'Play as the Noob.'),
    ('CostumeYumetaro', 'Costume: Yumetaro', ['Costume1002', 'Costume166'], ['Anthony (AntonRetro)'],
     'Yumetaro from Gimmick!, sheet by Anthony (AntonRetro).'),
    ('CostumeHotelMario', 'Costume: Hotel Mario', ['Costume1001', 'Costume167'], ['Anthony (AntonRetro)'],
     'Mario as he looks in Hotel Mario.'),
    ('CostumeSmiley', 'Costume: Smiley', ['Costume1004'], ['Anthony (AntonRetro)'], 'Play as Smiley.'),
]

# Costumes on the server are approved by Anthony (Dec 14: "approved by me from other people... so that maybe I know that
# the content is good"). His own (credited "Anthony (AntonRetro)") are approved by default; everyone else's costume pack
# is built, signed and listed only when its id is in tools/packs/approved_costumes.txt. --review-sheet draws the rest.
APPROVED_COSTUMES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'packs', 'approved_costumes.txt')
OWN_CREDIT = 'Anthony (AntonRetro)'


def approved_costumes(path=APPROVED_COSTUMES):
    try:
        with open(path, encoding='utf-8') as fh:
            return {ln.split('#')[0].strip() for ln in fh if ln.split('#')[0].strip()}
    except OSError:
        return set()


# His own, but held until he says yes (Yumetaro: Gimmick! art from his ROM, publishing it is still his open question).
HELD_COSTUMES = {'CostumeYumetaro'}


def costume_ok(pid, credits, approved):
    if pid in HELD_COSTUMES:
        return pid in approved
    return OWN_CREDIT in (credits or []) or pid in approved


def write_review_sheets(play, groups, approved, out_dir, per_sheet=40, cols=8):
    """Numbered PNG grids of every costume waiting for Anthony: its first frame at 3x, name, author. Numbers run over all
    sheets (he replies "approve 1, 4, 7"); review.txt maps number -> pack id."""
    from PIL import Image, ImageDraw, ImageFont
    os.makedirs(out_dir, exist_ok=True)
    todo = [g for g in groups if g.kind == 'costume' and not costume_ok(g.id, g.credits, approved)]
    try:
        f_big, f_small = ImageFont.load_default(size=15), ImageFont.load_default(size=12)
    except TypeError:
        f_big = f_small = ImageFont.load_default()
    cw, chh = 150, 170
    lines, sheets = [], []
    for s0 in range(0, len(todo), per_sheet):
        part = todo[s0:s0 + per_sheet]
        rows = -(-len(part) // cols)
        sheet = Image.new('RGBA', (cols * cw, rows * chh + 40), (34, 38, 52, 255))
        dr = ImageDraw.Draw(sheet)
        dr.text((10, 10), 'Costumes to approve (sheet %d of %d): reply "approve 1, 4, 7"' % (s0 // per_sheet + 1,
                -(-len(todo) // per_sheet)), font=f_big, fill=(255, 255, 255, 255))
        for k, g in enumerate(part):
            n = s0 + k + 1
            x, y = (k % cols) * cw, (k // cols) * chh + 40
            dr.rounded_rectangle((x + 4, y + 4, x + cw - 4, y + chh - 4), 8, fill=(52, 58, 78, 255))
            pngs = [f for f in g.folders if f.lower().endswith('.png') and '@2x' not in f]
            sprites = [f for f in g.folders if f.lower().endswith('.sprite')]
            fr = None
            if pngs and sprites:
                own = pngs[0][:-4] + '.sprite'
                fr = _sprite_frame0(os.path.join(play, pngs[0]), os.path.join(play, own if own in sprites else sprites[-1]))
            if fr is not None:
                k3 = 3 if max(fr.width, fr.height) * 3 <= 100 else max(1, 100 // max(fr.width, fr.height))
                fr = fr.resize((fr.width * k3, fr.height * k3), Image.NEAREST)
                sheet.alpha_composite(fr, (x + (cw - fr.width) // 2, y + 26 + (100 - fr.height)))
            dr.text((x + 10, y + 8), str(n), font=f_big, fill=(255, 214, 90, 255))
            name = g.name.replace('Costume: ', '')
            dr.text((x + cw // 2, y + 136), name[:20], font=f_small, fill=(255, 255, 255, 255), anchor='mm')
            dr.text((x + cw // 2, y + 153), 'by ' + ', '.join(g.credits)[:22], font=f_small, fill=(170, 180, 200, 255), anchor='mm')
            lines.append('%d\t%s\t%s\t%s' % (n, g.id, name, ', '.join(g.credits)))
        p = os.path.join(out_dir, 'costume_review_%d.png' % (s0 // per_sheet + 1))
        sheet.convert('RGB').save(p, optimize=True)
        sheets.append(p)
    with open(os.path.join(out_dir, 'review.txt'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('# number\tpack id\tname\tauthor (add approved ids to tools/packs/approved_costumes.txt)\n')
        fh.writelines(ln + '\n' for ln in lines)
    return sheets, len(todo)


# The tabs of the site and the in-game Theme Packs screen, in order (packs.json "kinds").
KIND_TABS = [{'kind': 'style', 'label': 'Styles'}, {'kind': 'costume', 'label': 'Costumes'}, {'kind': 'icons', 'label': 'Icons'},
             {'kind': 'music', 'label': 'Music'}, {'kind': 'levels', 'label': 'Stages'},
             {'kind': 'language', 'label': 'Languages'}]

class PakWriter:
    """Streams an MVRPACK1 file: blobs are written as they come (identical blobs once), the index and footer at close.
    Nothing big is held in RAM."""

    def __init__(self, path):
        self.path = path
        self.f = open(path, 'wb')
        self.index, self.offsets, self.pos = [], {}, 0

    def add(self, path, method, data, raw):
        key = (method, hashlib.sha1(data).digest())
        off = self.offsets.get(key)
        if off is None:
            off = self.offsets[key] = self.pos
            self.f.write(data)
            self.pos += len(data)
        self.index.append((path, off, len(data), raw, method))

    def close(self):
        idx = bytearray(struct.pack('<I', len(self.index)))
        for path, off, stored, raw, method in self.index:
            pb = path.encode('utf-8')
            idx += struct.pack('<H', len(pb)) + pb + struct.pack('<QQQB', off, stored, raw, method)
        self.f.write(idx)
        self.f.write(struct.pack('<QQQ', 0, self.pos, len(idx)) + b'MVRPACK1')
        self.f.close()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def folder_bytes(play, folders, kind='style'):
    n = 0
    for f in folders:
        for rel, absp in walk(os.path.join(play, f), f):
            if not left_out(kind, rel):
                n += os.path.getsize(absp)
    return n


# ---- icons (auto-made from the pack's own art) ----

def _sprite_frame0(png, sprite):
    try:
        j = json.load(open(sprite, encoding='utf-8-sig'))
        x1, y1, x2, y2 = (int(v) for v in j['Frames'][0]['Rect'].split())
        from PIL import Image
        im = Image.open(png).convert('RGBA')
        return im.crop((x1, y1, x2, y2)) if x2 > x1 and y2 > y1 else None
    except Exception:
        return None


def _flat(im, limit=0.97):
    """True when one colour covers `limit` of the picture (a blank tile, a one-colour sky)."""
    c = im.convert('RGB').getcolors(1 << 18) or []
    return bool(c) and max(c)[0] >= limit * im.width * im.height


def _style_dirs(play, name):
    """Every folder of a style called `name` in the play folder (GameThemes/<name> in any data folder, Data/Styles/<name>)."""
    out = []
    data = os.path.join(play, 'Data')
    for d in sorted(os.listdir(data)) if os.path.isdir(data) else []:
        for cand in (os.path.join(data, d, 'Resources', 'GameThemes', name), os.path.join(data, d, name)
                     if d == 'Styles' else None):
            if cand and os.path.isdir(cand):
                out.append(cand)
    return out


def _find_player(roots):
    """The first frame of the style's own Mario (big first, as the good icons show him)."""
    for root in roots:
        for dp, dn, fn in os.walk(root):
            dn.sort()
            names = {f.lower(): f for f in fn}
            for base in ('mariobig', 'mario', 'mariosmall', 'player', 'stickman'):
                if base + '.png' in names and base + '.sprite' in names:
                    pl = _sprite_frame0(os.path.join(dp, names[base + '.png']), os.path.join(dp, names[base + '.sprite']))
                    if pl is not None and pl.getbbox():
                        return pl
    return None


def _find_background(roots):
    """The style's Overworld far background first (it was the alphabetically first one: AirShip), then any other;
    flat ones (one colour) do not count."""
    from PIL import Image
    found = []
    for root in roots:
        for dp, dn, fn in os.walk(root):
            dn.sort()
            for f in sorted(fn):
                fl = f.lower()
                if fl.endswith('.png') and '@2x' not in fl and fl.startswith('farbackground'):
                    found.append((0 if fl == 'farbackgroundoverworld.png' else 1, os.path.join(dp, f)))
    for _, p in sorted(found):
        try:
            bg = Image.open(p).convert('RGBA')
        except Exception:
            continue
        if bg.width >= 16 and bg.height >= 16 and not _flat(bg):
            return bg
    return None


def _sky_colour(roots):
    for root in roots:
        c = read_theme_settings(root).get('ColorSky')
        if isinstance(c, int) and not isinstance(c, bool) and c & 0xFFFFFF:
            return ((c >> 16) & 255, (c >> 8) & 255, c & 255, 255)
    return (92, 148, 252, 255)  # the SMB sky (ColorSky -9401345 in most styles)


CORE_MARIO = ['Data/Demo 2.1/Resources/Sprite']  # MarioCore's Mario: what the game draws when a style has none


class IconError(ValueError):
    pass


def make_icon(play, g, out_path, size=96):
    """A square icon in one template: the style's Overworld far background (else its sky colour) with its Mario standing
    on it. A style with no Mario of its own uses its BaseTheme's, else MarioCore's (as the game does); Music shows
    MarioCore's Mario. Never a letter placeholder: a pack with no picture raises IconError (Dec 16)."""
    from PIL import Image
    roots = [os.path.join(play, rel) for rel in g.folders if os.path.isdir(os.path.join(play, rel))]
    player = None
    if g.kind == 'costume':  # the costume's own first frame (single files, not folders)
        pngs = [f for f in g.folders if f.lower().endswith('.png') and '@2x' not in f]
        sprites = [f for f in g.folders if f.lower().endswith('.sprite')]
        if pngs and sprites:  # its own layout (CostumeNNN.sprite) first, else the shared Costume.sprite
            own = pngs[0][:-4] + '.sprite'
            player = _sprite_frame0(os.path.join(play, pngs[0]), os.path.join(play, own if own in sprites else sprites[-1]))
    bg = _find_background(roots) if g.kind in ('style', 'core', 'levels') else None
    if player is None and g.kind != 'costume':
        player = _find_player(roots)
        base = next((read_theme_settings(r).get('BaseTheme') for r in roots if read_theme_settings(r).get('BaseTheme')), '')
        if player is None and base:
            player = _find_player(_style_dirs(play, base))
        if player is None:
            player = _find_player([os.path.join(play, p) for p in CORE_MARIO])
    if player is None:
        raise IconError('no player sprite for ' + g.id)
    icon = Image.new('RGBA', (size, size), _sky_colour(roots))
    if bg is not None:
        if min(bg.width, bg.height) > size:
            s = min(bg.width, bg.height)
            bg = bg.crop((0, bg.height - s, s, bg.height)).resize((size, size), Image.BOX)
        else:
            k = max(1, -(-size // min(bg.width, bg.height)))  # integer scale that covers the square
            bg = bg.resize((bg.width * k, bg.height * k), Image.NEAREST)
            bg = bg.crop((0, bg.height - size, size, bg.height))
        icon.alpha_composite(bg)
    player = player.crop(player.getbbox())
    h = max(player.width, player.height)
    if h > size * 0.8:  # big HD frames: whole-number shrink
        d = -(-h // int(size * 0.8))
        player = player.resize((max(1, player.width // d), max(1, player.height // d)), Image.NEAREST)
    else:  # pixel frames: whole-number zoom to about 2/3 of the icon (NSMBW's 25x33 Mario was drawn 1x)
        k = max(1, min(4, round(size * 0.65 / h)))
        player = player.resize((player.width * k, player.height * k), Image.NEAREST)
    icon.alpha_composite(player, ((size - player.width) // 2, size - player.height - size // 10))
    if _flat(icon):
        raise IconError('icon would be one colour: ' + g.id)
    icon.save(out_path, 'PNG', optimize=True)


# ---- one pack ----

def default_description(g):
    """The Packs screen's text for a pack whose folder has none (Anthony: the menus must not look empty)."""
    if g.kind == 'core':
        return ('Shared sounds, music, fonts and the Super Mario Bros. look. Every Mario style uses it, so it downloads '
                'with the first one you install.')
    if g.kind == 'style':
        return 'The %s style: its tiles, backgrounds, enemies, music and sounds for the editor and for play.' % g.name
    if g.kind == 'music':
        return 'Extra songs for the music picker and your levels.'
    if g.kind == 'levels':
        return 'A set of stages to play.'
    return ''


def build(play, g, core_links, args, png_cache, out, console=False, stats=None):
    """Write one pack to `out`. core_links: sha1 of source bytes -> MarioCore path, for this variant (filled while
    MarioCore builds). Returns (manifest, info)."""
    if console:
        import make_3ds_data as m3
    from make_pack import optimize_png
    # The fifth original title card is Anthony's standalone artwork. Verify the play copy
    # before packaging so a new base-game pencil card cannot silently replace it.
    if g.id == 'MarioCore':
        with open(os.path.join(play, 'EditorCard.png'), 'rb') as f:
            editor_card = f.read()
        if hashlib.sha256(editor_card).hexdigest() != '88819eda02ebcca590343f916683bddf67493d8e56e44240e5c9c7cac8aa0ea9':
            raise ValueError('MarioCore needs the original EditorCard.png from the play folder')
    w = PakWriter(out + '.part')
    if g.id == 'MarioCore':
        w.add('ThemePacks/MarioCore/EditorCard.png', 0, editor_card, len(editor_card))
    dropped, links, seen = [], 0, set()
    for rel_folder in g.folders:
        for rel, absp in walk(os.path.join(play, rel_folder), rel_folder):
            if left_out(g.kind, rel):
                continue
            ext = os.path.splitext(rel)[1].lower()
            base = os.path.basename(rel).lower()
            if ext not in KEEP_EXT or base in ('thumbs.db', 'desktop.ini'):
                dropped.append(rel)
                continue
            if console and base.lower().endswith('.mvb3') and not base.lower().endswith('.3ds.mvb3'):
                continue  # live 3D worlds: PC / Android only (Backdrop3D.cpp: the 3DS reads .3ds.mvb3, the Wii none)
            if console and '@2x' in base:
                continue
            if rel.lower() in seen:
                continue
            seen.add(rel.lower())
            data = open(absp, 'rb').read()
            h = hashlib.sha1(data).hexdigest()
            if g.id != 'MarioCore' and h in core_links:
                w.add(rel, 2, core_links[h].encode('utf-8'), 0)
                links += 1
                continue
            if g.id == 'MarioCore':
                core_links.setdefault(h, rel)
            if console and ext == '.png':
                small = m3.logo_1x(absp)
                if small is None:
                    pw, ph = m3.png_size(absp)
                    if pw and m3.shrink_factor(pw, ph) > 1:
                        small = m3.shrunk_png(absp, os.path.join(args.cache, 'shrink'))
                if small is not None:
                    data = small
            if ext == '.png' and not args.no_png_opt:
                data = optimize_png(data, png_cache)
            if stats is not None and g.id != 'MarioCore':
                stats.setdefault(h, []).append((g.id, len(data)))
            if ext in STORE_EXT:
                w.add(rel, 0, data, len(data))
            else:
                z = zlib.compress(data, 9)
                w.add(rel, 1, z, len(data)) if len(z) < len(data) else w.add(rel, 0, data, len(data))
    manifest = {
        'format': 1, 'id': g.id, 'kind': g.kind, 'name': g.name, 'version': pack_version(g.id, args.version),
        'gameVersion': args.game_version, 'styles': g.styles,
        # MarioCore: every style (their art and sounds fall back to it) and every pack that links into it.
        'requires': [] if g.kind == 'core' else ['MarioCore'] if links or g.kind == 'style' else [],
        'credits': g.credits, 'description': g.description or default_description(g),
    }
    if g.id == 'MarioCore':  # the Nintendo notice lives here, never in the base game (TV box test, Dec 16)
        manifest['notice'] = NINTENDO_NOTICE
    icon = os.path.join(args.out, 'icons', g.id + '.png')
    if os.path.isfile(icon):
        manifest['icon'] = 'icon.png'
        ib = open(icon, 'rb').read()
        w.add('ThemePacks/%s/icon.png' % g.id, 0, ib, len(ib))
    mj = json.dumps(manifest, indent=1, ensure_ascii=False).encode('utf-8')
    w.add('ThemePacks/%s/pack.json' % g.id, 0, mj, len(mj))
    w.close()
    os.replace(out + '.part', out)
    return manifest, {'entries': len(w.index), 'links': links, 'dropped': dropped}


def sign_file(path, key_path):
    import ed25519_ref
    seed = bytes.fromhex(open(key_path, encoding='ascii').read().strip())
    data = open(path, 'rb').read()
    sig = ed25519_ref.sign(seed, data)
    pub = ed25519_ref.public_key(seed)
    assert ed25519_ref.verify(pub, data, sig)
    with open(path + '.sig', 'wb') as fh:
        fh.write(sig)
    return pub


def write_json(path, obj):
    with open(path + '.part', 'w', encoding='utf-8', newline='\n') as fh:
        json.dump(obj, fh, indent=1, ensure_ascii=False)
    os.replace(path + '.part', path)


def pak_manifest(path):
    """The pack.json inside a finished pak (reads only the index and that one file), or None."""
    import struct
    try:
        with open(path, 'rb') as fh:
            fh.seek(-32, 2)
            start, ioff, isize = struct.unpack('<QQQ', fh.read(24))
            if fh.read(8) != b'MVRPACK1':
                return None
            fh.seek(ioff)
            idx = fh.read(isize)
            (count,) = struct.unpack_from('<I', idx, 0)
            p = 4
            for _ in range(count):
                (n,) = struct.unpack_from('<H', idx, p)
                name = idx[p + 2:p + 2 + n].decode('utf-8')
                p += 2 + n
                off, stored, raw, method = struct.unpack_from('<QQQB', idx, p)
                p += 25
                if name.startswith('ThemePacks/') and name.endswith('/pack.json'):
                    fh.seek(start + off)
                    blob = fh.read(stored)
                    return json.loads(zlib.decompress(blob) if method == 1 else blob)
    except (OSError, ValueError, struct.error, zlib.error):
        return None
    return None


def write_lists(out, by_id, key=None):
    """packs.json, wii/packs.json and (with a key) their .sig files. A 3DS/Wii build identical to the main file points at
    the main file and its copy in packs/3ds is removed (stored once)."""
    import datetime
    # A UTC timestamp, not just the date: the game refuses a list older than one it already saw (replay check), and
    # ISO text sorts in time order (an old "2026-12-14" list still sorts before "2026-12-14T19:00:00Z").
    today = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
    for p in by_id.values():
        for plat in ('3ds', 'wii'):
            c = (p.get('platforms') or {}).get(plat)
            if c and c.get('sha256') == p.get('sha256') and c.get('urls') != p.get('urls'):
                for u in c['urls']:
                    f = os.path.join(out, *u.split('/'))
                    if u.startswith('packs/3ds/') and os.path.isfile(f) and sha256_file(f) == p['sha256']:
                        os.remove(f)
                c['urls'] = list(p['urls'])
    packs = sorted(by_id.values(), key=lambda p: (p['kind'] != 'core', p['id'].lower()))
    listing_path = os.path.join(out, 'packs.json')
    write_json(listing_path, {'format': 1, 'updated': today, 'kinds': KIND_TABS, 'packs': packs})
    wii = []
    for p in packs:
        c = (p.get('platforms') or {}).get('wii')
        if c:
            q = {k: v for k, v in p.items() if k not in ('platforms', 'sourceBytes')}
            q.update(size=c['size'], sha256=c['sha256'], urls=c['urls'])
            wii.append(q)
    write_json(os.path.join(out, 'wii', 'packs.json'), {'format': 1, 'updated': today, 'platform': 'wii', 'kinds': KIND_TABS, 'packs': wii})
    if key:
        pub = sign_file(listing_path, key)
        sign_file(os.path.join(out, 'wii', 'packs.json'), key)
        print('signed with public key', pub.hex())
    print(f'packs.json: {len(packs)} packs, {len(wii)} on the Wii')
    # upload.txt (review): exactly the files the lists name (the lists, their signatures, every pack build and icon), one
    # path per line relative to `out`. Upload only these: out/packs may also hold costumes not approved yet (no list entry).
    names = ['packs.json', 'wii/packs.json'] + (['packs.json.sig', 'wii/packs.json.sig'] if key else [])
    for p in packs:
        for build in [p] + [c for c in (p.get('platforms') or {}).values() if c]:
            names += [u for u in build.get('urls', []) if '://' not in u]
        if p.get('icon') and '://' not in p['icon']:
            names.append(p['icon'])
    seen = []
    for n in names:
        if n not in seen and os.path.isfile(os.path.join(out, *n.split('/'))):
            seen.append(n)
    with open(os.path.join(out, 'upload.txt'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.writelines(n + '\n' for n in seen)
    print(f'upload.txt: {len(seen)} files (upload only these)')
    return packs


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--play', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--only', nargs='*', default=[])
    ap.add_argument('--skip', nargs='*', default=[], help='leave these pack ids out (e.g. ones waiting for Anthony)')
    ap.add_argument('--base', nargs='*', default=['CandyArcade'])
    ap.add_argument('--version', default='1.0')
    # Link entries (method 2) need a Beta 7 game: an older one would read the link's path as the file. Version.h may
    # still say Beta 6 while Beta 7 is being made.
    ap.add_argument('--game-version', default='1.0 Beta 7')
    ap.add_argument('--resume', action='store_true', help='keep pack files a stopped run already finished (their own pack.json)')
    ap.add_argument('--console', action='store_true', help='also build the shrunk 3DS / Wii packs (packs/3ds/)')
    ap.add_argument('--wii-max-mb', type=float, default=88.0, help='console packs bigger than this are not offered on the Wii')
    ap.add_argument('--sign', help='ed25519 key file (64 hex chars, the 32-byte seed): writes packs.json.sig and wii/packs.json.sig')
    ap.add_argument('--no-png-opt', action='store_true')
    ap.add_argument('--stages', action='store_true', help='also build the stage packs (normally they go to the levels server)')
    ap.add_argument('--cache', help='cache folder (default <out>/.cache); keep it outside the upload folder')
    ap.add_argument('--dry-run', action='store_true', help='list the packs and their folders, write nothing')
    ap.add_argument('--finalize', action='store_true', help='only rewrite (and sign) the lists from the packs.json already in --out')
    ap.add_argument('--icons-only', action='store_true', help='only redraw icons/ (not costumes) and rewrite + sign the lists; '
                    'pack files stay as they are')
    ap.add_argument('--review-sheet', metavar='DIR', help='only draw the numbered sheets of costumes waiting for approval')
    args = ap.parse_args()
    approved = approved_costumes()
    if args.finalize:
        by_id = {p['id']: p for p in json.load(open(os.path.join(args.out, 'packs.json'), encoding='utf-8'))['packs']}
        for pid in [k for k, p in by_id.items() if p.get('kind') == 'costume' and not costume_ok(k, p.get('credits'), approved)]:
            print('not approved, left out of the list:', pid)
            del by_id[pid]
        write_lists(args.out, by_id, args.sign)
        return
    groups = plan_groups(args.play, set(args.base), args.stages)
    if args.icons_only:
        os.makedirs(os.path.join(args.out, 'icons'), exist_ok=True)
        by_id = {p['id']: p for p in json.load(open(os.path.join(args.out, 'packs.json'), encoding='utf-8'))['packs']}
        n = 0
        for g in groups:
            if g.kind != 'costume' and g.id in by_id:
                make_icon(args.play, g, os.path.join(args.out, 'icons', g.id + '.png'))
                by_id[g.id]['icon'] = 'icons/%s.png' % g.id
                n += 1
        print(n, 'icons drawn')
        write_lists(args.out, by_id, args.sign)
        return
    if args.review_sheet:
        sheets, n = write_review_sheets(args.play, groups, approved, args.review_sheet)
        print(n, 'costumes waiting;', len(sheets), 'sheet(s) in', args.review_sheet)
        return
    if args.dry_run:
        for g in groups:
            print(f'{g.id:24s} {g.kind:6s} {len(g.folders):2d} folder(s)  {", ".join(g.folders)[:150]}')
        return
    for sub in ('packs', 'packs/3ds', 'icons', 'wii'):
        os.makedirs(os.path.join(args.out, sub), exist_ok=True)
    # The base game's Ours keeps only Tomataro: every Ours costume file now in a costume pack is left out of the release
    # (make_release.ps1 reads this list).
    ours_out = sorted(f for g in groups if g.kind == 'costume' for f in g.folders
                      if f.startswith('Ours/') and os.path.splitext(os.path.basename(f))[0] not in BASE_COSTUMES)
    ours_out += sorted(f for g in groups if g.kind == 'icons' for f in g.folders)  # icon set folders: downloads
    with open(os.path.join(args.out, 'base_leave_out.txt'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('# Ours files that ship as costume packs, not in the base game (Tomataro stays)\n')
        fh.writelines(f + '\n' for f in ours_out)
    args.cache = args.cache or os.path.join(args.out, '.cache')
    png_cache = os.path.join(args.cache, 'png')
    listing_path = os.path.join(args.out, 'packs.json')
    old = {}
    if os.path.isfile(listing_path):
        try:
            old = {p['id']: p for p in json.load(open(listing_path, encoding='utf-8')).get('packs', [])}
        except Exception:
            pass
    ordered = groups
    variants = [False, True] if args.console else [False]
    core_links = {False: {}, True: {}}
    stats, report = {}, []
    for g in ordered:
        write = (not args.only or g.id in args.only) and g.id not in args.skip
        if g.id != 'MarioCore' and not write:
            continue
        if g.kind == 'costume' and not costume_ok(g.id, g.credits, approved):
            if old.pop(g.id, None) is not None:
                print('not approved, taken off the list:', g.id)
            continue
        icon = os.path.join(args.out, 'icons', g.id + '.png')
        if write and not os.path.isfile(icon):
            make_icon(args.play, g, icon)  # IconError stops the run: no pack without a real icon
        entry = dict(old.get(g.id, {}))
        name = '%s-%s.mvrpack' % (g.id, pack_version(g.id, args.version))
        for console in variants:
            out = os.path.join(args.out, 'packs', '3ds' if console else '', name)
            if not write:  # MarioCore only to fill core_links: reuse the built file's index is not enough, so rebuild to a temp
                out = os.path.join(args.cache, 'tmp_' + ('3ds_' if console else '') + name)
            if args.resume and write and os.path.isfile(out) and pak_manifest(out):
                man, info = pak_manifest(out), {'links': 0, 'dropped': []}  # finished by a stopped run (written as .part, then renamed)
            else:
                man, info = build(args.play, g, core_links[console], args, png_cache, out, console,
                                  stats if not console else None)
            if not write:
                os.remove(out)
                continue
            size, sha = os.path.getsize(out), sha256_file(out)
            if not console:
                before = folder_bytes(args.play, g.folders, g.kind)
                entry = {k: man[k] for k in ('id', 'kind', 'name', 'version', 'gameVersion', 'requires', 'styles', 'credits', 'description')}
                entry.update(size=size, sha256=sha, urls=['packs/' + name], sourceBytes=before)
                if os.path.isfile(icon):
                    entry['icon'] = 'icons/%s.png' % g.id
                report.append((g.id, before, size, info['links'], len(info['dropped'])))
                print(f'{g.id:24s} {before / 1e6:9.1f} MB -> {size / 1e6:8.1f} MB  ({info["links"]} links, {len(info["dropped"])} non-game files out)', flush=True)
            else:
                c = {'size': size, 'sha256': sha, 'urls': ['packs/3ds/' + name]}
                if sha == entry.get('sha256'):  # nothing to shrink: the console takes the very same file (stored once)
                    os.remove(out)
                    c['urls'] = list(entry['urls'])
                entry['platforms'] = {'3ds': c, 'wii': c if size <= args.wii_max_mb * 1e6 else None}
                print(f'{"":24s} 3DS/Wii build {size / 1e6:8.1f} MB', flush=True)
        if write:
            old[g.id] = entry
    write_lists(args.out, old, args.sign)
    tb, ta = sum(r[1] for r in report), sum(r[2] for r in report)
    print(f'Built this run: {tb / 1e9:.2f} GB of files -> {ta / 1e9:.2f} GB of packs')

if __name__ == '__main__':
    main()
