// Theme pack downloads, Beta 7 (game/packs/PackCrypto.h, PackDownload.h): SHA-256 / SHA-512 against FIPS 180 vectors,
// ed25519 against RFC 8032 and a list signed with the real key (tools/ed25519_ref.py), the signed-list check, packs.json
// parsing per platform, url resolving, download order, pending updates. No network.
// build/mvr_theme_pack_download_tests
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "game/packs/PackCrypto.h"
#include "game/packs/PackDownload.h"
#include "game/packs/WelcomeBack.h"

namespace fs = std::filesystem;
using namespace mvr::packs;

static int failures = 0;
#define CHECK(c, what) do { if (!(c)) { std::printf("FAIL: %s\n", what); ++failures; } } while (0)

static std::vector<uint8_t> unhex(const std::string& h) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < h.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoi(h.substr(i, 2), nullptr, 16)));
    return out;
}

int main() {
    {
        Sha256 h;
        h.update("abc", 3);
        CHECK(h.hex() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256 abc");
        Sha256 m;  // one million 'a' in odd-sized pieces (block boundaries)
        std::string a(777, 'a');
        size_t left = 1000000;
        while (left) {
            const size_t n = std::min(left, a.size());
            m.update(a.data(), n);
            left -= n;
        }
        CHECK(m.hex() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "sha256 million a");
        Sha512 s;
        s.update("abc", 3);
        uint8_t d[64];
        s.finish(d);
        CHECK(toHex(d, 64) == "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f",
              "sha512 abc");
    }
    {
        // RFC 8032 7.1 TEST 1 and TEST 2
        auto pk1 = unhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
        auto sg1 = unhex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
        CHECK(ed25519Verify(pk1.data(), "", 0, sg1.data()), "rfc8032 test 1");
        auto pk2 = unhex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c");
        auto sg2 = unhex("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");
        const uint8_t m2 = 0x72;
        CHECK(ed25519Verify(pk2.data(), &m2, 1, sg2.data()), "rfc8032 test 2");
        const uint8_t m2b = 0x73;
        CHECK(!ed25519Verify(pk2.data(), &m2b, 1, sg2.data()), "changed message fails");
        sg2[5] ^= 1;
        CHECK(!ed25519Verify(pk2.data(), &m2, 1, sg2.data()), "changed signature fails");
        CHECK(!ed25519Verify(pk1.data(), &m2, 1, sg1.data()), "wrong key fails");
        // RFC 8032 7.1 TEST 3 (a 2-byte message)
        auto pk3 = unhex("fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025");
        auto sg3 = unhex("6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a");
        const uint8_t m3[2] = {0xaf, 0x82};
        CHECK(ed25519Verify(pk3.data(), m3, 2, sg3.data()), "rfc8032 test 3");
        // Malleability: TEST 1's signature with S + L (the group order) is the same point maths but must be refused.
        auto sg1m = unhex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901554c8c7872aa064e049dbb3013fbf29380d25bf5f0595bbe24655141438e7a101b");
        CHECK(!ed25519Verify(pk1.data(), "", 0, sg1m.data()), "non-canonical S (S + L) refused");
        std::vector<uint8_t> zero(64, 0);
        CHECK(!ed25519Verify(pk1.data(), "", 0, zero.data()), "all-zero signature refused");
    }
    {
        // The game's own key (PackKey.h) over a list signed by tools/make_theme_packs.py --sign.
        const std::string list = "{\"format\":1,\"packs\":[]}";
        const auto sig = unhex("1abea349848c48120dc6470bf56ee66c9fa9abff8f995de743156fbe75c5bfdbc843ac92993c05de042d531e4da6967e8f9814d94f6859f57912fc002324120d");
        const std::string s(sig.begin(), sig.end());
        CHECK(packListSigned(list, s), "list signed with the built-in key");
        CHECK(!packListSigned(list + " ", s), "edited list refused");
        CHECK(!packListSigned(list, s.substr(0, 63)), "short signature refused");
    }
    {
        const std::string h64(64, 'a');
        const std::string text = R"({"format":1,"updated":"2026-12-14","packs":[
          {"id":"SMB3","kind":"style","name":"Super Mario Bros. 3","version":"1.0","size":100,"sha256":")" + h64 + R"(",
           "urls":["packs/SMB3-1.0.mvrpack"],"credits":["neoarc",{"name":"Gato"}],
           "platforms":{"3ds":{"size":50,"sha256":")" + std::string(64, 'b') + R"(","urls":["packs/3ds/SMB3-1.0.mvrpack"]},"wii":null}},
          {"id":"Big","kind":"style","size":5,"sha256":")" + h64 + R"(","urls":["packs/Big.mvrpack"],"requires":["SMB3"]},
          {"id":"NoHash","size":5,"sha256":"xyz","urls":["a"]}]})";
        PackList pc, p3, pw;
        std::string err;
        CHECK(parsePackList(text, "", pc, err) && pc.packs.size() == 2, "pc list (bad hash entry left out)");
        CHECK(pc.find("SMB3") && pc.find("SMB3")->size == 100 && pc.find("SMB3")->credits.size() == 2, "pc build");
        CHECK(parsePackList(text, "3ds", p3, err) && p3.find("SMB3") && p3.find("SMB3")->size == 50 &&
                  p3.find("SMB3")->urls[0] == "packs/3ds/SMB3-1.0.mvrpack", "3ds build");
        CHECK(parsePackList(text, "wii", pw, err) && !pw.find("SMB3") && pw.find("Big"), "wii: null = not offered");
        PackList bad;  // its own list: a refused parse clears what it was given (pc is still needed below)
        CHECK(!parsePackList("{\"format\":2,\"packs\":[]}", "", bad, err), "newer list format refused");
        CHECK(!parsePackList("nope", "", bad, err), "garbage refused");
        CHECK(!parsePackList("{\"format\":\"1\",\"packs\":[]}", "", bad, err), "a wrong-typed format is refused, not thrown");
        const std::vector<std::string> order = downloadOrder(pc, {"Big"}, {});
        CHECK(order.size() == 2 && order[0] == "SMB3" && order[1] == "Big", "requirement downloaded first");
        CHECK(downloadOrder(pc, {"Big", "SMB3"}, {"SMB3"}) == std::vector<std::string>{"Big"}, "installed skipped");
        // The shared core: SMB lives in MarioCore, and every style downloads MarioCore first.
        const std::string core = R"({"format":1,"updated":"2026-12-14","packs":[
          {"id":"MarioCore","kind":"core","styles":["SMB"],"size":9,"sha256":")" + h64 + R"(","urls":["packs/MarioCore.mvrpack"]},
          {"id":"SMW","kind":"style","styles":["SMW"],"requires":["MarioCore"],"size":9,"sha256":")" + h64 + R"(","urls":["s"]},
          {"id":"Costume001","kind":"costume","styles":["SMB"],"size":9,"sha256":")" + h64 + R"(","urls":["c"]}]})";
        PackList cl;
        CHECK(parsePackList(core, "", cl, err), "core list");
        CHECK(cl.findStyle("SMB") && cl.findStyle("SMB")->id == "MarioCore", "SMB is found in MarioCore (not a costume)");
        CHECK(cl.findStyle("SMW") && cl.findStyle("SMW")->id == "SMW" && !cl.findStyle("SMB3"), "a style finds its own pack");
        CHECK(downloadOrder(cl, {"SMW"}, {}) == (std::vector<std::string>{"MarioCore", "SMW"}), "core downloaded first");
        CHECK(downloadOrder(cl, {"SMW"}, {"SMW"}) == std::vector<std::string>{"MarioCore"}, "repair shared files only");
        CHECK(downloadOrder(cl, {"SMW"}, {"SMW", "MarioCore"}).empty(), "existing style and music reused");
        ListEntry second = *cl.find("SMW");
        second.id = "Other";
        cl.packs.push_back(second);
        CHECK(downloadOrder(cl, {"Other", "SMW", "Other"}, {}) ==
              (std::vector<std::string>{"MarioCore", "Other", "SMW"}), "two styles share one core");
        CHECK(downloadOrder(cl, {"SMW", "Other"}, {"SMW", "MarioCore"}) ==
              std::vector<std::string>{"Other"}, "only the new style is needed");
    }
    {
        const std::string L = "https://themes.antonretro.com/packs.json";
        CHECK(resolveUrl(L, "packs/X.mvrpack") == "https://themes.antonretro.com/packs/X.mvrpack", "relative");
        CHECK(resolveUrl("http://themes.antonretro.com/wii/packs.json", "packs/3ds/X.mvrpack") ==
                  "http://themes.antonretro.com/wii/packs/3ds/X.mvrpack", "wii relative");
        CHECK(resolveUrl(L, "../x").empty() && resolveUrl(L, "/x").empty(), "no climbing out");
        CHECK(resolveUrl(L, "https://evil.example/x").empty(), "other host refused");
        CHECK(resolveUrl(L, "http://themes.antonretro.com/x").empty(), "absolute http refused");
        CHECK(!resolveUrl(L, "https://drive.usercontent.google.com/download?id=1").empty(), "drive allowed");
    }
    {
        const fs::path dir = fs::temp_directory_path() / "mvr_theme_pack_download_test";
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
        std::ofstream(dir / "A.mvrpack") << "old";
        std::ofstream(dir / "A.mvrpack.new") << "new";
        CHECK(promotePending(dir) == 1, "one pending update");
        std::ifstream f(dir / "A.mvrpack");
        std::string s;
        f >> s;
        CHECK(s == "new" && !fs::exists(dir / "A.mvrpack.new"), "pending update replaced the old pack");
        f.close();
        // A from-file update waiting as .new carries its "installed from file" mark along when it goes live.
        std::ofstream(dir / "A.mvrpack.new") << "newer";
        std::ofstream(dir / "A.mvrpack.new.local") << "A copy.mvrpack\n";
        CHECK(promotePending(dir) == 1 && fs::exists(dir / "A.mvrpack.local") && !fs::exists(dir / "A.mvrpack.new.local"),
              "the waiting mark moves with the pack");
        fs::remove_all(dir, ec);
    }
    {  // Welcome back (game/packs/WelcomeBack.h): upgrading from Beta 6 offers the styles of the player's own levels.
        CHECK(offerWelcomeBack("1.0 Beta 6", true, "1.0 Beta 7"), "Beta 6 -> 7 offers");
        CHECK(offerWelcomeBack("", true, "1.0 Beta 7"), "a pre-Beta-4 config offers");
        CHECK(!offerWelcomeBack("", false, "1.0 Beta 7"), "a fresh install never offers");
        CHECK(!offerWelcomeBack("1.0 Beta 7", true, "1.0 Beta 7"), "same version: no");
        CHECK(!offerWelcomeBack("1.0 Beta 7", true, "1.0"), "a later update: no");
        PackList list;
        auto add = [&](const char* id, const char* kind, std::vector<std::string> styles, std::vector<std::string> req, uint64_t size) {
            ListEntry e;
            e.id = id; e.kind = kind; e.name = std::string(id) + " name"; e.styles = std::move(styles); e.requires_ = std::move(req); e.size = size;
            list.packs.push_back(e);
        };
        add("MarioCore", "core", {"SMB"}, {}, 90u << 20);
        add("SMB3", "style", {}, {"MarioCore"}, 4u << 20);
        add("SMW", "style", {}, {"MarioCore"}, 2u << 20);
        add("Candy", "style", {}, {}, 1u << 20);
        // Saved levels: SMW twice, SMB3 once, SMB (in MarioCore), CandyArcade (built in), an unknown style.
        const std::vector<std::string> used{"SMB3", "SMW", "SMW", "SMB", "CandyArcade", "Nope", ""};
        auto here = [](const std::string& s) { return s == "CandyArcade"; };
        WelcomeBackOffer o = welcomeBackOffer(list, used, {}, here);
        CHECK(o.ids.size() == 3 && o.ids[0] == "MarioCore", "MarioCore first, each pack once");
        CHECK(o.names.size() == 3 && o.names[0] == "SMW name" && o.names[1] == "SMB3 name", "most-used style named first");
        CHECK(o.bytes == (96u << 20), "total size");
        o = welcomeBackOffer(list, used, {"MarioCore"}, here);
        CHECK(o.ids.size() == 2 && o.bytes == (6u << 20), "an installed pack is not offered again");
        CHECK(welcomeBackOffer(list, {"CandyArcade"}, {}, here).empty(), "only built-in styles: nothing to offer");
        CHECK(welcomeBackOffer(PackList{}, used, {}, here).empty(), "no list (offline): nothing to offer");
        CHECK(sizeText(96u << 20) == "96.0 MB" && sizeText(830 * 1024) == "830 KB", "sizeText");
        // Beta 7 review: "have" = installed and current. MarioCore current is never fetched again for a style; an older
        // SMB3 is an update; a pack the list does not carry stays installed.
        list.packs[1].version = "2.0";  // SMB3 on the server
        list.packs[0].version = "1.0";  // MarioCore
        const InstalledVersions inst{{"MarioCore", "1.0"}, {"SMB3", "1.0"}, {"Local", "9"}};
        const std::vector<std::string> cur = upToDate(list, inst);
        CHECK(cur.size() == 2 && cur[0] == "MarioCore" && cur[1] == "Local", "upToDate: current and unlisted packs");
        CHECK(outdated(list, inst, "SMB3") && !outdated(list, inst, "MarioCore") && !outdated(list, inst, "SMW"), "outdated");
        const std::vector<std::string> order = downloadOrder(list, {"SMB3", "SMW"}, cur);
        CHECK(order.size() == 2 && order[0] == "SMB3" && order[1] == "SMW", "an update and a new style, MarioCore not again");
        CHECK(upToDate(list, {{"SMB3", "1.0"}, {"SMB3", "2.0"}}).size() == 1, "a current copy beside an old one counts");
        CHECK(outdated(list, {{"SMB3", "odd build"}}, "SMB3") && !outdated(list, {{"SMB3", "3.0"}}, "SMB3"),
              "an unreadable different version is an update; a newer one is current");
        const std::string q = welcomeBackQuestion(welcomeBackOffer(list, used, {}, here));
        CHECK(q.find("3 styles") != std::string::npos && q.find("96.0 MB") != std::string::npos, "question names count and size");
    }
    if (failures == 0) std::printf("theme pack download tests passed\n");
    return failures == 0 ? 0 : 1;
}
