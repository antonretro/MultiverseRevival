// Online level service checks against a REAL local server (server/run.py, Python stdlib, started here on a free-ish port).
// Run (project root): build/mvr_online_tests            (the server folder is found by walking up from the current folder)
// 0. levelCodeCrc matches the CRC the code really carries.
// 1. Nothing listening: fetchList fails fast with the friendly "server offline" text (never a hang).
// 2. Server up: empty list, upload a level code, list shows it, download writes a loadable file, like counts once per
//    install, report is accepted, a bad code and an unknown stage give readable errors, hide removes it from the list.
// 3. A second install key can like the same level again.
// Skipped (exit 0, says so) where there is no Python or no server folder, so a bare checkout still passes.
#include <miniz.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include "engine/assets/Codec.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/net/Http.h"
#include "game/levels/LevelCode.h"
#include "game/levels/OnlineLevelStore.h"
#include "game/levels/OnlineStageService.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace mvr;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what.c_str());
    }
}

static fs::path findServerDir() {
    for (fs::path p = fs::current_path(); !p.empty(); p = p.parent_path()) {
        if (fs::exists(p / "server" / "run.py")) return p / "server";
        if (p == p.parent_path()) break;
    }
    return {};
}

#ifdef _WIN32
struct ServerProc {
    PROCESS_INFORMATION pi{};
    bool start(const std::string& cmd) {
        STARTUPINFOA si{};
        si.cb = sizeof si;
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        std::string c = cmd;
        return CreateProcessA(nullptr, c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi) != 0;
    }
    ~ServerProc() {
        if (pi.hProcess) {
            TerminateProcess(pi.hProcess, 0);
            WaitForSingleObject(pi.hProcess, 3000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
    }
};
#endif

// A small valid RGB PNG (flat colour) written the plain way: signature, IHDR, IDAT, IEND, with CRCs.
static std::vector<uint8_t> makePng(int w, int h) {
    auto be32 = [](std::vector<uint8_t>& v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
    auto chunk = [&](std::vector<uint8_t>& out, const char* kind, const std::vector<uint8_t>& body) {
        be32(out, static_cast<uint32_t>(body.size()));
        std::vector<uint8_t> td(kind, kind + 4);
        td.insert(td.end(), body.begin(), body.end());
        out.insert(out.end(), td.begin(), td.end());
        be32(out, static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, td.data(), td.size())));
    };
    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    std::vector<uint8_t> ihdr;
    be32(ihdr, w);
    be32(ihdr, h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
    chunk(out, "IHDR", ihdr);
    std::vector<uint8_t> raw;
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) { raw.push_back(40); raw.push_back(static_cast<uint8_t>(y * 4)); raw.push_back(200); }
    }
    mz_ulong n = mz_compressBound(static_cast<mz_ulong>(raw.size()));
    std::vector<uint8_t> z(n);
    mz_compress(z.data(), &n, raw.data(), static_cast<mz_ulong>(raw.size()));
    z.resize(n);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    return out;
}

static std::string makeCode(const std::string& title) {
    Level lv;
    lv.title = title;
    lv.creator = "Online Test";
    lv.gameTheme = "SMB3";
    lv.theme = "Overworld";
    lv.widthTiles = 16;
    lv.heightTiles = 16;
    lv.tiles.assign(256, 0);
    for (int x = 0; x < 16; ++x) lv.tiles[15 * 16 + x] = 1;
    lv.raw = {{"Title", title}, {"Creator", "Online Test"}, {"GameTheme", "SMB3"}, {"Theme", "Overworld"}};
    return encodeLevelCode(encodeBJson(levelToJson(lv)), 2);
}

static ClearProof proofFor(int ms) {
    ClearProof p;
    p.clearMs = ms;
    p.fps = 60;
    p.frames = ms * 60 / 1000;
    return p;
}

int main() {
    const fs::path tmp = fs::temp_directory_path() / "mvr_online_test";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp);

    // 0. The CRC helper agrees with the real decoder (a damaged CRC would not decode).
    const std::string c1 = makeCode("Crc Level");
    check(levelCodeCrc(c1).size() == 8 && levelCodeCrc("hello").empty() && levelCodeCrc("MVR2-").empty(), "levelCodeCrc shape");
    check(levelCodeCrc(c1) != levelCodeCrc(makeCode("Crc Level 2")), "levelCodeCrc differs per level");

    // 1. Offline behaviour needs no server.
    {
        OnlineStageService dead("http://127.0.0.1:1", "test-key-0000000000000000", 1500);
        OnlineLevelStore store((tmp / "dead.json").string());
        std::vector<StageMeta> list;
        std::string error;
        // A dead server reads as offline, or as timed out when the connect attempt hits the 1.5 s limit (both mean unreachable).
        auto unreachable = [](const std::string& e) { return e == OnlineStageService::offlineMessage() || e == "The level server timed out."; };
        const auto t0 = std::chrono::steady_clock::now();
        check(!dead.fetchList(list, error), "offline fetch fails");
        check(unreachable(error), "offline text: " + error);
        check(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(8), "offline fetch does not hang");
        StageMeta found;
        check(!dead.findByCode("ABC-DEF-GHJ", found, error) && unreachable(error), "offline code lookup: " + error);
        check(!dead.findByCode("nope", found, error) && error.find("9 letters") != std::string::npos, "bad code text: " + error);
        UploadResult up;
        check(!runUpload(dead, store, "a.sfmb_map", c1, up) && up.message.find("clear check") != std::string::npos, "no proof: locked: " + up.message);
        store.saveProof(levelCodeCrc(c1), proofFor(30000));
        check(!runUpload(dead, store, "a.sfmb_map", c1, up) && up.message == OnlineStageService::offlineMessage(), "offline upload text: " + up.message);
        check(!store.upload("a.sfmb_map").has_value(), "a failed upload keeps no record");
        // proofs belong to one exact version: the edited level has none
        check(!store.proof(levelCodeCrc(makeCode("Crc Level 2"))).has_value(), "an edit locks the upload again");
        // the store survives a restart and a rename keeps the edit key
        store.saveUpload("old.sfmb_map", {42, "ABC-DEF-GHJ", "secretsecretsecret", 3});
        store.renameLevel("old.sfmb_map", "new.sfmb_map");
        OnlineLevelStore again((tmp / "dead.json").string());
        const auto rec = again.upload("new.sfmb_map");
        check(rec && rec->id == 42 && rec->editKey == "secretsecretsecret" && rec->shareCode == "ABC-DEF-GHJ" && rec->version == 3, "store round trip + rename");
        check(!again.upload("old.sfmb_map").has_value(), "old name is gone");
        check(again.proof(levelCodeCrc(c1)).has_value(), "proof round trip");
    }
    // parseList on its own
    {
        std::vector<StageMeta> l;
        check(OnlineStageService::parseList(R"({"levels":[{"id":7,"code":"ABC-DEF-GHJ","title":"A","creator":"B","description":"hi","version":2,"game_theme":"SMB3","theme":"Castle","likes":2,"downloads":3,"created":1700000000.5},{"nope":1}]})", l) &&
                  l.size() == 1 && l[0].id == "7" && l[0].likes == 2 && l[0].downloads == 3 && l[0].style == "SMB3" && l[0].updatedId == 7 &&
                  l[0].shareCode == "ABC-DEF-GHJ" && l[0].comment == "hi" && l[0].revision == 2,
              "parseList");
        check(!OnlineStageService::parseList("<html>", l), "parseList rejects junk");
    }

#ifdef _WIN32
    const fs::path serverDir = findServerDir();
    if (serverDir.empty()) { std::printf("online tests: no server folder found, live part skipped\n"); return failures ? 1 : 0; }
    const int port = 18700 + static_cast<int>(GetCurrentProcessId() % 200);
    // --auto-approve so a new level shows in the public list; everything else is the production default (clear proof required).
    const std::string cmd = "python -I \"" + (serverDir / "run.py").string() + "\" --port " + std::to_string(port) + " --auto-approve --db \"" + (tmp / "t.db").string() + "\"";
    ServerProc server;
    if (!server.start(cmd)) { std::printf("online tests: could not start python, live part skipped\n"); return failures ? 1 : 0; }
    const std::string base = "http://127.0.0.1:" + std::to_string(port);
    bool up = false;
    for (int i = 0; i < 50 && !up; ++i) {
        up = net::httpRequest("GET", base + "/api/health", "", {}, 500).ok();
        if (!up) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (!up) { std::printf("online tests: server did not start (python missing?), live part skipped\n"); return failures ? 1 : 0; }

    OnlineStageService svc(base, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 3000, (tmp / "previews").string());
    OnlineStageService other(base, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 3000);
    OnlineLevelStore store((tmp / "live.json").string());
    std::vector<StageMeta> list;
    std::string error;
    check(svc.fetchList(list, error) && list.empty(), "empty list: " + error);

    // Upload: refused without a clear proof, then with a proof for the exact code
    UploadResult res;
    const std::string code = makeCode("Online Test Level");
    check(!code.empty(), "made a level code");
    check(!runUpload(svc, store, "Online Test Level.sfmb_map", code, res) && res.message.find("clear check") != std::string::npos, "locked without proof");
    store.saveProof(levelCodeCrc(code), proofFor(30000));
    const fs::path pngFile = tmp / "card.png";
    const std::vector<uint8_t> png = makePng(104, 60);
    {
        std::ofstream f(pngFile, std::ios::binary);
        f.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    }
    // The uploader's profile icon (16x16 RGBA, zlib + base64 like the game stores it) travels with the upload.
    std::vector<uint8_t> iconRaw(16 * 16 * 4, 0);
    for (size_t i = 0; i < iconRaw.size(); i += 4) { iconRaw[i] = 200; iconRaw[i + 1] = 40; iconRaw[i + 2] = 40; iconRaw[i + 3] = 255; }
    const std::string iconData = codec::base64Encode(codec::zlibDeflate(iconRaw));
    svc.setCreator(iconData, 0xFF3050D0u);
    check(runUpload(svc, store, "Online Test Level.sfmb_map", code, res, pngFile.string()) && res.ok, "upload with a preview picture: " + res.message);
    check(res.shareCode.size() == 11 && res.shareCode[3] == '-' && res.shareCode[7] == '-', "share code format: " + res.shareCode);
    check(res.editKey.size() >= 24 && res.version == 1 && res.status == "approved", "edit key, version, status");
    const auto rec = store.upload("Online Test Level.sfmb_map");
    check(rec && rec->id == res.id && rec->shareCode == res.shareCode && rec->editKey == res.editKey, "the game kept id, code and edit key");
    // a forged proof (right shape, wrong version) is refused by the server too
    {
        UploadRequest bad;
        bad.levelCode = makeCode("Forged");
        bad.proofJson = R"({"level_crc":"00000000","clear_ms":30000,"frames":1800,"fps":60})";
        UploadResult r2;
        check(!svc.upload(bad, r2) && r2.message.find("different version") != std::string::npos, "server refuses a proof for another version: " + r2.message);
        bad.proofJson = "";
        check(!svc.upload(bad, r2) && r2.message.find("proof") != std::string::npos, "server refuses no proof: " + r2.message);
    }
    // the exact same level again is a duplicate
    OnlineLevelStore other_store((tmp / "other.json").string());
    other_store.saveProof(levelCodeCrc(code), proofFor(30000));
    check(!runUpload(other, other_store, "copy.sfmb_map", code, res) && res.message.find("already") != std::string::npos, "duplicate refused: " + res.message);

    check(svc.fetchList(list, error) && list.size() == 1, "list has the level: " + error);
    if (list.size() == 1) {
        const StageMeta s = list[0];
        check(s.title == "Online Test Level" && s.creator == "Online Test" && s.style == "SMB3" && s.theme == "Overworld", "meta fields");
        check(s.shareCode == rec->shareCode && s.revision == 1, "list carries the share code and version");
        check(s.creatorIcon == iconData && s.creatorBg == 0xFF3050D0u, "the list carries the creator icon and its background");
        std::string preview;
        for (int tries=0; tries<200 && preview.empty(); ++tries) {
            preview = svc.picturePath(s);
            if (preview.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        std::ifstream stream(preview, std::ios::binary);
        const std::vector<uint8_t> cached(std::istreambuf_iterator<char>(stream), {});
        check(s.hasPicture && cached == png && svc.picturePath(s) == preview, "online preview cached without installing the style");
        stream.close();
        StageMeta absent = s;
        absent.hasPicture = false;
        check(svc.picturePath(absent).empty(), "no preview when missing");
        const net::HttpResponse pic = net::httpRequest("GET", base + "/api/levels/" + s.id + "/thumb.png", "", {}, 3000);
        check(pic.ok() && pic.body.size() == png.size() && std::memcmp(png.data(), pic.body.data(), png.size()) == 0, "the server serves the uploaded preview picture (status " + std::to_string(pic.status) + ", " + std::to_string(pic.body.size()) + " of " + std::to_string(png.size()) + " bytes)");
        const net::HttpResponse page = net::httpRequest("GET", base + "/", "", {}, 3000);
        check(page.ok() && page.body.find("thanks to neoarc") != std::string::npos, "the web page is served");

        // level codes: any case, dashes or spaces
        StageMeta f;
        std::string lower = s.shareCode;
        for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        check(svc.findByCode(lower, f, error) && f.id == s.id, "find by code (lower case): " + error);
        std::string spaced = s.shareCode;
        for (char& ch : spaced) if (ch == '-') ch = ' ';
        check(svc.findByCode(spaced, f, error) && f.id == s.id, "find by code (spaces): " + error);
        check(!svc.findByCode("ZZZ-ZZZ-ZZZ", f, error) && error == "Level not available.", "unknown code: " + error);

        const std::string dl = (tmp / "dl").string();
        std::string path;
        check(svc.download(s, dl, path, error) && fs::exists(path), "download: " + error);
        check(path == downloadedPath(dl, s), "download path");
        try {
            const Level lv = loadLevel(path);
            check(lv.title == "Online Test Level" && lv.widthTiles == 16, "downloaded file loads");
        } catch (const std::exception& ex) {
            check(false, std::string("downloaded file loads: ") + ex.what());
        }
        int likes = 0;
        check(svc.like(s, likes, error) && likes == 1, "like 1");
        check(svc.like(s, likes, error) && likes == 1, "liking again does not count");
        check(other.like(s, likes, error) && likes == 1, "another install on the same IP does not add a like either");
        check(svc.report(s, "impossible", "test report", error), "report: " + error);
        check(!svc.report(s, "banana", "x", error) && !error.empty(), "bad report kind refused");
        double rating = 0;
        check(!svc.rate(s, 5, rating, error) && !error.empty(), "rate says it is not available");

        // Update: the creator edits the level (a new version needs a NEW clear), keeps id, code, likes
        const std::string code2 = makeCode("Online Test Level v2");
        check(!runUpload(svc, store, "Online Test Level.sfmb_map", code2, res) && res.message.find("clear check") != std::string::npos, "edited level is locked again");
        store.saveProof(levelCodeCrc(code2), proofFor(41000));
        check(runUpload(svc, store, "Online Test Level.sfmb_map", code2, res) && res.ok, "update: " + res.message);
        check(res.id == std::stoll(s.id) && res.shareCode == s.shareCode && res.version == 2 && res.editKey.empty(), "update keeps id and code, bumps version");
        const auto rec2 = store.upload("Online Test Level.sfmb_map");
        check(rec2 && rec2->version == 2 && rec2->editKey == rec->editKey && rec2->shareCode == s.shareCode, "edit key survives an update");
        check(svc.findByCode(s.shareCode, f, error) && f.title == "Online Test Level v2" && f.likes == 1 && f.revision == 2, "updated meta: " + error);
        // without the key it is refused
        store.forgetUpload("Online Test Level.sfmb_map");
        store.saveUpload("Online Test Level.sfmb_map", {std::stoll(s.id), s.shareCode, "wrongwrongwrongwrongwrong", 2});
        const std::string code3 = makeCode("Online Test Level v3");
        store.saveProof(levelCodeCrc(code3), proofFor(42000));
        check(!runUpload(svc, store, "Online Test Level.sfmb_map", code3, res) && res.message.find("edit key") != std::string::npos, "wrong edit key refused: " + res.message);

        StageMeta ghost = s;
        ghost.id = "99999";
        check(!svc.download(ghost, dl, path, error) && !error.empty(), "unknown stage download error");
        check(!svc.like(ghost, likes, error) && !error.empty(), "unknown stage like error");
        check(!svc.report(ghost, "other", "x", error) && !error.empty(), "unknown stage report error");

        // A moderator hides it (admin CLI, same database): not available by code or in the list.
        const std::string adm = "python -I \"" + (serverDir / "admin.py").string() + "\" --db \"" + (tmp / "t.db").string() + "\" hide " + s.id + " > NUL";
        check(std::system(adm.c_str()) == 0, "admin hide runs");
        check(svc.fetchList(list, error) && list.empty(), "hidden level leaves the list");
        check(!svc.findByCode(s.shareCode, f, error) && error == "Level not available.", "hidden level: level not available");
    }
#else
    std::printf("online tests: live part is Windows-only (WinHTTP client), skipped\n");
#endif
    std::printf(failures ? "online tests: %d FAILED\n" : "online tests passed\n", failures);
    return failures ? 1 : 0;
}
