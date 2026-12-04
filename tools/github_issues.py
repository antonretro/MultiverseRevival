"""Open GitHub issues for the known bugs (from docs/ANTHONY_BUGS.md) so contributors can pick them up.

Usage: python -I tools/github_issues.py [--dry-run]
Needs the GitHub CLI (gh) logged in. Skips an issue whose title already exists.
"""
import json
import subprocess
import sys

REPO = 'antonretro/MultiverseRevival'
PROOF = ('\n\n**Done means:** an in-game screenshot of the fix in the pull request. '
         'Behaviour should match Mario Multiverse Demo 2.1.')

LABELS = {
    'bug': 'd73a4a', 'help wanted': '008672', 'good first issue': '7057ff',
    'style: SMW': 'fbca04', 'style: HD (NSMB)': '1d76db', 'editor': 'c5def5', 'physics': 'f9d0c4', 'ui': 'bfdadc',
}

# (title, body, labels)
ISSUES = [
    ('Player hitbox should come from each style\'s own sprite',
     'The player hitbox is bigger than the sprite (very visible in the SMW style). Each style x character (Mario, Luigi, '
     'Blue Toad, Yellow Toad) x form (small, big, fire, ...) needs its own box, taken from that sprite\'s visible pixels '
     'or the original game\'s box, never one shared box. Turn on Options > Show hitboxes (F3) to see it.',
     ['bug', 'physics']),
    ('SMW style: Bob-omb and Galoomba walk backwards',
     'In the SMW style, Bob-ombs (type 3022) and Galoombas face away from the direction they walk. Probably the SMW enemy '
     'sheets face the other way from the other styles: check every SMW enemy\'s flip rule.',
     ['bug', 'style: SMW', 'good first issue']),
    ('SMW style: Super Star drawn upside down while bouncing', 'The bouncing Super Star shows two points up, one down.',
     ['bug', 'style: SMW', 'good first issue']),
    ('SMW style: HUD icons overlap (hearts mode)',
     'With hearts on (e.g. playing Blue Toad), the red/white power-up icon overlaps the character face and the lives '
     'counter at the top left.', ['bug', 'style: SMW', 'ui']),
    ('Ability cards: some have no picture, names cut off with "..."',
     'Some ability cards (Ground Pound, Wall Jump, ...) show no picture although the art exists in AbilityFlag.png (a lookup '
     'bug). Card names are cut off with "...": show the full name (smaller font or two lines). Check every card.',
     ['bug', 'ui', 'good first issue']),
    ('Crates: standing on or pushing a crate makes the player jerk',
     'Standing on or pushing a crate (6065) makes the player jerk and jump oddly; the run animation plays super fast while '
     'blocked by a crate.', ['bug', 'physics']),
    ('Crates should float in water', 'Check Demo 2.1: crates appear to float in water there; Revival sinks them.', ['bug', 'physics']),
    ('Ice-frozen enemies should float in water; timer freeze must differ from ice freeze',
     'An enemy turned into an ice block by an ice ball should float in water (as in Demo 2.1). The stopwatch/timer freeze '
     'must look and act differently from the ice freeze.', ['bug', 'physics']),
    ('Picking Toad as the character plays as Mario',
     'Choosing Toad sometimes plays as Mario. The choice must work, or the level must clearly say it locks the character.',
     ['bug']),
    ('Custom enemy sprites: origin point wrong / flipped',
     'Custom enemy art (type 3068, levels made with custom sprites) is drawn shifted: the picture sits partly inside the '
     'blocks. Compare with Demo 2.1\'s custom-sprite origin/pivot rule (PixelArtMetaEnemy).', ['bug']),
    ('Koopas don\'t turn around at walls', 'Walking Koopas should turn at walls like Goombas do.', ['bug', 'good first issue']),
    ('Kicked shells should hit blocks', 'A kicked shell should break bricks / hit ? blocks it runs into (SMB3 rule).', ['bug']),
    ('Solid tile 1027 sub type 1 is invisible in the NSMBU airship theme',
     'Solid #1027 SubType 1 (4x4) draws invisible in the NSMBU-style airship theme, while other sub types draw fine.',
     ['bug', 'style: HD (NSMB)']),
    ('HD styles: objects still drawn with 8-bit art',
     'In the HD styles (NSMBWii, NSMBU, ...) some objects still use the 8-bit art: Marimba Block, Sign, Ice Bro / '
     'Boomerang Bro, and others. Sweep every object and use the style\'s own art where it exists.',
     ['bug', 'style: HD (NSMB)', 'help wanted']),
    ('NSMBWii: airship theme plays the overworld music', 'The airship theme should play its own music.', ['bug', 'style: HD (NSMB)', 'good first issue']),
    ('Coins animate at the wrong speed in some styles', 'Coins spin at the wrong speed in NSMBWii. Check every style.', ['bug', 'good first issue']),
    ('Theme picker is slow', 'Opening / scrolling the editor\'s theme picker lags.', ['bug', 'editor']),
    ('Zoomed out, the UI covers the right and bottom edges of the level',
     'In the editor and in play, zoomed out, the last few pixels of the level hide under the UI, so you can\'t see the end '
     'of the level.', ['bug', 'editor', 'ui']),
    ('Editor panels: moving / docking is glitchy',
     'Moving and docking editor panels is glitchy and janky. Needs a proper pass on the dock/drag code, not patches.',
     ['bug', 'editor', 'help wanted']),
    ('Level intro card: Left/Right labels bleed out of the pill',
     'On the level intro card the Left/Right labels under the character arrows grow past the dark pill. Centre them under '
     'the arrows and size the pill to fit (game/states/MenuScreens.cpp, intro card).', ['bug', 'ui', 'good first issue']),
    ('Mario header font: use it for all big display text',
     'When Options > Font is Mario, also use it for the level intro title, stage pack / Adventure titles, COURSE CLEAR / '
     'GAME OVER / PAUSE / TIME UP and menu headers. kit::headline (engine/ui/Kit.cpp) always uses the pixel font: also use '
     'displayText when fonts.customDisplay is set. Not for buttons, lists, editor UI or the HUD.', ['ui']),
    ('UI scale slider should not change the in-game HUD',
     'Options > UI scale should only scale menus and screens. The HUD (lives, score, coins, time) stays at the original '
     'game\'s size.', ['bug', 'ui']),
    ('Online level asks for a missing style pack (Construct SMB1 + Boneyard)',
     'An online level that uses a community style pack plays as plain SMB1 when the pack is missing. Load / fetch the pack.',
     ['bug']),
    ('? blocks don\'t spawn enemies or Kuribo\'s Shoe placed inside them',
     'Enemies or Kuribo\'s Shoe (8004) placed inside a ? block should pop out when the block is hit.', ['bug']),
    ('Bill Blasters need gravity', 'Bill Blasters (1018) should fall and ride on moving platforms.', ['bug', 'physics']),
    ('SMB3 style: "Back to editor" label covers the item-card boxes',
     'In test play with the SMB3 style, the "Back to editor" label covers the 3 item-card boxes in the HUD.', ['bug', 'ui', 'good first issue']),
]


def gh(*args, check=True):
    return subprocess.run(['gh', *args], capture_output=True, text=True, check=check, encoding='utf-8')


def main():
    dry = '--dry-run' in sys.argv
    if dry:
        for t, _, l in ISSUES:
            print(f'{t}  {l}')
        print(len(ISSUES), 'issues')
        return
    for name, color in LABELS.items():
        gh('label', 'create', name, '--repo', REPO, '--color', color, '--force', check=False)
    have = {i['title'] for i in json.loads(gh('issue', 'list', '--repo', REPO, '--state', 'all', '--limit', '500',
                                              '--json', 'title').stdout)}
    for title, body, labels in ISSUES:
        if title in have:
            print('exists:', title)
            continue
        r = gh('issue', 'create', '--repo', REPO, '--title', title, '--body', body + PROOF, '--label', ','.join(labels))
        print(r.stdout.strip())


if __name__ == '__main__':
    main()
