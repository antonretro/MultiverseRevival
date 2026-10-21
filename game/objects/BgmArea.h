#pragma once
#include <string>

namespace mvr {

// 6050 BGM Area: while Mario's centre is inside the rectangle, the area's BGM replaces the stage BGM.
// Original: BgmArea (v7.8 class name). v7.8: props vf2 @ 0x004637d0, runtime vf38 @ 0x00463a70, rect vf265 @ 0x00464420;
// BGM selector FUN_005b4890. Demo 2.1: event factory case 0x17a2.
//   properties   Width, Height (tiles, min 1, default 10 / 16), BGM (string)                       (confirmed)
//   rect         x ± Width * 8, y - Height * 16 + 1 .. y (x, y = placed feet position)             (confirmed)
//   BGM          "Name" = a track of the stage's style; "Style:Name[:flag]" = that style's track;
//                a third part "1" sets a flag                                                     (confirmed; the flag's
//                                                                                                  meaning unknown, ignored here)
//   enter        stage area BGM = this BGM; leave: cleared if it is still this one -> stage BGM    (confirmed)
//   priority     P-switch > Starman > Giant > area BGM > stage BGM                                 (confirmed)
//   WholeStage   Demo 2.1 adds a "WholeStage" flag (props @_global.c:180232, field +0x164, editor group
//                "Alternative area option"): the area is the whole stage                           (key confirmed;
//                                                                                                  meaning inferred from the name)
//   overlapping  a BGM Area overlapping another one that has a BGM is disabled                     (confirmed, editor
//                                                                                                  check; applied in play: inferred)
//   no fade                                                                                        (inferred)
class BgmArea {
public:
    BgmArea(float feetX, float feetY, int widthTiles, int heightTiles, std::string bgm, bool wholeStage = false);

    bool contains(float x, float y) const { return whole_ || (x >= l_ && x <= r_ && y >= t_ && y <= b_); }
    bool overlaps(const BgmArea& o) const { return l_ <= o.r_ && o.l_ <= r_ && t_ <= o.b_ && o.t_ <= b_; }
    const std::string& bgm() const { return bgm_; }
    // Split "Style:Name[:flag]": style "" = the stage's own.
    const std::string& style() const { return style_; }
    const std::string& track() const { return track_; }
    bool enabled = true;

private:
    float l_, t_, r_, b_;
    bool whole_;
    std::string bgm_, style_, track_;
};

}  // namespace mvr
