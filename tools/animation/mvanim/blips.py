"""Character "voice blips" (Banjo-Kazooie / Animal Crossing style): every speech bubble babbles one synthesized syllable
per syllable of its text, in that character's own voice. 100% generated here, no recordings. Real voice clips in
art/sfx/voices/<Who>/ always win over blips (see Episode.emote / Episode.voice).
"""
import os, random, re, wave
from functools import lru_cache
import numpy as np

SR = 44100
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out', 'blip_cache')

# who -> (base pitch Hz, wave, syllable length s, pitch wobble, gap s)
VOICES = {
    'Mario':  (260, 'saw', 0.075, 0.18, 0.025),    # mid, bouncy
    'Luigi':  (330, 'saw', 0.085, 0.10, 0.035),    # higher, a bit nervous (wobble below)
    'Toad':   (520, 'square', 0.055, 0.22, 0.02),  # very high, squeaky
    'Noob':   (180, 'square', 0.09, 0.0, 0.03),    # flat robotic buzz
    'Goomba': (120, 'square', 0.10, 0.12, 0.04),   # low grumble
    'Bowser': (85, 'saw', 0.12, 0.10, 0.04),       # deep growl
    'Wario':  (150, 'saw', 0.10, 0.20, 0.03),      # gruff, greedy
    'Verity': (200, 'square', 0.07, 0.25, 0.025),  # a guy's voice, cheerful (real clips win when supplied)
}


def _wave(kind, f, n):
    t = np.arange(n) / SR
    ph = np.cumsum(f / SR * np.ones(n)) if np.isscalar(f) else np.cumsum(f / SR)
    if kind == 'square':
        return np.sign(np.sin(2 * np.pi * ph)) * 0.6
    return (2 * (ph % 1.0) - 1) * 0.7                       # saw


def _syllables(text):
    t = text.strip()
    if set(t) <= set('.'):
        return 3, 'mumble'
    if set(t) <= set('!?'):
        return max(1, min(3, len(t))), ('ask' if '?' in t else 'shout')
    words = re.findall(r"[A-Za-z']+", t)
    n = sum(max(1, len(re.findall(r'[aeiouyAEIOUY]+', w))) for w in words) or 1
    mood = 'ask' if t.endswith('?') else 'shout' if t.endswith('!') else 'say'
    return min(n, 10), mood


@lru_cache(maxsize=None)
def blip(who, text):
    """Path to a WAV of who babbling text (cached)."""
    base, kind, syl, wob, gap = VOICES.get(who, VOICES['Mario'])
    n, mood = _syllables(text)
    rnd = random.Random(f'{who}:{text}')
    if mood == 'mumble':
        syl, gap, base = syl * 1.8, gap * 3, base * 0.8
    parts = []
    for i in range(n):
        f0 = base * (1 + rnd.uniform(-wob, wob))
        if who == 'Luigi':
            f0 *= 1 + 0.06 * np.sin(i * 2.3)                    # nervous wobble
        last = i == n - 1
        L = int(SR * syl * (1.4 if last else 1.0))
        slide = np.linspace(1.0, 1.0, L)
        if last and mood == 'ask':
            slide = np.linspace(1.0, 1.45, L)
        elif last and mood == 'shout':
            slide = np.linspace(1.15, 0.9, L)
        elif mood == 'mumble':
            slide = np.linspace(1.0, 0.85, L)
        w = _wave(kind, f0 * slide, L)
        # a soft vowel-ish filter + envelope so it reads as a voice, not a beep
        w = np.convolve(w, np.ones(6) / 6, mode='same')
        env = np.minimum(1, np.linspace(0, 8, L)) * np.minimum(1, np.linspace(6, 0, L))
        parts.append(w * env)
        parts.append(np.zeros(int(SR * gap)))
    data = np.concatenate(parts) * (1.15 if mood == 'shout' else 1.0)
    data = np.clip(data, -1, 1)
    os.makedirs(CACHE, exist_ok=True)
    safe = re.sub(r'[^A-Za-z0-9]+', '_', text)[:24] or 'x'
    path = os.path.join(CACHE, f'{who}_{safe}_{abs(hash((who, text))) % 10**8}.wav')
    if not os.path.exists(path):
        pcm = (data * 32767 * 0.5).astype('<i2')
        st = np.repeat(pcm[:, None], 2, axis=1)
        with wave.open(path, 'wb') as wv:
            wv.setnchannels(2); wv.setsampwidth(2); wv.setframerate(SR)
            wv.writeframes(st.tobytes())
    return path
