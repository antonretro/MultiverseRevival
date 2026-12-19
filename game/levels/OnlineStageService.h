#pragma once
#include <functional>
#include <mutex>
#include <memory>
#include <vector>
#include <string>
#include <nlohmann/json.hpp>
#include "game/levels/StageService.h"

namespace mvr {

// The revival level server (docs/server_api.md) as the LEVELS hub's ONLINE tab. Every call is a blocking HTTP request with
// hard timeouts, so run it on a worker thread (the hub does). Errors are written for the player: when nothing answers
// the text says the server is offline (it is not live until levels.antonretro.com is deployed).
class OnlineStageService : public IStageService {
public:
    // `baseUrl` e.g. "https://levels.antonretro.com" (GameConfig::onlineServer); `deviceKey` = this install's random id.
    OnlineStageService(std::string baseUrl, std::string deviceKey, int timeoutMs = 4000, std::string pictureDir = {});
    ~OnlineStageService() override;
    std::string picturePath(const StageMeta& stage) override;
    std::string name() const override { return "Online levels"; }
    bool isRemote() const override { return true; }
    bool fetchList(std::vector<StageMeta>& out, std::string& error) override;
    bool download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) override;
    bool like(const StageMeta& stage, int& newCount, std::string& error) override;
    bool rate(const StageMeta& stage, int stars, double& newRating, std::string& error) override;
    bool report(const StageMeta& stage, const std::string& kind, const std::string& reason, std::string& error) override;
    bool upload(const UploadRequest& req, UploadResult& out) override;
    bool findByCode(const std::string& code, StageMeta& out, std::string& error) override;

    // Beta 7 (Anthony, Dec 14): stage packs on the levels server ("Find a stage pack" on the Stage Packs screen).
    struct OnlinePack {
        int id = 0;
        std::string name, creator, description;
        int levels = 0, downloads = 0;
        int thumbLevel = 0;               // a level whose preview is the pack's picture (/api/levels/<id>/thumb.png), 0 = none
        std::vector<std::string> styles;  // the game styles its levels use (the missing-pack prompt checks them)
        bool official = false;            // one of the game's former built-in packs
    };
    bool fetchStagePacks(std::vector<OnlinePack>& out, std::string& error);
    // Downloads every level of pack `id` into <myDir>/<pack name>/ with a StagePack.json (Name, Creator, InitialStage, and
    // our "Stages" play order), so it shows in the normal stage pack list. `progress(done, total)`; outDir = the folder.
    bool installStagePack(int id, const std::string& myDir, const std::function<void(int, int)>& progress, std::string& outDir,
                          std::string& error);
    static bool parseStagePacks(const std::string& json, std::vector<OnlinePack>& out);
    // Uploads the player's own stage pack: POST /api/stagepacks with its levels' share codes + edit keys, in play order
    // (each level must be uploaded first). id = the server's pack id; message = what to tell the player.
    struct PackLevelKey { std::string code, editKey; };
    bool uploadStagePack(const std::string& name, const std::vector<PackLevelKey>& levels, int& id, std::string& message);

    // The profile icon and name every upload carries (empty = none); call again when the profile changes. Thread-safe.
    // The name goes as "player_name": the server uses it when the file's Creator fails its name rules.
    void setCreator(std::string iconData, uint32_t bg, std::string playerName = {});
    // Points the service at another server (Options > Server). Thread-safe; later requests use it.
    void setBase(std::string baseUrl);
    std::string base() const;

    // Pure helpers (tests).
    static bool parseList(const std::string& json, std::vector<StageMeta>& out);
    static bool parseMeta(const nlohmann::json& l, StageMeta& s);
    static std::string offlineMessage();

private:
    struct Reply;
    struct Pictures;
    std::unique_ptr<Pictures> pictures_;
    Reply call(const std::string& method, const std::string& path, const std::string& body, bool json) const;
    std::string base_, key_;
    int timeoutMs_;
    mutable std::mutex creatorMu_;
    std::string creatorIcon_, playerName_;
    uint32_t creatorBg_ = 0;
};

}  // namespace mvr
