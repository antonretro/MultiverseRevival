"""Batch 2 melody check: same references and rule as similarity_check.py (>= 4 identical consecutive intervals = too close)."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from similarity_check import REFS, UNCHECKED, intervals, longest_run, lines
import songs_batch2 as sb


def ours():
    out = []
    s, *_ = sb.castle()
    out += lines(s, 0, "Castle lead", [(2, 10, "A"), (26, 34, "C")]) + lines(s, 4, "Castle bassoon", [(18, 26, "B")])
    s, *_ = sb.underwater()
    out += lines(s, 0, "Underwater lead", [(2, 18, "A"), (18, 34, "B")])
    s, *_ = sb.starman()
    out += lines(s, 0, "Starman lead", [(1, 9, "")])
    s, *_ = sb.pswitch()
    out += lines(s, 0, "PSwitch riff", [(1, 9, "")])
    for fn, lab, ch in [(sb.hurry_up, "HurryUp brass", 0), (sb.hurry_up, "HurryUp xylo", 1), (sb.goal_post, "HitGoalPost", 0),
                        (sb.goal_box, "HitGoalBox", 0), (sb.goal_orb, "HitGoalOrb", 0), (sb.castle_clear, "CastleComplete", 0),
                        (sb.game_over, "GameOver", 0)]:
        s, _ = fn()
        out += lines(s, ch, lab, [(0, 3, "")])
    return out


if __name__ == "__main__":
    worst = []
    for lab, ps in ours():
        iv = intervals(ps)
        for rn, rp in REFS.items():
            e, t = longest_run(iv, intervals(rp)), longest_run(iv, intervals(rp), 1)
            worst.append((e, t, lab, rn))
            if e >= 3:
                print(f"{lab:24s} {rn:32s} exact {e}  +-1 {t}{'  <-- CLOSE' if e >= 4 else ''}")
    worst.sort(reverse=True)
    print("max exact run:", worst[0])
    print("not encoded:", "; ".join(UNCHECKED))
