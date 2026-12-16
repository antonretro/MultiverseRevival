"""Beta 7 base game data: a play folder with NO Nintendo assets, for tools/make_release.ps1 -Base (and for testing).

Writes <out>/ (a new or empty folder):
  data_folders.txt                 "Base"
  Base/Resources/GameThemes/CandyArcade      the default style (Gato), from the play folder's v7.8 data
  Base/Resources/Map/CandyNights             Abacta's 28-stage pack, built in (Anthony, Dec 14: "It is our core theme")
  Base/Resources/BGM/                        neoarc's menu songs (Title, CharacterSelect, StageList, CreditsMenu) + our 47
                                             songs/jingles with their .bgm loop files (tools/audio/make_base_audio.py)
  Base/Resources/Sound/                      our 129 sound effects
  Base/Resources/Soundfont/default.SF2       our NES soundfont (tools/audio/make_sf2.py)
  Ours/                                      the repo's data/ours as git has it (never Nintendo art) + the OFL world fonts,
                                             minus the files that ship as packs (base_leave_out.txt of make_theme_packs.py)

  python -I tools/make_base_data.py --play "%USERPROFILE%\\Downloads\\Multiverse Revival" --out E:\\mvr_base_play
         [--audio E:\\mvr_audio] [--leave-out E:\\mvr_themes_test\\base_leave_out.txt]
"""
import argparse
import os
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NEOARC_MENU_SONGS = ['Title.ogg', 'Title.bgm', 'CharacterSelect.ogg', 'CharacterSelect.bgm', 'StageList.ogg',
                     'StageList.bgm', 'CreditsMenu.mp3', 'CreditsMenu.bgm']


# CandyArcade (Gato's fan style) carries MarioArcade's Toad and Yellow Toad sheets pixel for pixel (Nintendo art; the base
# audit, tools/check_base_release.py, found them Dec 16). Left out: without its own ToadSmall sheet the style offers no
# Toad (LevelViewer heroLifts: ownArt("ToadSmall")), Gato and the style's own heroes stay.
CANDY_NINTENDO_COPIES = {'sprite/toadsmall.png', 'sprite/toadsmall.sprite', 'sprite/toadsmallmask.png',
                         'sprite/yellowtoadsmall.png', 'sprite/yellowtoadsmall.sprite', 'sprite/yellowtoadsmallmask.png'}


def copy_tree(src, dst, counts, skip=frozenset()):
    if not os.path.isdir(src):
        sys.exit(f'missing: {src}')
    for dp, dn, fn in os.walk(src):
        dn.sort()
        for f in sorted(fn):
            s = os.path.join(dp, f)
            if os.path.relpath(s, src).replace('\\', '/').lower() in skip:
                continue
            d = os.path.join(dst, os.path.relpath(s, src))
            os.makedirs(os.path.dirname(d), exist_ok=True)
            shutil.copy2(s, d)
            counts[0] += 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--play', required=True, help='the play folder (has Data/v7.8 and Data/Demo 2.1)')
    ap.add_argument('--out', required=True)
    ap.add_argument('--audio', default='E:/mvr_audio', help='make_base_audio.py output (base/Resources + default.SF2)')
    ap.add_argument('--leave-out', help="make_theme_packs.py's base_leave_out.txt (Ours files that are packs)")
    a = ap.parse_args()
    if os.path.isdir(a.out) and os.listdir(a.out):
        sys.exit(f'{a.out} is not empty (nothing is ever overwritten): pick a new folder')
    base = os.path.join(a.out, 'Base', 'Resources')
    v78 = os.path.join(a.play, 'Data', 'v7.8', 'Resources')
    n = [0]
    copy_tree(os.path.join(v78, 'GameThemes', 'CandyArcade'), os.path.join(base, 'GameThemes', 'CandyArcade'), n,
              CANDY_NINTENDO_COPIES)
    copy_tree(os.path.join(v78, 'Map', 'CandyNights'), os.path.join(base, 'Map', 'CandyNights'), n)
    copy_tree(os.path.join(a.audio, 'base', 'Resources'), base, n)  # Sound/ + BGM/ (ours)
    bgm21 = os.path.join(a.play, 'Data', 'Demo 2.1', 'Resources', 'BGM')
    for f in NEOARC_MENU_SONGS:
        if os.path.isfile(os.path.join(bgm21, f)):
            shutil.copy2(os.path.join(bgm21, f), os.path.join(base, 'BGM', f))
            n[0] += 1
        elif not f.endswith('.bgm'):
            sys.exit(f'missing neoarc menu song: {f}')
    sf2 = os.path.join(a.audio, 'default.SF2')
    if not os.path.isfile(sf2):
        sys.exit(f'missing {sf2} (tools/audio/make_sf2.py)')
    os.makedirs(os.path.join(base, 'Soundfont'), exist_ok=True)
    shutil.copy2(sf2, os.path.join(base, 'Soundfont', 'default.SF2'))
    n[0] += 1
    # Ours: only what git tracks (Nintendo-derived files are never in git) + the OFL world fonts (git-ignored).
    leave = set()
    if a.leave_out:
        with open(a.leave_out, encoding='utf-8') as fh:
            leave = {ln.strip().replace('\\', '/').lower() for ln in fh if ln.strip() and not ln.startswith('#')}
    tracked = subprocess.run(['git', '-C', REPO, 'ls-files', '-z', 'data/ours'], capture_output=True, check=True).stdout
    rels = [p.decode('utf-8')[len('data/ours/'):] for p in tracked.split(b'\0') if p]
    font = os.path.join(REPO, 'data', 'ours', 'Resources', 'Font')
    for dp, dn, fn in os.walk(font):
        rels += [os.path.relpath(os.path.join(dp, f), os.path.join(REPO, 'data', 'ours')).replace('\\', '/') for f in fn]
    # Our own audio git ignores (*.ogg / *.wav): the Stickman style's music + sounds (tools/audio/stickman), from the play
    # folder's Ours. Nothing else is taken from there (its WorldMap/Art and ability cards are Nintendo-derived).
    play_ours = os.path.join(a.play, 'Ours')
    extra = {}
    for sub in ('Resources/GameThemes/Stickman/BGM', 'Resources/GameThemes/Stickman/Sound'):
        d0 = os.path.join(play_ours, sub)
        for f in sorted(os.listdir(d0)) if os.path.isdir(d0) else []:
            r = sub + '/' + f
            if r not in rels and os.path.isfile(os.path.join(d0, f)):
                rels.append(r)
                extra[r] = os.path.join(d0, f)
    ours_n = 0
    for r in sorted(set(rels)):
        if ('ours/' + r).lower() in leave:
            continue
        s = extra.get(r) or os.path.join(REPO, 'data', 'ours', r)
        if not os.path.isfile(s):
            continue
        d = os.path.join(a.out, 'Ours', r)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copy2(s, d)
        ours_n += 1
    # The play folder's list (Data/Demo 2.1, Data/v7.8 ...), then Base: none of those Data folders ship, but a Theme
    # Pack that holds one (MarioCore: Data/Demo 2.1, SMB3: Data/v7.8 ...) mounts it there, and the game skips the rest
    # quietly (LaunchArgs.cpp). "# packs-fill" tells make_pack.py the missing ones are expected.
    listed = []
    with open(os.path.join(a.play, 'data_folders.txt'), encoding='utf-8-sig') as fh:
        for ln in fh:
            ln = ln.strip().replace('\\', '/')
            if ln and not ln.startswith('#') and ln not in ('Base', 'Ours'):
                listed.append(ln)
    with open(os.path.join(a.out, 'data_folders.txt'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('# Beta 7 base game: no Nintendo data. Styles, costumes and icons are Theme Packs (ThemePacks/).\n'
                 '# packs-fill: the Data folders below come from installed Theme Packs; missing ones are skipped.\n')
        fh.writelines(f + '\n' for f in listed + ['Base'])
    print(f'base data: {n[0]} files in Base, {ours_n} in Ours ({len(leave)} pack files left out) -> {a.out}')


if __name__ == '__main__':
    main()
