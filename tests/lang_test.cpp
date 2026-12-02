// UI languages (engine/ui/Lang.h): accent folding for the ASCII game font, the data/ours/lang files, English fallback.
// Run: build/mvr_lang_tests [repo dir]   (exit code 0 = all passed; default repo dir ".")
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include "engine/ui/Lang.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

int main(int argc, char** argv) {
    // Folding: UTF-8 in, ASCII the font can draw out.
    CHECK(lang::foldText("Plain") == "Plain", "ASCII stays as it is");
    CHECK(lang::foldText("\xC3\x9C" "ber") == "Uber", "German: U-umlaut -> U");
    CHECK(lang::foldText("Gro\xC3\x9F") == "Gross", "German: sharp s -> ss");
    CHECK(lang::foldText("Peque\xC3\xB1o") == "Pequeno", "Spanish: n-tilde -> n");
    CHECK(lang::foldText("\xC3\x89" "chelle") == "Echelle", "French: E-acute -> E");
    CHECK(lang::foldText("\xC5\x81\xC3\xB3" "d\xC5\xBA") == "Lodz", "Polish (Latin Extended-A): L-stroke, o-acute, z-acute");
    CHECK(lang::foldText("\xC5\x92uvre") == "Ouvre", "OE ligature (U+0152) -> O");
    CHECK(lang::foldText("\xE3\x81\x82") == "?", "a letter the font has no form for -> ?");
    CHECK(lang::foldText("ab\xC3") == "ab?", "a cut-off UTF-8 sequence -> ?");

    // No directory: English only, any set() but English fails.
    lang::setDirectory("");
    CHECK(lang::available().size() == 1 && lang::available()[0].code == "en", "no lang folder: English only");
    CHECK(!lang::set("de") && lang::current() == "en", "no lang folder: a language does not load");
    CHECK(std::strcmp(lang::tr("Save"), "Save") == 0, "English: tr gives the English text");

    const std::filesystem::path repo = argc > 1 ? argv[1] : ".";
    lang::setDirectory((repo / "data" / "ours" / "lang").string());
    const auto langs = lang::available();
    CHECK(langs.size() >= 12 && langs[0].code == "en", "the shipped files: English plus 11 languages");
    for (const char* code : {"ja", "zh-Hans", "zh-Hant", "ko", "ar"}) {
        bool found = false;
        for (const auto& l : langs) found = found || l.code == code;
        CHECK(found, (std::string("world language listed: ") + code).c_str());
    }
    CHECK(lang::set("ja") && std::strcmp(lang::tr("Save"), "\xE3\x82\xBB\xE3\x83\xBC\xE3\x83\x96") == 0, "Japanese: Save -> セーブ");
    CHECK(lang::trv("OPTIONS") == "\xE3\x82\xAA\xE3\x83\x97\xE3\x82\xB7\xE3\x83\xA7\xE3\x83\xB3", "Japanese: the title's OPTIONS (kit text path, trv)");
    CHECK(!lang::rtl(), "Japanese is left to right");
    CHECK(lang::set("ar") && lang::rtl() && std::string(lang::tr("Save")) == "\xD8\xAD\xD9\x81\xD8\xB8", "Arabic: Save -> حفظ, right to left");
    CHECK(lang::set("zh-Hant") && std::string(lang::tr("Save")) == "\xE5\x84\xB2\xE5\xAD\x98", "Traditional Chinese: Save -> 儲存");
    bool haveDe = false;
    for (const auto& l : langs) haveDe = haveDe || (l.code == "de" && lang::foldText(l.name) == "Deutsch");
    CHECK(haveDe, "German is listed by its own name");

    CHECK(lang::set("de") && lang::current() == "de", "German loads");
    CHECK(std::strcmp(lang::tr("Save"), "Speichern") == 0, "German: Save -> Speichern");
    CHECK(std::strcmp(lang::tr("Open"), "\xC3\x96" "ffnen") == 0, "German: Open -> real UTF-8 (the kit's TrueType face draws it)");
    CHECK(lang::pixelSafe(lang::tr("Open")) == "Offnen", "German: the ASCII pixel font gets it folded (pixelSafe)");
    CHECK(lang::pixelSafe("a\x80" "b") == "a\x80" "b", "pixelSafe: a lone high byte (a pixel-font icon code) is kept");
    CHECK(std::strcmp(lang::tr("Not a translated string"), "Not a translated string") == 0, "untranslated text stays English");
    CHECK(!lang::set("xx") && lang::current() == "en" && std::strcmp(lang::tr("Save"), "Save") == 0, "a missing language falls back to English");
    for (const auto& l : langs) {
        if (l.code == "en") continue;
        CHECK(lang::set(l.code) && std::strcmp(lang::tr("Save"), "Save") != 0, ("every file loads and translates Save: " + l.code).c_str());
    }
    lang::set("en");
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
