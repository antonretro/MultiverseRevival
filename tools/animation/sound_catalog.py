"""Writes SOUNDS.md: every voice line, every downloaded sound, every game sound effect, and which video uses what.
Run after adding/sorting sounds or making a video:  python -I tools/animation/sound_catalog.py
(The audio itself is git-ignored; this catalog of names is not.)"""
import hashlib, importlib, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, 'episodes'), os.path.join(HERE, 'shorts'), HERE]
from mvanim import assets as A, core as C, render as R

VOICES = os.path.join(HERE, 'art', 'sfx', 'voices')
LIBRARY = os.path.join(HERE, 'art', 'source', 'sounds')   # (+ subfolders, e.g. verity/)
OUT = os.path.join(HERE, 'SOUNDS.md')
VIDEOS = [('Ep 1', 'ep01_every_jump', False), ('Ep 2', 'ep02_gary_jumps', False), ('Ep 3', 'ep03_noob', False),
          ('Ep 4', 'ep04_mario_vs_luigi', False), ('Ep 5', 'ep05_verity', False),
          ('Short 1', 's01_coin_bigger', None), ('Short 2', 's02_ten_games', None), ('Short 3', 's03_luigi_powerup', None),
          ('Short 4', 's04_goomba_eats', None), ('Short 5', 's05_roblox_obby', None), ('Short 6', 's06_mario_vs_luigi', None),
          ('Short 7', 's07_cant_touch_red', None), ('Short 8', 's08_every_pipe', None)]

# What the cryptically named downloads are. Fill in "?" after listening.
NOTES = {
    '2021-05-12-22-22-48.mp3': '?', '30_e6zdu9M.mp3': '?', 'bank_00_instr_0026_snd_0000.mp3': '? (ripped game bank)',
    'miss_2G4oN9I.mp3': '? (miss / fail sound)', 'tmpcoj3v_01.mp3': '?', 'tmpinha06b0.mp3': '?', 'toolur_jbdngw-1.mp3': '?',
    'wmplayer-2015-02-02-21-02-27-78-audio-extractor.mp3': '?', 'oaaahhhhhhoohh.mp3': 'long cry / wail',
    'schwop.mp3': 'swoosh', 'luigi-says.mp3': 'Luigi line (?)', 'bruh-meme-sound-effect_fkWbEqi.mp3': 'bruh meme',
    'eh-luigi.mp3': "Hotel Mario: 'Nice of the princess to invite us over for a picnic, eh Luigi?' (4.2 s) - NOT a 'huh'",
}
NOT_FOR_VIDEOS = {'wario-so-we-have-all-of-franks-information.mp3': 'other YouTuber edit - skip'}


HOTEL = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), 'HotelMario-Decomp', 'extracted_audio')
# Speakers of the famous intro (the rest of the transcripts are automatic: speaker unknown, wording may be off).
HOTEL_SPEAKER = {'intro_cartoon_01': 'Mario', 'intro_cartoon_02': 'Luigi', 'intro_cartoon_03': 'Mario',
                 'intro_cartoon_04': 'Mario', 'intro_cartoon_05': 'Bowser', 'intro_cartoon_06': 'Bowser',
                 'intro_cartoon_07': 'Bowser', 'intro_cartoon_08': 'Bowser', 'intro_cartoon_09': 'Mario',
                 'intro_cartoon_10': 'Luigi', 'intro_cartoon_11': 'Mario'}


def hotel_mario():
    """Hotel Mario (CD-i) audio extracted by the HotelMario-Decomp project (git-ignored there too)."""
    if not os.path.isdir(HOTEL):
        return []
    L = ['', '## Hotel Mario (CD-i) audio', '',
         f'Folder: `{HOTEL}` (from Anthony\'s own disc, extracted by HotelMario-Decomp). Not copied into the kit yet:',
         'copy a clip into `art/sfx/voices/<Who>/` to use it. Transcripts are automatic - speaker "?" = not confirmed.', '',
         '### Voice lines (`voices/lines/`)', '', '| File | Speaker | Says |', '|---|---|---|']
    txt = os.path.join(HOTEL, 'voices', 'lines.txt')
    for row in open(txt, encoding='utf-8').read().splitlines() if os.path.exists(txt) else []:
        if row.startswith('==') or '.wav' not in row:
            continue
        f, rest = row.split('.wav', 1)
        says = rest.split(']', 1)[-1].strip()
        key = f[:len('intro_cartoon_01')] if f.startswith('intro_cartoon') else f
        L.append(f'| {f}.wav | {HOTEL_SPEAKER.get(key, "?")} | {says} |')
    L += ['', 'Whole cutscenes (uncut) are in `voices/` itself; `sfx/animation_blip.wav` is the only sound effect '
          '(a 0.1 s blip).', '', '### Music (`music/`)',
          'Each hotel has 4 music channels (ch12-ch15) that are DIFFERENT tunes (floor themes), checked by comparing them;',
          'only Morton\'s ch13 and ch15 are near-identical.', '', '| File | Length |', '|---|---|']
    md = os.path.join(HOTEL, 'music')
    for f in sorted(os.listdir(md)) if os.path.isdir(md) else []:
        L.append(f'| {f} | {dur(os.path.join(md, f))} |')
    return L


def md5(p):
    with open(p, 'rb') as f:
        return hashlib.md5(f.read()).hexdigest()


def dur(p):
    try:
        return f'{R.duration(p):.1f}s'
    except Exception:
        return '?'


def main():
    lib = sorted(f for f in os.listdir(LIBRARY) if f.lower().endswith(('.mp3', '.wav', '.ogg'))) if os.path.isdir(LIBRARY) else []
    lib_hash = {md5(os.path.join(LIBRARY, f)): f for f in lib}
    triggers = {}
    for text, line in C.BUBBLE_VOICE.items():
        triggers.setdefault(line, []).append(text)

    # which video uses which file / game sound
    used, sfx_names = {}, {}
    for label, mod, arg in VIDEOS:
        m = importlib.import_module(mod)
        ep = m.build() if arg is None else m.build(arg)
        ep = ep[0] if isinstance(ep, tuple) else ep
        paths = [s[1] for s in ep.sounds] + [p for t, w, p, v in ep.speech if ep.on_camera(w, t + 0.05)]
        for p in paths:
            used.setdefault(os.path.normcase(os.path.abspath(p)), set()).add(label)
            if 'blip_cache' not in p and 'voices' not in p:
                sfx_names.setdefault(os.path.basename(os.path.dirname(os.path.dirname(p))) + ' / ' + os.path.basename(p), set()).add(label)

    def users(p):
        return ', '.join(sorted(used.get(os.path.normcase(os.path.abspath(p)), []))) or '-'

    L = ['# Multiverse Mayhem sound catalog', '',
         '_Generated by `sound_catalog.py` - re-run it after adding sounds or videos. Audio files are git-ignored._', '',
         '**Folders**',
         f'- Voice lines the kit plays: `{VOICES}`',
         f'- Everything Anthony downloaded (the library): `{LIBRARY}`',
         '- Game sound effects: each style\'s own `Sound` folder in Mario Multiverse (`ep.sfx` picks the style on screen)', '',
         '## Voice lines (art/sfx/voices/<Who>/<line>.mp3)',
         'Takes (`yahoo2.mp3`) rotate. A bubble with a trigger text plays the line; no clip -> synthesized blip.', '',
         '| Who | Line | File | Length | From download | Bubble texts | Used in |', '|---|---|---|---|---|---|---|']
    assigned = {}
    for who in sorted(os.listdir(VOICES)) if os.path.isdir(VOICES) else []:
        d = os.path.join(VOICES, who)
        if not os.path.isdir(d):
            continue
        files = sorted(f for f in os.listdir(d) if f.lower().endswith(('.mp3', '.wav', '.ogg')))
        if not files:
            L.append(f'| {who} | - | (none yet: blips) | | | | |')
        for f in files:
            p = os.path.join(d, f)
            line = os.path.splitext(f)[0].rstrip('0123456789').rstrip('_-')
            src = lib_hash.get(md5(p), '?')
            if src != '?':
                assigned.setdefault(src, []).append(f'{who}/{f}')
            L.append(f'| {who} | {line} | {f} | {dur(p)} | {src} | {", ".join(triggers.get(line, [])) or "-"} | {users(p)} |')
    L += ['', '## Downloaded library (art/source/sounds)', '',
          '| File | Length | What it is / assigned to |', '|---|---|---|']
    for f in lib:
        what = ', '.join('voice ' + a for a in assigned.get(f, [])) or NOT_FOR_VIDEOS.get(f) or NOTES.get(f) or 'unused'
        L.append(f'| {f} | {dur(os.path.join(LIBRARY, f))} | {what} |')
    L += ['', '## Game sound effects used (style / file -> videos)', '',
          '| Style / sound | Used in |', '|---|---|']
    for k in sorted(sfx_names):
        L.append(f'| {k} | {", ".join(sorted(sfx_names[k]))} |')
    L += hotel_mario()
    with open(OUT, 'w', encoding='utf-8') as fh:
        fh.write('\n'.join(L) + '\n')
    print(OUT, f'{len(lib)} library files, {sum(1 for x in L if x.startswith("| ") )} rows')


if __name__ == '__main__':
    main()
