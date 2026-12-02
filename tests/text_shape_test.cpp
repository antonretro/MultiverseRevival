// World-language text (engine/ui/TextShape.h): UTF-8, Arabic shaping, right-to-left order, CJK line breaking.
// Build target: mvr_text_shape_tests (exit code 0 = all passed).
#include <cstdio>
#include <string>
#include <vector>
#include "engine/ui/TextShape.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

using V = std::vector<uint32_t>;

int main() {
    // UTF-8
    CHECK(text::decode("A\xC3\xA9\xE3\x81\x82\xF0\x9F\x8D\x84") == (V{'A', 0xE9, 0x3042, 0x1F344}), "decode: 1-4 byte characters");
    CHECK(text::decode("a\x80" "b") == (V{'a', 0x80, 'b'}), "decode: a lone high byte reads as itself");
    CHECK(text::encode(text::decode("\xE6\x97\xA5\xE6\x9C\xAC")) == "\xE6\x97\xA5\xE6\x9C\xAC", "encode: round trip");
    CHECK(text::hasMultibyte("\xC3\xA9") && !text::hasMultibyte("ab\x80") && !text::hasMultibyte("abc"), "hasMultibyte: real UTF-8 only");

    // Arabic shaping: "سلام" (seen lam alef meem) = seen initial, lam-alef final ligature, meem isolated.
    const V salam = text::shapeArabic({0x0633, 0x0644, 0x0627, 0x0645});
    CHECK(salam == (V{0xFEB3, 0xFEFC, 0xFEE1}), "shape: seen initial, lam-alef final ligature, meem isolated");
    // "بيت" (beh yeh teh): initial, medial, final
    CHECK(text::shapeArabic({0x0628, 0x064A, 0x062A}) == (V{0xFE91, 0xFEF4, 0xFE96}), "shape: initial, medial, final");
    // "دار" (dal alef reh): right-joining letters never join forward: all isolated except... dal iso, alef iso, reh iso
    CHECK(text::shapeArabic({0x062F, 0x0627, 0x0631}) == (V{0xFEA9, 0xFE8D, 0xFEAD}), "shape: right-joining letters do not link forward");
    // A mark between two letters does not break the join: beh + fatha + teh
    CHECK(text::shapeArabic({0x0628, 0x064E, 0x062A}) == (V{0xFE91, 0x064E, 0xFE96}), "shape: harakat are transparent");

    // Display order: Arabic reads right to left; Latin / digit runs keep their order.
    const V v1 = text::visual("\xD8\xA8\xD9\x8A\xD8\xAA");  // بيت
    CHECK(v1 == (V{0xFE96, 0xFEF4, 0xFE91}), "visual: an Arabic word is drawn right to left");
    const V v2 = text::visual("\xD8\xA8\xD9\x8A\xD8\xAA Mario 64");
    CHECK(v2.size() == 12 && v2[0] == 'M' && v2[4] == 'o' && v2[5] == ' ' && v2[6] == '6' && v2[7] == '4' && v2[9] == 0xFE96,
          "visual: 'Mario 64' stays left to right inside RTL text, placed before (left of) the Arabic word");
    CHECK(text::visual("(\xD8\xA8)")[0] == '(' && text::visual("(\xD8\xA8)")[2] == ')', "visual: brackets are mirrored in RTL");
    CHECK(text::visual("Mario") == (V{'M', 'a', 'r', 'i', 'o'}), "visual: LTR text is unchanged");

    // Line breaking
    auto toks = text::tokens("Hello world");
    CHECK(toks.size() == 2 && toks[0].text == "Hello" && toks[1].text == "world" && toks[1].spaceBefore, "tokens: words at spaces");
    toks = text::tokens("\xE3\x82\xB9\xE3\x83\x86\xE3\x83\xBC\xE3\x82\xB8\xE3\x80\x82");  // ステージ。
    CHECK(toks.size() == 3 && toks[1].text == "\xE3\x83\x86\xE3\x83\xBC" && toks[2].text == "\xE3\x82\xB8\xE3\x80\x82" && !toks[1].spaceBefore,
          "tokens: one CJK character per unit; the long mark and the full stop stay with the character before");
    toks = text::tokens("\xE3\x80\x8C\xE5\xA7\x8B\xE3\x80\x8D");  // 「始」
    CHECK(toks.size() == 1, "tokens: brackets stay with what they enclose");
    toks = text::tokens("Mario\xE3\x81\xAE");  // Marioの
    CHECK(toks.size() == 2 && toks[0].text == "Mario", "tokens: a break between Latin and CJK");
    const std::string s = "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E";  // 日本語
    const size_t cut = text::fittingPrefix(s, [](std::string_view p) { return p.size() <= 7; });
    CHECK(cut == 6, "fittingPrefix: cuts between whole characters");

    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
