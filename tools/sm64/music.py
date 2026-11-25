"""Super Mario 64 background music from the user's own US ROM, rendered to looping OGG files for the music library.

Our own player for the game's .m64 sequence format, written from the decomp's src/audio (US paths): seqplayer.c
(sequence / channel / layer scripts), playback.c (note pools, note allocation and stealing, decay / release),
effects.c (US ADSR in s16 steps, vibrato, portamento, sequence fades), heap.c (tempo: TATUMS_PER_BEAT 48,
gTempoInternalToExternal 14360 at 4 audio updates per frame) and data.c (note frequencies, pan law, short-note
tables). Samples, tunings, envelopes and drums come from sound.py (ctl / tbl banks, VADPCM). Nothing is copied
from the ROM into git: renders go to tools/sm64/cache/music/ (git-ignored) and the play copy's Music folder.

    python -I tools/sm64/music.py render [names...]      # e.g. 03_level_grass, or all songs
    python -I tools/sm64/music.py install [--live DIR]   # render if needed, then write Music/Super Mario 64

How it plays: one audio update = 1/240 s (32000 Hz / 133.3 samples). Each update the sequence player adds its tempo
(bpm x 48) to an accumulator and runs one tick of the scripts when it passes 14360 (seqplayer.c), then the channels
set each layer's note frequency / velocity / pan (effects.c), then every note runs its ADSR and is recorded
(playback.c process_notes). The recorded per-update frequency and gain of each note are then resampled from the
instrument's decoded sample (linear interpolation, gain ramped across the update like the N64 envelope mixer).
Velocity = vel^2 x channel volume x fade volume x (ADSR x 4.3498e-5)^2, pan = cos/sin law of gDefaultPanVolume.
Reverb: one feedback delay per the US session preset 0 (0x0C00 samples, gain 0x2FFF), fed by each channel's
chan_setreverb send (approximate: the N64 resamples and filters its reverb ring buffer).

Loops: the song loops where the sequence script jumps backwards (seq_jump to an earlier address). The render runs
the intro, the first pass and a second pass; LoopBegin / LoopEnd mark the second pass so the notes that ring over
the jump are in the file at the loop start (the seam is the game's own continuation). Songs whose script ends
(jingles) play once and stop when the last note has decayed.
"""
import argparse, json, math, os, struct, subprocess, sys
from functools import lru_cache
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rom      # noqa: E402
import sound    # noqa: E402

CACHE = os.path.join(HERE, 'cache', 'music')
LIVE = os.path.join(os.environ.get('USERPROFILE', ''), 'Downloads', 'Multiverse Revival')
GAME = 'Super Mario 64'
COMPOSER = 'Koji Kondo'

RATE = 32000                       # synthesis rate (the N64's)
OUT_RATE = 44100                   # OGG rate (as tools/music/rip_smw_hack.py)
UPDATES_PER_SEC = 240              # gAudioUpdatesPerFrame (533 samples / 160 + 1 = 4) x 60 frames
SPU = RATE / UPDATES_PER_SEC
TEMPO_INTERNAL = int(4 * 2880000.0 / 48 / 16.713)   # heap.c US: 14360
TEMPO_SCALE = 48                   # internal.h US: tempo is tatums per minute
MAX_NOTES = 16                     # gAudioSessionPresets[].maxSimultaneousNotes (US level presets)
REVERB_WINDOW, REVERB_GAIN = 0x0C00, 0x2FFF / 0x8000   # session preset 0
# external.c sMusicDynamics: in Hazy Maze Cave (and WDW) channels 3 and 8 are alternatives the game cross-fades by
# Mario's position; the level's default (dynamic 3) has channel 8 at volume 0. Other dynamic songs (Dire, Dire Docks,
# Big Boo's Haunt) are rendered with every channel on, as in their fullest in-game mix.
MUTED_CHANNELS = {'0C_level_underground': 0x0100}

# Sequence name -> library title (well-known English names; None = not installed).
TITLES = {
    '01_cutscene_collect_star': 'Course Clear',
    '02_menu_title_screen': 'Title Theme',
    '03_level_grass': 'Bob-omb Battlefield',
    '04_level_inside_castle': 'Inside the Castle Walls',
    '05_level_water': 'Dire, Dire Docks',
    '06_level_hot': 'Lethal Lava Land',
    '07_level_boss_koopa': "Koopa's Theme",
    '08_level_snow': 'Cool, Cool Mountain',
    '09_level_slide': 'Slider',
    '0A_level_spooky': "Big Boo's Haunt",
    '0B_event_piranha_plant': "Piranha Plant's Lullaby",
    '0C_level_underground': 'Hazy Maze Cave',
    '0D_menu_star_select': 'Star Select',
    '0E_event_powerup': 'Powerful Mario',
    '0F_event_metal_cap': 'Metallic Mario',
    '10_event_koopa_message': "Koopa's Message",
    '11_level_koopa_road': "Koopa's Road",
    '12_event_high_score': 'High Score',
    '13_event_merry_go_round': 'Merry-Go-Round',
    '14_event_race': 'Race Fanfare',
    '15_cutscene_star_spawn': 'Power Star',
    '16_event_boss': 'Stage Boss',
    '17_cutscene_collect_key': 'Key Get',
    '18_event_endless_stairs': 'Endless Stairs',
    '19_level_boss_koopa_final': 'Ultimate Koopa',
    '1A_cutscene_credits': 'Staff Roll',
    '1B_event_solve_puzzle': 'Puzzle Solved',
    '1C_event_toad_message': "Toad's Message",
    '1D_event_peach_message': "Peach's Message",
    '1E_cutscene_intro': 'Opening',
    '1F_cutscene_victory': 'Ultimate Koopa Clear',
    '20_cutscene_ending': 'Ending',
    '22_cutscene_lakitu': 'Lakitu',
}

# ------------------------------------------------------------------------------------------------- data.c tables
NOTE_FREQ = [2 ** ((k - 39) / 12) * (0.5 if k >= 117 else 1.0) for k in range(128)]
PITCH_BEND = [0.5 * 2 ** (k / 127) for k in range(255)]           # gPitchBendFrequencyScale (US, 255 entries)
PAN_VOL = [math.cos(math.pi / 2 * k / 127) for k in range(128)]  # gDefaultPanVolume
SHORT_VEL = bytes([12, 25, 38, 51, 57, 64, 71, 76, 83, 89, 96, 102, 109, 115, 121, 127])
SHORT_DUR = bytes([229, 203, 177, 151, 139, 126, 113, 100, 87, 74, 61, 48, 36, 23, 10, 0])
DEFAULT_ENV = ((4, 32000), (1000, 32000), (-1, 0))
VIBRATO_CURVE = [k * 8 for k in range(16)]

# ADSR states / actions (effects.h)
A_DISABLED, A_INITIAL, A_START_LOOP, A_LOOP, A_FADE, A_HANG, A_DECAY, A_RELEASE, A_SUSTAIN = range(9)
ACT_RELEASE, ACT_DECAY, ACT_HANG = 0x10, 0x20, 0x40
P_DISABLED, P_STOPPING, P_MIN, P_DEFAULT = 0, 1, 2, 3


def _tdiv(a, b):
    """C integer division (truncates toward zero)."""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def _s8(v):
    return v - 256 if v >= 128 else v


# ------------------------------------------------------------------------------------------------ samples (VADPCM)
@lru_cache(maxsize=None)
def _masked_book(idx):
    s = sound.samples()[idx]
    order, npred, table = s.book
    cb = sound._codebook(order, npred, table)                 # (npred, 8, order + 8)
    m = cb.copy()
    for i in range(8):
        m[:, i, order + i:] = 0                               # aifc_decode sums k < order + i; + ix[i] added after
    return order, m


def _decode(idx):
    """sound.decode, vectorised per half-frame (same integer maths: floor(acc / 2048) + ix)."""
    s = sound.samples()[idx]
    order, m = _masked_book(idx)
    data = np.frombuffer(s.data, np.uint8)
    nfr = len(range(0, len(data) - 8, 9))            # frames as sound.decode walks them
    if nfr <= 0:
        return np.zeros(1, np.float32)
    fr = data[:nfr * 9].reshape(nfr, 9).astype(np.int64)
    hdr = fr[:, 0]
    scale = (1 << (hdr >> 4)).astype(np.int64)
    pred = hdr & 15
    nib = np.empty((nfr, 16), np.int64)
    nib[:, 0::2] = fr[:, 1:] >> 4
    nib[:, 1::2] = fr[:, 1:] & 15
    nib = np.where(nib >= 8, nib - 16, nib) * scale[:, None]
    out = np.empty((nfr, 16), np.int64)
    prev = [0] * order
    mm = m.tolist()
    for f in range(nfr):
        p = mm[pred[f]]
        ix = nib[f].tolist()
        for j in (0, 1):
            vec = prev + ix[j * 8:j * 8 + 8]
            res = []
            for i in range(8):
                row = p[i]
                acc = 0
                for k in range(order + i):
                    acc += row[k] * vec[k]
                res.append((acc >> 11) + ix[j * 8 + i])
            out[f, j * 8:j * 8 + 8] = res
            prev = res[8 - order:]
    return (np.clip(out.reshape(-1), -32768, 32767) / 32768.0).astype(np.float32)


_PCM = {}


def pcm(idx):
    if idx not in _PCM:
        if len(_PCM) > 48:
            _PCM.clear()
        _PCM[idx] = _decode(idx)
    return _PCM[idx]


@lru_cache(maxsize=None)
def wave_table(wave_id, sample_count):
    """build_synthetic_wave (US): the 64-sample wave decimated to sample_count and repeated to 64."""
    t = np.arange(64) / 64.0
    w = wave_id & 3
    if w == 0:
        base = np.where(t < 0.5, t * 2, t * 2 - 2)                    # sawtooth
    elif w == 1:
        base = np.interp(t, [0, .25, .75, 1], [0, 1, -1, 0])          # triangle
    elif w == 2:
        base = np.sin(2 * np.pi * t)                                   # sine
    else:
        base = np.where(t < .25, 0, np.where(t < .5, 1, np.where(t < .75, 0, -1)))   # square (as data.c)
    step = 64 // sample_count
    small = base[::step]
    return np.tile(small, 64 // sample_count).astype(np.float32)


# -------------------------------------------------------------------------------------------------- the player
class Script:
    __slots__ = ('pc', 'stack', 'rem', 'depth')

    def __init__(self, pc=0):
        self.pc, self.stack, self.rem, self.depth = pc, [0] * 8, [0] * 8, 0


class Voice:
    """One playback of one note: a sample (or synthetic wave) from note_init to disable / re-init."""
    __slots__ = ('sample', 'wave', 'start', 'freq', 'gl', 'gr', 'rev', 'pos', 'length', 'loop', 'finished', 'ch', 'key')

    def __init__(self, sample, wave, start):
        self.sample, self.wave, self.start = sample, wave, start
        self.freq, self.gl, self.gr, self.rev = [], [], [], []
        self.pos = 0.0
        self.finished = False
        self.ch, self.key = -1, None
        if sample is not None:
            s = sound.samples()[sample]
            n = len(pcm(sample))
            self.loop = (s.loop[0], min(s.loop[1], n)) if s.loop and s.loop[1] > s.loop[0] else None
            self.length = self.loop[1] if self.loop else n
        else:
            self.loop, self.length = (0, 64), 64


class Adsr:
    __slots__ = ('action', 'state', 'env', 'idx', 'delay', 'current', 'hires', 'velocity', 'target', 'fade', 'sustain')

    def __init__(self, env):
        self.action, self.state, self.env, self.idx, self.delay = 0, A_DISABLED, env, 0, 0
        self.current, self.hires, self.velocity, self.target, self.fade, self.sustain = 0, 0, 0, 0, 0, 0

    def update(self):
        """effects.c adsr_update (US: s16 volume, 16.16 slope); returns the volume (adsrVolScale)."""
        action = self.action
        st = self.state
        if st == A_DISABLED:
            return None
        if st == A_INITIAL:
            self.current = 0
            self.target = 0
            if action & ACT_HANG:
                self.state = A_HANG
                st = -1
            else:
                st = A_START_LOOP
        if st == A_START_LOOP:
            self.idx = 0
            self.hires = self.current << 16
            self.state = st = A_LOOP
        if st == A_LOOP:
            dl, arg = self.env[self.idx] if self.idx < len(self.env) else (0, 0)
            self.delay = dl
            if dl == 0:
                self.state = A_DISABLED
            elif dl == -1:
                self.state = A_HANG
            elif dl == -2:
                self.idx = arg
            elif dl == -3:
                self.state = A_INITIAL
            elif dl < 0:
                self.state = A_HANG
            else:
                self.target = arg
                self.velocity = _tdiv((self.target - self.current) << 16, dl)
                self.state = A_FADE
                self.idx += 1
            st = A_FADE if self.state == A_FADE else -1
        if st == A_FADE:
            self.hires += self.velocity
            self.current = self.hires >> 16
            self.delay -= 1
            if self.delay <= 0:
                self.state = A_LOOP
        elif st in (A_DECAY, A_RELEASE):
            self.current -= self.fade
            if self.sustain != 0 and st == A_DECAY:
                if self.current < self.sustain:
                    self.current = self.sustain
                    self.delay = self.sustain // 16
                    self.state = A_SUSTAIN
            elif self.current < 100:
                self.current = 0
                self.state = A_DISABLED
        elif st == A_SUSTAIN:
            self.delay -= 1
            if self.delay == 0:
                self.state = A_RELEASE
        if action & ACT_DECAY:
            self.state = A_DECAY
            self.action = action = action & ~ACT_DECAY
        if action & ACT_RELEASE:
            self.state = A_RELEASE
            self.action = action & ~(ACT_RELEASE | ACT_DECAY)
        return self.current


class Pool:
    __slots__ = ('disabled', 'decaying', 'releasing', 'active')

    def __init__(self):
        self.disabled, self.decaying, self.releasing, self.active = [], [], [], []

    def lists(self):
        return (self.disabled, self.decaying, self.releasing, self.active)


class Note:
    __slots__ = ('n', 'priority', 'parent', 'prev_parent', 'wanted', 'pool', 'lst', 'adsr', 'vol', 'attr',
                 'sound', 'finished', 'voice', 'vib', 'porta', 'stereo', 'sample_count', 'wave')

    def __init__(self, n):
        self.n = n
        self.priority = P_DISABLED
        self.parent = self.prev_parent = self.wanted = None
        self.pool = None
        self.lst = None
        self.adsr = Adsr(DEFAULT_ENV)
        self.vol = 0
        self.attr = (1.0, 0.0, 0.5, 0)
        self.sound = None
        self.finished = False
        self.voice = None
        self.vib = None
        self.porta = None
        self.sample_count = 0
        self.wave = 0


class Layer:
    __slots__ = ('ch', 'enabled', 'finished', 'script', 'delay', 'duration', 'note_duration', 'play_pct',
                 'short_pct', 'vel_sq', 'pan', 'transpose', 'instrument', 'env', 'release', 'porta_mode',
                 'porta_target', 'porta_time', 'porta', 'continuous', 'stop', 'sound', 'freq', 'note', 'status',
                 'note_freq', 'note_vel', 'note_pan')


class Channel:
    __slots__ = ('player', 'enabled', 'finished', 'stop_script', 'has_instrument', 'stereo', 'transpose',
                 'large_notes', 'script', 'volume', 'volume_scale', 'freq_scale', 'pan', 'pan_weight', 'reverb',
                 'priority', 'delay', 'env', 'release', 'sustain', 'vib_rate_target', 'vib_rate_start',
                 'vib_ext_target', 'vib_ext_start', 'vib_rate_delay', 'vib_ext_delay', 'vib_delay', 'io',
                 'pool', 'layers', 'bank', 'instrument', 'inst_or_wave', 'mute_bhv', 'alloc_policy', 'dyn_table',
                 'index')


class Player:
    def __init__(self, data, banks, muted=0):
        self.data = data
        self.muted = muted
        self.bank_ids = banks                     # sequences.json order; chan_setbank N -> banks[N]
        self.banks = sound.banks()
        self.script = Script(0)
        self.enabled = True
        self.delay = 0
        self.tempo = 120 * TEMPO_SCALE
        self.tempo_acc = 0
        self.transpose = 0
        self.fade_volume = 1.0
        self.fade_velocity = 0.0
        self.fade_remaining = 0
        self.mute_bhv = 0xE0
        self.alloc_policy = 0
        self.short_vel = SHORT_VEL
        self.short_dur = SHORT_DUR
        self.variation = 0
        self.channels = [None] * 16
        self.pool = Pool()
        self.free = Pool()                        # gNoteFreeLists
        self.notes = [Note(i) for i in range(MAX_NOTES)]
        for n in self.notes:
            self._push_back(self.free.disabled, self.free, n)
        self.update = 0
        self.voices = []                          # finished Voice records
        self.first_visit = {}                     # seq script address -> update first read
        self.jumps = []                           # (update, target address) for backward seq jumps
        self.note_count = [0] * 16                # notes started per channel index (stats)
        self.ticks = 0

    # ---- lists (audio_list_*): a note is in at most one list; note.pool = pool of the list it was last put in
    def _push_back(self, lst, pool, note):
        if note.lst is not None:
            return
        lst.append(note); note.lst = lst; note.pool = pool

    def _push_front(self, lst, pool, note):
        if note.lst is not None:
            return
        lst.insert(0, note); note.lst = lst; note.pool = pool

    @staticmethod
    def _remove(note):
        if note.lst is not None:
            note.lst.remove(note); note.lst = None

    @staticmethod
    def _pop_back(lst):
        if not lst:
            return None
        n = lst.pop(); n.lst = None
        return n

    def _pool_clear(self, pool):
        for src, dst in zip(pool.lists(), self.free.lists()):
            while src:
                n = src.pop(0); n.lst = None
                self._push_back(dst, self.free, n)

    def _pool_fill(self, pool, count):
        self._pool_clear(pool)
        j = 0
        for src, dst in zip(self.free.lists(), pool.lists()):
            while j < count:
                n = self._pop_back(src)
                if n is None:
                    break
                self._push_back(dst, pool, n)
                j += 1

    # ---- channels
    def _new_channel(self, i):
        c = Channel()
        c.player = self; c.index = i
        c.enabled = c.finished = c.stop_script = c.has_instrument = False
        c.stereo = 0; c.transpose = 0; c.large_notes = False
        c.script = Script(0)
        c.volume = 1.0; c.volume_scale = 1.0; c.freq_scale = 1.0; c.pan = 0.5; c.pan_weight = 1.0
        c.reverb = 0; c.priority = P_DEFAULT; c.delay = 0
        c.env = DEFAULT_ENV; c.release = 0x20; c.sustain = 0
        c.vib_rate_target = c.vib_rate_start = 0x800
        c.vib_ext_target = c.vib_ext_start = c.vib_rate_delay = c.vib_ext_delay = c.vib_delay = 0
        c.io = [-1] * 8
        c.pool = Pool()
        c.layers = [None] * 4
        c.bank = self.bank_ids[0]
        c.instrument = None; c.inst_or_wave = 0
        c.mute_bhv = self.mute_bhv; c.alloc_policy = self.alloc_policy
        c.dyn_table = 0
        return c

    def _channel_disable(self, c):
        for i in range(4):
            self._layer_free(c, i)
        self._pool_clear(c.pool)
        c.enabled = False
        c.finished = True

    def _init_channels(self, bits):
        for i in range(16):
            if bits & 1:
                old = self.channels[i]
                if old is not None:
                    self._channel_disable(old)
                    old.player = None
                self.channels[i] = self._new_channel(i)
            bits >>= 1

    def _disable_channels(self, bits):
        for i in range(16):
            if bits & 1:
                c = self.channels[i]
                if c is not None:
                    if c.player is self:
                        self._channel_disable(c)
                        c.player = None
                    self.channels[i] = None
            bits >>= 1

    def _channel_enable(self, i, pc):
        c = self.channels[i]
        if c is None:
            return
        c.enabled = True; c.finished = False
        c.script = Script(pc)
        c.delay = 0
        for k in range(4):
            if c.layers[k] is not None:
                self._layer_free(c, k)

    def _player_disable(self):
        self._disable_channels(0xFFFF)
        self._pool_clear(self.pool)
        self.enabled = False

    # ---- layers
    def _set_layer(self, c, i):
        L = c.layers[i]
        if L is None:
            L = c.layers[i] = Layer()
        else:
            self._note_decay(L)
        L.ch = c
        L.env, L.release = c.env, 0
        L.enabled = True; L.stop = False; L.continuous = False; L.finished = False
        L.porta_mode = 0; L.porta_target = 0; L.porta_time = 0; L.porta = None
        L.script = Script(0)
        L.status = 0
        L.note_duration = 0x80
        L.transpose = 0
        L.delay = 0; L.duration = 0
        L.note = None
        L.instrument = None
        L.vel_sq = 0.0
        L.pan = 0.5
        L.play_pct = 0; L.short_pct = 0
        L.sound = None; L.freq = 1.0
        L.note_freq = 1.0; L.note_vel = 0.0; L.note_pan = 0.5
        return L

    def _layer_disable(self, L):
        if L is not None:
            self._note_decay(L)
            L.enabled = False
            L.finished = True

    def _layer_free(self, c, i):
        L = c.layers[i]
        if L is not None:
            self._layer_disable(L)
            c.layers[i] = None

    # ---- notes (playback.c)
    def _decay_release(self, L, target):
        if L is None or L.note is None:
            return
        note = L.note
        if L.ch is not None and L.ch.alloc_policy == 0:
            L.note = None
        if note.wanted is L:
            note.wanted = None
        if note.parent is not L:
            return
        L.status = 0
        if note.adsr.state != A_DECAY:
            note.attr = (L.note_freq, L.note_vel, L.note_pan, L.ch.reverb if L.ch is not None else 0)
            note.priority = P_STOPPING
            note.prev_parent = note.parent
            note.parent = None
            if target == A_RELEASE:
                note.adsr.fade = 0x8000 // 4
                note.adsr.action |= ACT_RELEASE
            else:
                note.adsr.action |= ACT_DECAY
                rel = L.release if L.release != 0 else L.ch.release
                note.adsr.fade = rel * 24
                note.adsr.sustain = (note.adsr.current * L.ch.sustain) // 0x10000
        if target == A_DECAY:
            self._remove(note)
            self._push_front(note.pool.decaying, note.pool, note)

    def _note_decay(self, L):
        self._decay_release(L, A_DECAY)

    def _note_release(self, L):
        self._decay_release(L, A_RELEASE)

    def _end_voice(self, note):
        v = note.voice
        if v is not None:
            if v.freq:
                self.voices.append(v)
            note.voice = None

    def _note_disable(self, note):
        self._end_voice(note)
        note.priority = P_DISABLED
        note.finished = False
        note.parent = None
        note.prev_parent = None

    def _note_init_for_layer(self, note, L):
        note.prev_parent = None
        note.parent = L
        note.priority = L.ch.priority
        note.stereo = L.ch.stereo
        note.sound = L.sound
        L.status = 1
        L.note = note
        self._end_voice(note)
        if note.sound is None:
            self._build_wave(note, L)
            note.voice = Voice(None, (note.wave, note.sample_count), self.update)
        else:
            note.voice = Voice(note.sound[0], None, self.update)
            self.note_count[L.ch.index] += 1
            note.voice.key = 39 + 12 * math.log2(max(L.freq, 1e-6) / note.sound[1])
        note.voice.ch = L.ch.index
        env = L.ch.env if L.release == 0 else L.env
        note.adsr = Adsr(env)
        note.adsr.state = A_INITIAL
        note.vol = 0
        note.finished = False
        return False

    def _build_wave(self, note, L):
        f = L.freq
        if f < 1.0:
            sc, r = 64, 1.0465
        elif f < 2.0:
            sc, r = 32, 0.52325
        elif f < 4.0:
            sc, r = 16, 0.26263
        else:
            sc, r = 8, 0.13081
        L.freq = f * r
        note.sample_count = sc
        note.wave = L.ch.inst_or_wave - 0x80

    def _release_and_take(self, note, L):
        note.wanted = L
        note.priority = P_STOPPING
        note.adsr.fade = 0x8000 // 4
        note.adsr.action |= ACT_RELEASE

    def _from_disabled(self, pool, L):
        note = self._pop_back(pool.disabled)
        if note is not None:
            if self._note_init_for_layer(note, L):
                self._push_front(self.free.disabled, self.free, note)
                return None
            self._push_front(pool.active, pool, note)
        return note

    def _from_decaying(self, pool, L):
        note = self._pop_back(pool.decaying)
        if note is not None:
            self._release_and_take(note, L)
            self._push_back(pool.releasing, pool, note)
        return note

    def _from_active(self, pool, L):
        lst = pool.active
        if not lst:
            return None
        best = lst[0]
        for n in lst:
            if best.priority >= n.priority:
                best = n
        if L.ch.priority < best.priority:
            return None
        self._remove(best)
        self._note_release(best.parent)
        best.wanted = L
        self._push_back(pool.releasing, pool, best)
        return best

    def _alloc_note(self, L):
        c = L.ch
        policy = c.alloc_policy
        if policy & 1:
            ret = L.note
            if ret is not None and ret.prev_parent is L:
                self._release_and_take(ret, L)
                self._remove(ret)
                self._push_back(self.free.releasing, self.free, ret)
                return ret
        if policy & 2:
            order = [(self._from_disabled, c.pool), (self._from_decaying, c.pool), (self._from_active, c.pool)]
        elif policy & 4:
            order = [(self._from_disabled, c.pool), (self._from_disabled, self.pool),
                     (self._from_decaying, c.pool), (self._from_decaying, self.pool),
                     (self._from_active, c.pool), (self._from_active, self.pool)]
        elif policy & 8:
            order = [(self._from_disabled, self.free), (self._from_decaying, self.free), (self._from_active, self.free)]
        else:
            order = [(f, p) for f in (self._from_disabled, self._from_decaying, self._from_active)
                     for p in (c.pool, self.pool, self.free)]
        for f, p in order:
            ret = f(p, L)
            if ret is not None:
                return ret
        L.status = 0
        return None

    def _vibrato_init(self, note):
        L = note.parent
        c = L.ch
        note.porta = None
        if c.vib_ext_start == 0 and c.vib_ext_target == 0 and L.porta_mode == 0:
            note.vib = None
            return
        vib = {'time': 0, 'ch': c}
        vib['ext_timer'] = c.vib_ext_delay
        vib['extent'] = c.vib_ext_target if c.vib_ext_delay == 0 else c.vib_ext_start
        vib['rate_timer'] = c.vib_rate_delay
        vib['rate'] = c.vib_rate_target if c.vib_rate_delay == 0 else c.vib_rate_start
        vib['delay'] = c.vib_delay
        note.vib = vib
        note.porta = list(L.porta) if (L.porta_mode != 0 and L.porta) else None   # [cur, speed, extent]

    @staticmethod
    def _vibrato_freq(vib):
        if vib['delay'] != 0:
            vib['delay'] -= 1
            return 1.0
        c = vib['ch']
        if vib['ext_timer']:
            if vib['ext_timer'] == 1:
                vib['extent'] = c.vib_ext_target
            else:
                vib['extent'] += _tdiv(c.vib_ext_target - vib['extent'], vib['ext_timer'])
            vib['ext_timer'] -= 1
        elif c.vib_ext_target != vib['extent']:
            vib['ext_timer'] = c.vib_ext_delay
            if vib['ext_timer'] == 0:
                vib['extent'] = c.vib_ext_target
        if vib['rate_timer']:
            if vib['rate_timer'] == 1:
                vib['rate'] = c.vib_rate_target
            else:
                vib['rate'] += _tdiv(c.vib_rate_target - vib['rate'], vib['rate_timer'])
            vib['rate_timer'] -= 1
        elif c.vib_rate_target != vib['rate']:
            vib['rate_timer'] = c.vib_rate_delay
            if vib['rate_timer'] == 0:
                vib['rate'] = c.vib_rate_target
        if vib['extent'] == 0:
            return 1.0
        vib['time'] = (vib['time'] + vib['rate']) & 0xFFFFFFFF
        index = (vib['time'] >> 10) & 0x3F
        q = index & 0x30
        if q == 0x10:
            pc = VIBRATO_CURVE[31 - index]
        elif q == 0x00:
            pc = VIBRATO_CURVE[index]
        elif q == 0x20:
            pc = -VIBRATO_CURVE[index - 0x20]
        else:
            pc = -VIBRATO_CURVE[63 - index]
        return 1.0 + vib['extent'] / 4096.0 * (PITCH_BEND[pc + 127] - 1.0)

    # ---- scripts
    def _var(self, s):
        d = self.data
        v = d[s.pc]; s.pc += 1
        if v & 0x80:
            v = ((v << 8) & 0x7F00) | d[s.pc]; s.pc += 1
        return v

    def _u8(self, s):
        v = self.data[s.pc]; s.pc += 1
        return v

    def _u16(self, s):
        d = self.data
        v = (d[s.pc] << 8) | d[s.pc + 1]; s.pc += 2
        return v

    def _envelope_at(self, addr):
        env = []
        d = self.data
        for i in range(32):
            if addr + i * 4 + 4 > len(d):
                break
            dl, arg = struct.unpack('>hh', d[addr + i * 4:addr + i * 4 + 4])
            env.append((dl, arg))
            if dl <= 0:
                break
        return tuple(env) or DEFAULT_ENV

    def _get_instrument(self, c, inst_id):
        """seqplayer.c get_instrument (US): out-of-range ids clamp to the last; empty slots fall back downwards."""
        insts = self.banks[c.bank]['inst']
        if inst_id >= len(insts):
            inst_id = len(insts)
            if inst_id == 0:
                return 0, None
            inst_id -= 1
        inst = insts[inst_id]
        if inst is None:
            i = inst_id
            while i >= 0 and inst is None:
                inst = insts[i]
                i -= 1
            if inst is None:
                return 0, None
        return inst_id + 1, inst

    def _set_instrument(self, c, inst_id):
        if inst_id >= 0x80:
            c.inst_or_wave = inst_id
            c.instrument = None
        elif inst_id == 0x7F:
            c.inst_or_wave = 0
            c.instrument = 'drums'
        else:
            r, inst = self._get_instrument(c, inst_id)
            c.inst_or_wave = r
            if r == 0:
                c.has_instrument = False
                return
            c.instrument = inst
            c.env, c.release = inst['env'], inst['release']
        c.has_instrument = True

    def _sequence_tick(self):
        """sequence_player_process_sequence after the tempo check (one tatum)."""
        s = self.script
        d = self.data
        if self.delay > 1:
            self.delay -= 1
        else:
            value = 0
            for _ in range(10000):
                at = s.pc
                if at not in self.first_visit:
                    self.first_visit[at] = self.update
                cmd = d[s.pc]; s.pc += 1
                if cmd == 0xFF:
                    if s.depth == 0:
                        self._player_disable()
                        break
                    s.depth -= 1; s.pc = s.stack[s.depth]
                if cmd == 0xFD:
                    self.delay = self._var(s); break
                if cmd == 0xFE:
                    self.delay = 1; break
                if cmd >= 0xC0:
                    if cmd == 0xFC:
                        a = self._u16(s)
                        s.stack[s.depth] = s.pc; s.depth += 1; s.pc = a
                    elif cmd == 0xF8:
                        s.rem[s.depth] = self._u8(s)
                        s.stack[s.depth] = s.pc; s.depth += 1
                    elif cmd == 0xF7:
                        s.rem[s.depth - 1] = (s.rem[s.depth - 1] - 1) & 0xFF
                        if s.rem[s.depth - 1] != 0:
                            s.pc = s.stack[s.depth - 1]
                        else:
                            s.depth -= 1
                    elif cmd in (0xFB, 0xFA, 0xF9, 0xF5):
                        a = self._u16(s)
                        if cmd == 0xFA and value != 0:
                            continue
                        if cmd == 0xF9 and value >= 0:
                            continue
                        if cmd == 0xF5 and value < 0:
                            continue
                        if a <= at:
                            self.jumps.append((self.update, a))
                        s.pc = a
                    elif cmd == 0xF2:
                        self._pool_fill(self.pool, self._u8(s))
                    elif cmd == 0xF1:
                        self._pool_clear(self.pool)
                    elif cmd in (0xDF, 0xDE):
                        if cmd == 0xDF:
                            self.transpose = 0
                        self.transpose += _s8(self._u8(s))
                    elif cmd in (0xDD, 0xDC):
                        t = self._u8(s)
                        if cmd == 0xDD:
                            self.tempo = t * TEMPO_SCALE
                        else:
                            self.tempo += _s8(t) * TEMPO_SCALE
                        if self.tempo > TEMPO_INTERNAL:
                            self.tempo = TEMPO_INTERNAL
                        if self.tempo <= 0:
                            self.tempo = 1
                    elif cmd == 0xDB:
                        self.fade_volume = self._u8(s) / 127.0      # state 0 (playing)
                    elif cmd == 0xDA:
                        self.fade_volume += _s8(self._u8(s)) / 127.0
                    elif cmd == 0xD7:
                        self._init_channels(self._u16(s))
                    elif cmd == 0xD6:
                        self._disable_channels(self._u16(s))
                    elif cmd == 0xD5:
                        self._u8(s)
                    elif cmd == 0xD4:
                        pass                                       # seq_mute: ignored (music plays unmuted)
                    elif cmd == 0xD3:
                        self.mute_bhv = self._u8(s)
                    elif cmd in (0xD2, 0xD1):
                        a = self._u16(s)
                        if cmd == 0xD2:
                            self.short_vel = d[a:a + 16]
                        else:
                            self.short_dur = d[a:a + 16]
                    elif cmd == 0xD0:
                        self.alloc_policy = self._u8(s)
                    elif cmd == 0xCC:
                        value = self._u8(s)
                    elif cmd == 0xC9:
                        value = self._u8(s) & value
                    elif cmd == 0xC8:
                        value = value - self._u8(s)
                    # other 0xc0+ commands take no arguments in the US player
                else:
                    lo = cmd & 0xF
                    hi = cmd & 0xF0
                    if hi == 0x00:
                        c = self.channels[lo]
                        if c is not None:
                            value = 1 if c.finished else 0
                    elif hi == 0x50:
                        value -= self.variation
                    elif hi == 0x70:
                        self.variation = value
                    elif hi == 0x80:
                        value = self.variation
                    elif hi == 0x90:
                        self._channel_enable(lo, self._u16(s))
        for c in list(self.channels):
            if c is not None and self.enabled:
                self._channel_tick(c)

    def _channel_tick(self, c):
        if not c.enabled:
            return
        if c.stop_script:
            for L in c.layers:
                if L is not None:
                    self._layer_tick(L)
            return
        if c.delay != 0:
            c.delay -= 1
        s = c.script
        d = self.data
        if c.delay == 0:
            value = 0
            for _ in range(10000):
                cmd = d[s.pc]; s.pc += 1
                if cmd == 0xFF:
                    if s.depth == 0:
                        self._channel_disable(c)
                        break
                    s.depth -= 1; s.pc = s.stack[s.depth]
                if cmd == 0xFE:
                    break
                if cmd == 0xFD:
                    c.delay = self._var(s); break
                if cmd == 0xF3:
                    c.stop_script = True; break
                if cmd > 0xC0:
                    if cmd == 0xFC:
                        a = self._u16(s)
                        s.stack[s.depth] = s.pc; s.depth += 1; s.pc = a
                    elif cmd == 0xF8:
                        s.rem[s.depth] = self._u8(s)
                        s.stack[s.depth] = s.pc; s.depth += 1
                    elif cmd == 0xF7:
                        s.rem[s.depth - 1] = (s.rem[s.depth - 1] - 1) & 0xFF
                        if s.rem[s.depth - 1] != 0:
                            s.pc = s.stack[s.depth - 1]
                        else:
                            s.depth -= 1
                    elif cmd == 0xF6:
                        s.depth -= 1
                    elif cmd in (0xFB, 0xFA, 0xF9, 0xF5):
                        a = self._u16(s)
                        if cmd == 0xFA and value != 0:
                            continue
                        if cmd == 0xF9 and value >= 0:
                            continue
                        if cmd == 0xF5 and value < 0:
                            continue
                        s.pc = a
                    elif cmd == 0xF2:
                        self._pool_fill(c.pool, self._u8(s))
                    elif cmd == 0xF1:
                        self._pool_clear(c.pool)
                    elif cmd == 0xC2:
                        c.dyn_table = self._u16(s)
                    elif cmd == 0xC5:
                        if value != -1:
                            e = c.dyn_table + 2 * value
                            c.dyn_table = (d[e] << 8) | d[e + 1]
                    elif cmd == 0xC1:
                        self._set_instrument(c, self._u8(s))
                    elif cmd == 0xC3:
                        c.large_notes = False
                    elif cmd == 0xC4:
                        c.large_notes = True
                    elif cmd == 0xDF:
                        c.volume = self._u8(s) / 127.0
                    elif cmd == 0xE0:
                        c.volume_scale = self._u8(s) / 128.0
                    elif cmd == 0xDE:
                        c.freq_scale = self._u16(s) / 32768.0
                    elif cmd == 0xD3:
                        c.freq_scale = PITCH_BEND[min((_s8(self._u8(s)) + 127) & 0xFF, 254)]
                    elif cmd == 0xDD:
                        c.pan = self._u8(s) / 128.0
                    elif cmd == 0xDC:
                        c.pan_weight = self._u8(s) / 128.0
                    elif cmd == 0xDB:
                        c.transpose = _s8(self._u8(s))
                    elif cmd == 0xDA:
                        c.env = self._envelope_at(self._u16(s))
                    elif cmd == 0xD9:
                        c.release = self._u8(s)
                    elif cmd == 0xD8:
                        c.vib_ext_target = self._u8(s) * 8; c.vib_ext_start = 0; c.vib_ext_delay = 0
                    elif cmd == 0xD7:
                        c.vib_rate_start = c.vib_rate_target = self._u8(s) * 32; c.vib_rate_delay = 0
                    elif cmd == 0xE2:
                        c.vib_ext_start = self._u8(s) * 8
                        c.vib_ext_target = self._u8(s) * 8
                        c.vib_ext_delay = self._u8(s) * 16
                    elif cmd == 0xE1:
                        c.vib_rate_start = self._u8(s) * 32
                        c.vib_rate_target = self._u8(s) * 32
                        c.vib_rate_delay = self._u8(s) * 16
                    elif cmd == 0xE3:
                        c.vib_delay = self._u8(s) * 16
                    elif cmd == 0xD6:
                        self._u8(s)
                    elif cmd == 0xD4:
                        c.reverb = self._u8(s)
                    elif cmd == 0xC6:
                        k = self._u8(s)
                        if k < len(self.bank_ids):
                            c.bank = self.bank_ids[k]
                    elif cmd == 0xC7:
                        k = self._u8(s); a = self._u16(s)
                        b = bytearray(self.data); b[a] = (value + k) & 0xFF; self.data = d = bytes(b)
                    elif cmd in (0xC8, 0xC9, 0xCC):
                        t = _s8(self._u8(s))
                        if cmd == 0xC8:
                            value -= t
                        elif cmd == 0xCC:
                            value = t
                        else:
                            value &= t
                    elif cmd == 0xCA:
                        c.mute_bhv = self._u8(s)
                    elif cmd == 0xCB:
                        a = self._u16(s) + value
                        value = _s8(d[a & 0xFFFF])
                    elif cmd == 0xD0:
                        c.stereo = self._u8(s)
                    elif cmd == 0xD1:
                        c.alloc_policy = self._u8(s)
                    elif cmd == 0xD2:
                        c.sustain = self._u8(s) << 8
                    elif cmd == 0xE4:
                        if value != -1:
                            e = c.dyn_table + 2 * value
                            a = (d[e] << 8) | d[e + 1]
                            s.stack[s.depth] = s.pc; s.depth += 1; s.pc = a
                    # unknown / no-argument commands: nothing to read
                else:
                    lo = cmd & 0xF
                    hi = cmd & 0xF0
                    if hi == 0x00:
                        L = c.layers[lo] if lo < 4 else None
                        if L is not None:
                            value = 1 if L.finished else 0
                    elif hi == 0x70:
                        c.io[lo & 7] = value
                    elif hi == 0x80:
                        value = c.io[lo & 7]
                        if lo < 4:
                            c.io[lo & 7] = -1
                    elif hi == 0x50:
                        value -= c.io[lo & 7]
                    elif hi == 0x90:
                        a = self._u16(s)
                        if lo < 4:
                            self._set_layer(c, lo).script = Script(a)
                    elif hi == 0xA0:
                        if lo < 4:
                            self._layer_free(c, lo)
                    elif hi == 0xB0:
                        if value != -1 and lo < 4:
                            e = c.dyn_table + 2 * value
                            self._set_layer(c, lo).script = Script((d[e] << 8) | d[e + 1])
                    elif hi == 0x60:
                        c.priority = lo
                    elif hi == 0x10:
                        self._channel_enable(lo, self._u16(s))
                    elif hi == 0x20:
                        o = self.channels[lo]
                        if o is not None:
                            self._channel_disable(o)
                    elif hi == 0x30:
                        k = self._u8(s)
                        o = self.channels[lo]
                        if o is not None:
                            o.io[k & 7] = value
                    elif hi == 0x40:
                        k = self._u8(s)
                        o = self.channels[lo]
                        value = o.io[k & 7] if o is not None else -1
        for L in c.layers:
            if L is not None:
                self._layer_tick(L)

    def _layer_tick(self, L):
        if not L.enabled:
            return
        if L.delay > 1:
            L.delay -= 1
            if not L.stop and L.delay <= L.duration:
                self._note_decay(L)
                L.stop = True
            return
        if not L.continuous:
            self._note_decay(L)
        if (L.porta_mode & 0x7F) in (1, 2):
            L.porta_mode = 0
        c = L.ch
        s = L.script
        d = self.data
        same_sound = True
        cmd = 0
        for _ in range(10000):
            cmd = d[s.pc]; s.pc += 1
            if cmd <= 0xC0:
                break
            if cmd == 0xFF:
                if s.depth == 0:
                    self._layer_disable(L)
                    return
                s.depth -= 1; s.pc = s.stack[s.depth]
            elif cmd == 0xFC:
                a = self._u16(s)
                s.stack[s.depth] = s.pc; s.depth += 1; s.pc = a
            elif cmd == 0xF8:
                s.rem[s.depth] = self._u8(s)
                s.stack[s.depth] = s.pc; s.depth += 1
            elif cmd == 0xF7:
                s.rem[s.depth - 1] = (s.rem[s.depth - 1] - 1) & 0xFF
                if s.rem[s.depth - 1] != 0:
                    s.pc = s.stack[s.depth - 1]
                else:
                    s.depth -= 1
            elif cmd == 0xFB:
                s.pc = self._u16(s)
            elif cmd == 0xC1:
                v = self._u8(s); L.vel_sq = float(v * v)
            elif cmd == 0xCA:
                L.pan = self._u8(s) / 128.0
            elif cmd == 0xC2:
                L.transpose = _s8(self._u8(s))
            elif cmd == 0xC9:
                L.note_duration = self._u8(s)
            elif cmd in (0xC4, 0xC5):
                L.continuous = cmd == 0xC4
                self._note_decay(L)
            elif cmd == 0xC3:
                L.short_pct = self._var(s)
            elif cmd == 0xC6:
                k = self._u8(s)
                if k < 127:
                    r, inst = self._get_instrument(c, k)
                    L.instrument = inst
                    if inst is not None:
                        L.env, L.release = inst['env'], inst['release']
            elif cmd == 0xC7:
                L.porta_mode = self._u8(s)
                t = (self._u8(s) + c.transpose + L.transpose + self.transpose) & 0xFF
                if t >= 0x80:
                    t = 0
                L.porta_target = t
                L.porta_time = self._u8(s) if L.porta_mode & 0x80 else self._var(s)
            elif cmd == 0xC8:
                L.porta_mode = 0
            elif (cmd & 0xF0) == 0xD0:
                v = self.short_vel[cmd & 0xF]; L.vel_sq = float(v * v)
            elif (cmd & 0xF0) == 0xE0:
                L.note_duration = self.short_dur[cmd & 0xF]
            # any other 0xc1..0xff: no arguments in the US layer player
        if cmd == 0xC0:
            L.delay = self._var(s)
            L.stop = True
        else:
            L.stop = False
            if c.large_notes:
                kind = cmd & 0xC0
                if kind == 0x00:
                    pct = self._var(s); vel = self._u8(s); L.note_duration = self._u8(s); L.play_pct = pct
                elif kind == 0x40:
                    pct = self._var(s); vel = self._u8(s); L.note_duration = 0; L.play_pct = pct
                else:
                    pct = L.play_pct; vel = self._u8(s); L.note_duration = self._u8(s)
                L.vel_sq = float(vel * vel)
            else:
                kind = cmd & 0xC0
                if kind == 0x00:
                    pct = self._var(s); L.play_pct = pct
                elif kind == 0x40:
                    pct = L.short_pct
                else:
                    pct = L.play_pct
            semi = cmd - (cmd & 0xC0)
            L.delay = pct
            L.duration = L.note_duration * pct // 256
            if not c.has_instrument:
                L.stop = True
            elif c.inst_or_wave == 0:                                    # drums
                semi = (semi + c.transpose + L.transpose) & 0xFF
                drums = self.banks[c.bank]['drums']
                if semi >= len(drums):
                    semi = len(drums)
                    if semi == 0:
                        L.stop = True
                        semi = None
                    else:
                        semi -= 1
                if semi is not None:
                    drum = drums[semi]
                    if drum is None or drum['sound'] is None:
                        L.stop = True
                    else:
                        L.env, L.release = drum['env'], drum['release']
                        L.pan = drum['pan'] / 128.0
                        same_sound = L.sound is drum['sound']
                        L.sound = drum['sound']
                        L.freq = L.sound[1]
            else:
                semi = (semi + self.transpose + c.transpose + L.transpose) & 0xFF
                if semi >= 0x80:
                    L.stop = True
                else:
                    inst = L.instrument if L.instrument is not None else c.instrument
                    if inst == 'drums':
                        inst = None
                    if L.porta_mode != 0:
                        used = semi if L.porta_target < semi else L.porta_target
                        if inst is not None:
                            snd = inst['lo'] if used < inst['rlo'] else inst['med'] if used <= inst['rhi'] else inst['hi']
                            same_sound = snd is L.sound
                            L.sound = snd
                            tuning = snd[1] if snd else 1.0
                        else:
                            L.sound = None
                            tuning = 1.0
                        f2 = NOTE_FREQ[semi] * tuning
                        f12 = NOTE_FREQ[L.porta_target] * tuning
                        if (L.porta_mode & 0x7F) in (1, 3, 5):
                            sp24, fs = f2, f12
                        else:
                            fs, sp24 = f2, f12
                        extent = sp24 / fs - 1.0
                        if L.porta_mode & 0x80:
                            speed = 32512.0 * self.tempo / (max(L.delay, 1) * TEMPO_INTERNAL * max(L.porta_time, 1))
                        else:
                            speed = 127.0 / max(L.porta_time, 1)
                        L.porta = [0.0, speed, extent]
                        L.freq = fs
                        if (L.porta_mode & 0x7F) == 5:
                            L.porta_target = semi
                    elif inst is not None:
                        snd = inst['lo'] if semi < inst['rlo'] else inst['med'] if semi <= inst['rhi'] else inst['hi']
                        same_sound = snd is L.sound
                        L.sound = snd
                        L.freq = NOTE_FREQ[semi] * (snd[1] if snd else 1.0)
                        if snd is None:
                            L.stop = True
                    elif c.inst_or_wave >= 0x80:
                        L.sound = None
                        L.freq = NOTE_FREQ[semi]
                    else:
                        L.stop = True
        if L.stop:
            if L.note is not None or L.continuous:
                self._note_decay(L)
            return
        new = False
        if not L.continuous:
            new = True
        elif L.note is None or L.status == 0:
            new = True
        elif not same_sound:
            self._note_decay(L)
            new = True
        elif L.sound is None:
            self._build_wave(L.note, L)
        if new:
            L.note = self._alloc_note(L)
        if L.note is not None and L.note.parent is L:
            self._vibrato_init(L.note)

    # ---- one audio update (process_sequences)
    def step(self):
        if self.enabled:
            self.tempo_acc += self.tempo
            if self.tempo_acc >= TEMPO_INTERNAL:
                self.tempo_acc -= TEMPO_INTERNAL
                self.ticks += 1
                self._sequence_tick()
            # sequence_player_process_sound
            if self.fade_remaining:
                self.fade_volume = min(1.0, max(0.0, self.fade_volume + self.fade_velocity))
                self.fade_remaining -= 1
            for c in self.channels:
                if c is not None and c.enabled:
                    vol = c.volume * c.volume_scale * self.fade_volume
                    if self.muted >> c.index & 1:
                        vol = 0.0
                    pfc = c.pan * c.pan_weight
                    plw = 1.0 - c.pan_weight
                    for L in c.layers:
                        if L is not None and L.enabled and L.note is not None:
                            L.note_freq = L.freq * c.freq_scale
                            L.note_vel = L.vel_sq * vol
                            L.note_pan = L.pan * plw + pfc
        self._reclaim()
        self._process_notes()
        self.update += 1

    def _reclaim(self):
        for note in self.notes:
            L = note.parent
            if L is not None and not L.enabled and note.priority >= P_MIN:
                self._note_release(L)
                self._remove(note)
                self._push_front(note.pool.disabled, note.pool, note)
                note.priority = P_STOPPING

    def _process_notes(self):
        for note in self.notes:
            if note.priority == P_DISABLED:
                continue
            if note.priority == P_STOPPING or note.finished:
                if note.vol == 0 or note.finished:
                    if note.wanted is not None:
                        w = note.wanted
                        self._note_disable(note)
                        if w.ch is not None:
                            self._note_init_for_layer(note, w)
                            self._vibrato_init(note)
                            self._remove(note)
                            self._push_back(note.pool.active, note.pool, note)
                            note.wanted = None
                        else:
                            self._remove(note)
                            self._push_back(note.pool.disabled, note.pool, note)
                            note.wanted = None
                            continue
                    else:
                        self._note_disable(note)
                        self._remove(note)
                        self._push_back(note.pool.disabled, note.pool, note)
                        continue
            elif note.adsr.state == A_DISABLED:
                self._note_disable(note)
                self._remove(note)
                self._push_back(note.pool.disabled, note.pool, note)
                continue
            v = note.adsr.update()
            if v is not None:
                note.vol = v
            porta_scale = vib_scale = 1.0
            if note.vib is not None:
                p = note.porta
                if p is not None:
                    p[0] += p[1]
                    v0 = int(p[0])
                    if v0 >= 127:
                        v0 = 127
                    porta_scale = 1.0 + p[2] * (PITCH_BEND[v0 + 127] - 1.0)
                if note.parent is not None:
                    vib_scale = self._vibrato_freq(note.vib)
            if note.priority == P_STOPPING:
                freq, vel, pan, rev = note.attr
            else:
                L = note.parent
                freq, vel, pan, rev = L.note_freq, L.note_vel, L.note_pan, L.ch.reverb
            freq *= vib_scale * porta_scale
            if freq > 3.99992:
                freq = 3.99992
            scale = note.vol * 4.3498e-5
            vel = vel * scale * scale
            if vel < 0:
                vel = 0.0
            elif vel > 32767:
                vel = 32767.0
            pi = int(pan * 127.5) & 127
            g = vel / 32767.0
            voice = note.voice
            if voice is None:
                continue
            voice.freq.append(freq)
            voice.gl.append(g * PAN_VOL[pi])
            voice.gr.append(g * PAN_VOL[127 - pi])
            voice.rev.append(rev)
            # synthesis: a sample without a loop finishes when it runs out (note->finished)
            n = int((self.update + 1) * SPU) - int(self.update * SPU)
            voice.pos += freq * n
            if voice.loop is None and voice.pos >= voice.length:
                note.finished = True

    def busy(self):
        return any(n.priority != P_DISABLED for n in self.notes)

    def flush(self):
        for n in self.notes:
            self._end_voice(n)


# ------------------------------------------------------------------------------------------------------ render
@lru_cache(maxsize=None)
def sequences():
    return json.load(open(os.path.join(rom.DECOMP, 'sound', 'sequences.json'), encoding='utf-8'))


def seq_names():
    return [k for k in sequences() if k[:2] != '00' and k != 'comment']


def seq_banks(name):
    b = sequences()[name]
    if isinstance(b, dict):
        b = b['banks']
    return [int(x[:2], 16) for x in b]


def seq_data(name):
    return rom.raw(f'sound/sequences/us/{name}.m64')


def simulate(name, max_seconds=600, tail_seconds=3.0):
    """Run the player. -> (player, info) with loop points in updates (None for songs that end)."""
    p = Player(seq_data(name), seq_banks(name), MUTED_CHANNELS.get(name, 0))
    max_updates = int(max_seconds * UPDATES_PER_SEC)
    tail = int(tail_seconds * UPDATES_PER_SEC)
    stop_at = None
    loop = None
    while p.update < max_updates:
        p.step()
        if stop_at is None:
            if loop is None and len(p.jumps) >= 2:
                # the first target that has been jumped to twice: pass 1 = first visit .. jump 1, pass 2 = jump 1 .. 2
                seen = {}
                for u, a in p.jumps:
                    if a in seen:
                        loop = (p.first_visit.get(a, 0), seen[a], u)
                        break
                    seen[a] = u
                if loop is not None:
                    stop_at = p.update + tail
            if not p.enabled and not p.busy():
                stop_at = p.update
        if stop_at is not None and p.update >= stop_at:
            break
        if not p.enabled and not p.busy():
            break
    p.flush()
    return p, loop


def _bounds(u):
    return int(u * SPU)


def mix(p, length_updates):
    n = _bounds(length_updates) + 1
    out = np.zeros((2, n), np.float32)
    send = np.zeros(n, np.float32)
    for v in p.voices:
        k = len(v.freq)
        if k == 0:
            continue
        b0 = _bounds(v.start)
        if b0 >= n:
            continue
        edges = np.array([_bounds(v.start + i) for i in range(k + 1)]) - b0
        counts = np.diff(edges)
        f = np.repeat(np.asarray(v.freq, np.float64), counts)
        pos = np.concatenate(([0.0], np.cumsum(f)[:-1]))
        if v.sample is not None:
            src = pcm(v.sample)
        else:
            src = wave_table(*v.wave)
        if v.loop is not None:
            ls, le = v.loop
            over = pos >= le
            if over.any():
                pos[over] = ls + np.mod(pos[over] - ls, le - ls)
        else:
            m = int(np.searchsorted(pos, v.length - 1))
            pos = pos[:m]
        if len(pos) == 0:
            continue
        i0 = pos.astype(np.int64)
        fr = (pos - i0).astype(np.float32)
        nsrc = len(src)
        i1 = np.minimum(i0 + 1, nsrc - 1)
        if v.loop is not None:
            i1 = np.where(i0 + 1 >= v.loop[1], v.loop[0], i1)
        i0 = np.minimum(i0, nsrc - 1)
        x = src[i0] * (1 - fr) + src[i1] * fr
        m = len(x)
        # gains ramp from the previous update's value to this one's across each update (starting from silence)
        knots = edges[1:]
        gl = np.interp(np.arange(m), np.r_[0, knots - 1], np.r_[0.0, v.gl]).astype(np.float32)
        gr = np.interp(np.arange(m), np.r_[0, knots - 1], np.r_[0.0, v.gr]).astype(np.float32)
        e = min(n, b0 + m)
        m = e - b0
        out[0, b0:e] += x[:m] * gl[:m]
        out[1, b0:e] += x[:m] * gr[:m]
        if max(v.rev) > 0:
            rv = np.repeat(np.asarray(v.rev, np.float32) / 128.0, counts)[:m]
            send[b0:e] += x[:m] * (gl[:m] + gr[:m]) * 0.5 * rv
    # reverb: y = delay_D(send + g * y), block-wise (feedback delay of one window)
    D = REVERB_WINDOW
    if send.any():
        y = np.zeros(n, np.float32)
        for b in range(D, n, D):
            e = min(n, b + D)
            y[b:e] = send[b - D:e - D] + REVERB_GAIN * y[b - D:e - D]
        out += y[None, :]
    return out


def render(name, verbose=True):
    """-> dict with the 32 kHz stereo float mix and loop points in 32 kHz samples."""
    p, loop = simulate(name)
    length = p.update
    audio = mix(p, length)
    res = {'name': name, 'audio': audio, 'player': p}
    if loop:
        u0, u1, u2 = loop
        res.update(kind='loop', first=_bounds(u0), loop_start=_bounds(u1), loop_end=_bounds(u2))
    else:
        res.update(kind='once', loop_start=0, loop_end=0)
    return res


def band_db(x, a, b, seconds=1.0):
    """Mean dB distance of 32-band log spectra (60 Hz - 14 kHz, 32 ms frames) of x[a:] and x[b:] over `seconds`."""
    nfft, hop = 1024, 512
    n = int(seconds * RATE) // hop
    edges = np.geomspace(60, 14000, 33)
    freqs = np.fft.rfftfreq(nfft, 1 / RATE)
    bands = [(freqs >= edges[i]) & (freqs < edges[i + 1]) for i in range(32)]
    win = np.hanning(nfft)

    def spec(o):
        idx = o + np.arange(n)[:, None] * hop + np.arange(nfft)[None, :]
        if idx.max() >= len(x):
            return None
        P = np.abs(np.fft.rfft(x[idx] * win, axis=1)) ** 2
        return 10 * np.log10(np.stack([P[:, m].sum(1) for m in bands], 1) + 1e-7)
    A, B = spec(a), spec(b)
    if A is None or B is None:
        return None
    return float(np.mean(np.abs(A - B)))


def analyse(res):
    a = res['audio']
    mono = a.mean(axis=0)
    blk = RATE // 2
    rms = [float(np.sqrt(np.mean(mono[i:i + blk] ** 2))) for i in range(0, len(mono) - blk, blk)]
    p = res['player']
    return {'peak': float(np.abs(a).max()), 'rms': float(np.sqrt(np.mean(mono ** 2))), 'rms_blocks': rms,
            'notes_per_channel': p.note_count, 'voices': len(p.voices), 'ticks': p.ticks}


# ------------------------------------------------------------------------------------------------------ output
GAIN = 1.3            # fixed master gain (same for every song); lowered per song only if it would clip
CEIL = 0.93          # leaves room for Vorbis overshoot


def to_ogg(res, path, title):
    from scipy.signal import resample_poly
    a = res['audio']
    if res['kind'] == 'loop':
        end = res['loop_end'] + RATE // 2           # keep 0.5 s after the loop end (never played; seam check)
    else:
        mono = np.abs(a).max(axis=0)
        nz = np.nonzero(mono > 10 ** (-70 / 20))[0]
        end = int(nz[-1]) + RATE // 10 if len(nz) else len(mono)
    end = min(end, a.shape[1])
    y = resample_poly(a[:, :end].T, OUT_RATE, RATE, axis=0).astype(np.float32)
    peak = float(np.abs(y).max()) or 1.0
    g = min(GAIN, CEIL / peak)
    y *= g
    ls = int(round(res['loop_start'] * OUT_RATE / RATE))
    le = int(round(res['loop_end'] * OUT_RATE / RATE))
    pcm16 = np.round(np.clip(y, -1, 1) * 32767).astype(np.int16)
    md = ['-metadata', f'TITLE={title}', '-metadata', f'ARTIST={COMPOSER}', '-metadata', f'ALBUM={GAME}']
    if res['kind'] == 'loop':
        md += ['-metadata', f'LOOPSTART={ls}', '-metadata', f'LOOPLENGTH={le - ls}']
    os.makedirs(os.path.dirname(path), exist_ok=True)
    r = subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 's16le', '-ar', str(OUT_RATE), '-ac', '2', '-i', '-',
                        '-c:a', 'libvorbis', '-q:a', '5'] + md + [path], input=pcm16.tobytes())
    if r.returncode:
        raise RuntimeError('ffmpeg failed')
    return {'length': len(y) / OUT_RATE, 'loop_start': ls, 'loop_end': le, 'gain': g, 'peak': peak * g}


def render_to_cache(name):
    title = TITLES.get(name, name)
    res = render(name)
    st = analyse(res)
    path = os.path.join(CACHE, name + '.ogg')
    seam = None
    if res['kind'] == 'loop':
        mono = res['audio'].mean(axis=0)
        seam = band_db(mono, res['loop_end'], res['loop_start'])     # what follows the jump vs what the game plays
    info = to_ogg(res, path, title)
    info['seam_db'] = seam
    info['first_pass'] = res.get('first', 0) / RATE
    info.update(name=name, title=title, kind=res['kind'], notes=sum(st['notes_per_channel']),
                notes_per_channel=st['notes_per_channel'], ticks=st['ticks'])
    json.dump(info, open(os.path.join(CACHE, name + '.json'), 'w'), indent=1)
    del res
    return info


def line(info):
    if info['kind'] == 'loop':
        lp = (f"loop {info['loop_start'] / OUT_RATE:7.2f} s .. {info['loop_end'] / OUT_RATE:7.2f} s "
              f"(samples {info['loop_start']}..{info['loop_end']} @ {OUT_RATE})")
        if info.get('seam_db') is not None:
            lp += f"  seam {info['seam_db']:.2f} dB"
    else:
        lp = 'no loop (plays once)'
    return f"{info['name']:28s} {info['title']:26s} {info['length']:7.2f} s  {lp}"


def cmd_render(names):
    out = []
    for n in names:
        try:
            info = render_to_cache(n)
            print(line(info), flush=True)
            out.append(info)
        except Exception as e:                    # noqa: BLE001  (a broken stinger must not stop the batch)
            print(f'{n:28s} FAILED: {e!r}', flush=True)
    return out


def cmd_install(live, names, force=False):
    import shutil
    dest = os.path.join(live, 'Music', GAME)
    os.makedirs(dest, exist_ok=True)
    tracks = []
    for n in names:
        title = TITLES.get(n)
        if not title:
            continue
        meta = os.path.join(CACHE, n + '.json')
        if force or not os.path.exists(meta) or not os.path.exists(os.path.join(CACHE, n + '.ogg')):
            try:
                render_to_cache(n)
            except Exception as e:                # noqa: BLE001
                print(f'{n:28s} FAILED: {e!r}', flush=True)
                continue
        info = json.load(open(meta))
        shutil.copyfile(os.path.join(CACHE, n + '.ogg'), os.path.join(dest, title + '.ogg'))
        loop = info['kind'] == 'loop'
        bgm = {'LoopBegin': int(round(info['loop_start'] * 1000 / OUT_RATE)) if loop else 0,
               'LoopEnd': int(round(info['loop_end'] * 1000 / OUT_RATE)) if loop else 0}
        json.dump(bgm, open(os.path.join(dest, title + '.bgm'), 'w'))
        tracks.append({'file': title + '.ogg', 'title': title, 'original_game': GAME, 'composer': COMPOSER,
                       'sequence': n})
        print(line(info), flush=True)
    cred = os.path.join(dest, 'credits.json')
    old = []
    if os.path.exists(cred):
        try:
            old = [t for t in json.load(open(cred, encoding='utf-8')).get('tracks', [])
                   if t.get('file') not in {x['file'] for x in tracks}]
        except (ValueError, OSError):
            old = []
    json.dump({'game': GAME, 'composers': [COMPOSER],
               'note': 'Rendered from your own Super Mario 64 (US) ROM by tools/sm64/music.py',
               'tracks': sorted(old + tracks, key=lambda t: t['file'].lower())},
              open(cred, 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
    print(f'{len(tracks)} songs in {dest}')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('command', choices=['render', 'install', 'list'])
    ap.add_argument('names', nargs='*', help='sequence names (default: every song with a title)')
    ap.add_argument('--live', default=LIVE, help='play copy (default: %(default)s)')
    ap.add_argument('--force', action='store_true', help='install: render again even if cached')
    a = ap.parse_args()
    names = a.names or [n for n in seq_names() if n in TITLES]
    for n in names:
        if n not in sequences():
            ap.error(f'unknown sequence {n}')
    if a.command == 'list':
        for n in seq_names():
            print(n, TITLES.get(n, '-'), seq_banks(n))
    elif a.command == 'render':
        cmd_render(names)
    else:
        cmd_install(a.live, names, a.force)


if __name__ == '__main__':
    main()
