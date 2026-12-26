#pragma once
#include <vector>

namespace mvr {

// 6005 Boss Bridge + 6006 Axe: the SMB1 castle ending. Mario touches the axe, the chain snaps, the bridge drops tile by
// tile from its far end, Bowser (held in the air meanwhile) falls and the stage ends.
// Original: BossBridge (EventFactory case 0x1775) ctor @ 0x005947d0, properties vf2 @ 0x005949b0, size vf232 @ 0x00594bd0,
// box vf230 @ 0x00594ad0, break step vf103 @ 0x00594d40, draw vf40 @ 0x005950b0; BossBridgeAxe (case 0x1776) ctor
// @ 0x00595420, frame vf223 @ 0x005955e0, draw vf40 @ 0x00595ba0; GameStateCutBridge (0x25) vf3 @ 0x004efa00,
// vf4 @ 0x004f0320. Status: confirmed unless marked.
//   properties   Length (default 5), Chain (default true)                                                     (confirmed)
//   size         Length * 16 wide, 16 tall; the box is x-8 .. x-8+16*Length, y-15 .. y (x = first tile centre, y = bottom)
//                                                                                                              (confirmed)
//   art          MapObject.sprite 26 per tile (anchored bottom-centre), 27 chain on the last tile, one tile up;
//                the chain is only drawn while Chain is set                                                   (confirmed frames; layer inferred)
//   cut          age 0: the chain snaps (Chain off, "BreakBridge"); then every 4th tick (age % 4 == 0) the last
//                tile goes (Length - 1) and a piece falls                                                     (confirmed)
//   when empty   "BowserFall"; whatever stands on the bridge is let go to fall; 64 ticks later the stage jingle starts
//                ("CastleComplete") and the stage ends 600 ticks after that (classic mode)                    (confirmed numbers)
//   pieces       fall with the stage gravity, the chain bits get a sideways kick of -1 / 0 / 1                 (kick confirmed: rand % 3 - 1;
//                                                                                                              gravity, speed inferred)
class BossBridge {
public:
    struct Piece {
        float x, y, vx, vy;  // feet position of a 16x16 tile (or a chain bit), speed
        int frame;           // MapObject.sprite 26 tile / 27 chain
    };

    BossBridge(float x, float y, int length = 5, bool chain = true, unsigned seed = 6005);

    void startCut() { if (age_ < 0) age_ = 0; }
    bool cutting() const { return age_ >= 0; }
    bool empty() const { return length_ <= 0; }
    // Advances the cut and the falling pieces. True on the tick the chain snaps and on every tick a tile drops.
    bool tick(float stageGravity);

    float x() const { return x_; }
    float y() const { return y_; }
    int length() const { return length_; }
    bool chain() const { return chain_; }
    int age() const { return age_; }
    int tileX() const;  // first solid tile column
    int tileY() const;  // the solid row
    // The last tile's chain position (feet) and the box.
    float chainX() const { return x_ + (initialLength_ - 1) * 16.0f; }
    float chainY() const { return y_ - 16.0f; }
    float left() const { return x_ - 8.0f; }
    float right() const { return x_ - 8.0f + 16.0f * length_; }
    float top() const { return y_ - 15.0f; }
    const std::vector<Piece>& pieces() const { return pieces_; }

    static constexpr int kBreakEvery = 4, kTileFrame = 26, kChainFrame = 27;
    static constexpr int kJingleDelay = 64, kEndDelay = 600;

private:
    unsigned rand();
    float x_, y_;
    int length_, initialLength_;
    bool chain_;
    int age_ = -1;
    unsigned seed_;
    std::vector<Piece> pieces_;
};

// 6006 Axe: the pick-up at the bridge's end. Touching it starts the cut (GameStateCutBridge).
// Frames MapObject.sprite 28, 29, 30, 29 on the stage clock % 48 (< 24, < 32, < 40, else)                      (confirmed)
// Box 16 x 16 (46 tall in the non-classic modes), centred on x, y = bottom                                     (confirmed size; centring inferred)
struct BossBridgeAxe {
    float x, y;
    bool used = false;
    // AxeVersion (Demo 2.1 FUN_004db0d0 / FUN_004db230) [C]: 0 = the small axe in the Classic pack, else the big one; 1 big; 2 small.
    // The big one is frames 66, 67, 68, 67 on the same clock and 46 px tall.
    int version = 0;
    static constexpr int kSmallFrame = 28, kBigFrame = 66;
    bool big(bool classic) const { return version == 1 || (version != 2 && !classic); }
    int frame(unsigned long long tick, bool big = false) const {
        const int t = static_cast<int>(tick % 48);
        return (big ? kBigFrame : kSmallFrame) + (t < 24 ? 0 : t < 32 ? 1 : t < 40 ? 2 : 1);
    }
    bool touches(float l, float t, float r, float b, bool big = false) const {
        return l <= x + 8 && x - 8 <= r && t <= y && y - (big ? 46 : 16) <= b;
    }
};

}  // namespace mvr
