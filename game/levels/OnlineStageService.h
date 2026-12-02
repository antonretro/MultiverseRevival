#pragma once
#include <mutex>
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
    OnlineStageService(std::string baseUrl, std::string deviceKey, int timeoutMs = 4000);
    std::string name() const override { return "Online levels"; }
    bool isRemote() const override { return true; }
    bool fetchList(std::vector<StageMeta>& out, std::string& error) override;
    bool download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) override;
    bool like(const StageMeta& stage, int& newCount, std::string& error) override;
    bool rate(const StageMeta& stage, int stars, double& newRating, std::string& error) override;
    bool report(const StageMeta& stage, const std::string& kind, const std::string& reason, std::string& error) override;
    bool upload(const UploadRequest& req, UploadResult& out) override;
    bool findByCode(const std::string& code, StageMeta& out, std::string& error) override;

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
    Reply call(const std::string& method, const std::string& path, const std::string& body, bool json) const;
    std::string base_, key_;
    int timeoutMs_;
    mutable std::mutex creatorMu_;
    std::string creatorIcon_, playerName_;
    uint32_t creatorBg_ = 0;
};

}  // namespace mvr
