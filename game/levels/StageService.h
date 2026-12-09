#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mvr {

// Online single stages, as the LEVELS hub's ONLINE tab sees them. The hub only talks to IStageService, so the revival
// server (docs/server_protocol.md) plugs in later as one more implementation; today MockStageService serves a few
// sample stages from a local folder.
//
// Field names follow v7.8's StageMetaInfo (docs/server_protocol.md §5, confirmed names): ID, Title, Revision, Rating,
// Like, Download, Creator, CreatorUniqueId, CreatorComment, Cleared, Failed, GameTheme, Tags. "Theme" and "Uploaded"
// are ours (the original's meta has no date: the hub sorts "Newest" by its list counter, UpdatedId).
struct StageMeta {
    std::string id;          // ID: 20-char uid
    std::string title;       // Title
    int revision = 0;        // Revision
    double rating = 0;       // Rating (average; the hub shows 0..5 stars — scale inferred)
    int ratingCount = 0;     // ours (how many ratings)
    int likes = 0;           // Like
    int downloads = 0;       // Download
    std::string creator;     // Creator (name)
    std::string creatorId;   // CreatorUniqueId
    std::string comment;     // CreatorComment
    int cleared = 0, failed = 0;  // Cleared / Failed
    std::string style;       // GameTheme ("SMB3")
    std::string theme;       // ours: Overworld, Castle, ...
    std::vector<std::string> tags;  // Tags (names)
    int64_t updatedId = 0;   // UpdatedId: rises on every upload / update (Newest sorts by it)
    int64_t uploaded = 0;    // ours: unix seconds, for display ("-" when unknown)
    std::string creatorIcon; // ours: the uploader's 16x16 profile icon, base64(zlib(RGBA)) as the game stores it ("" = none)
    uint32_t creatorBg = 0;  // ours: its background colour 0xAARRGGBB (0 = none)
    std::string shareCode;   // ours: the online share code "XXX-XXX-XXX" ("" = not an online level)
    bool mine = false;       // ours: uploaded by this player (a share code in MyLevels/.online.json)
    bool pending = false;    // ours: not in the public list yet (waiting for a moderator); fetched by its code
    bool hasPicture = false; // ours: the server has a picture for it (neoarc: the post's image; Revival: has_thumb)
    std::string previewFile; // ours: a local level file the hub can draw a picture from ("" = none yet)
};

// An upload or an update of the player's own level (OnlineStageService / docs/server_api.md).
struct UploadRequest {
    std::string levelCode;    // MVR2-... (game/levels/LevelCode.h)
    std::string description;  // <= 200 characters
    std::string creatorIcon;            // optional: the player's profile icon (base64(zlib(RGBA 16x16))) ...
    uint32_t creatorBg = 0;             // ... and its background colour 0xAARRGGBB
    std::vector<uint8_t> thumbnailPng;  // optional preview picture (PNG, <= 60 KB, <= 416x240); empty = none
    std::string proofJson;    // the clear proof ({level_crc, clear_ms, frames, fps, replay?}); the server refuses without one
    int64_t updateId = 0;     // > 0: replace this online level ...
    std::string editKey;      // ... with the secret key the first upload returned
};
struct UploadResult {
    bool ok = false;
    std::string message;      // what to tell the player, success or failure
    int64_t id = 0;
    std::string shareCode;    // XXX-XXX-XXX
    std::string editKey;      // only on a first upload: the game must keep it
    std::string status;       // "pending" = waiting for a moderator, "approved"
    int version = 0;
};

// The calls the ONLINE tab makes. All are blocking and report failure through `error` (shown as a toast).
// The original's matching RPCs: getSingleStageList (whole list, no paging, count 0), getSingleStageData (download),
// updateSingleStageDetail like / rate (docs/server_protocol.md §2.3-2.4).
class IStageService {
public:
    virtual ~IStageService() = default;
    // Shown in the tab ("Offline samples", "Revival server").
    virtual std::string name() const = 0;
    // The whole list (the hub searches and sorts it locally, like the original's cached list).
    virtual bool fetchList(std::vector<StageMeta>& out, std::string& error) = 0;
    // Saves the stage's level file into `destDir` and returns its path in `outPath`.
    virtual bool download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) = 0;
    // Adds this player's like; `newCount` = the stage's like count afterwards.
    virtual bool like(const StageMeta& stage, int& newCount, std::string& error) = 0;
    // Rates 1..5; `newRating` = the stage's average afterwards.
    virtual bool rate(const StageMeta& stage, int stars, double& newRating, std::string& error) = 0;

    // Online-server extras (OnlineStageService). The offline sample service has none of them.
    // True when calls go over the network: the hub then runs them on a worker thread and never waits on the UI thread.
    virtual bool isRemote() const { return false; }
    // kind: "impossible", "inappropriate" or "other".
    virtual bool report(const StageMeta&, const std::string& /*kind*/, const std::string& /*reason*/, std::string& error) { error = "Reporting is not available here"; return false; }
    // Uploads a new level, or updates one (request.updateId + editKey). True on success.
    virtual bool upload(const UploadRequest&, UploadResult& out) { out.message = "Uploading is not available here"; return false; }
    // Finds a level by its share code (any case, dashes and spaces optional).
    virtual bool findByCode(const std::string& /*code*/, StageMeta& /*out*/, std::string& error) { error = "Level codes are not available here"; return false; }

    // Other servers (NeoarcStageService, docs/neoarc_server.md).
    // True for a browse-and-download-only server: the hub hides like, rate, report, codes and upload.
    virtual bool readOnly() const { return false; }
    // The hub's reload: drop any list kept in memory so the next fetchList asks the server again.
    virtual void forgetList() {}
    // A line for the hub's toast after a list load ("Offline: showing the saved list"), once; "" = nothing to say.
    virtual std::string takeListNotice() { return {}; }
    // A local picture file (PNG / JPEG) for the stage, or "" (none, or not loaded yet: the service may fetch it meanwhile).
    virtual std::string picturePath(const StageMeta& /*stage*/) { return {}; }
    // True once after the service replaced its list in the background (a cached list refreshed): the hub asks fetchList again,
    // which answers from memory.
    virtual bool takeListUpdated() { return false; }
    // A hint that the player is looking at this stage: fetch its level file in the background so Play starts at once.
    virtual void prefetch(const StageMeta& /*stage*/) {}
    // A copy of the stage's level file the service already keeps on this PC (neoarc: the level cache), "" when none.
    virtual std::string localLevelFile(const StageMeta& /*stage*/) const { return {}; }
    // For a stage with no picture (none posted, or its download failed): the level file to render a preview from, "" until
    // it is on this PC. `request` = the stage is visible or selected: queue its download (one at a time, never in bulk).
    virtual std::string previewLevelFile(const StageMeta& /*stage*/, bool /*request*/) { return {}; }
};

// Sorting for the ONLINE tab: the original's ten sort options, five keys each ascending ("+") or descending ("-").
// Labels verbatim from GameStateWorldStage (2019 / v7.8, confirmed): "Uploaded time+", "Uploaded time-", "Likes+",
// "Likes-", "Clear rate+", "Clear rate-", "Download count+", "Download count-", "Developer's rating+",
// "Developer's rating-". Which sign is ascending is inferred ("+" = smallest first). Uploaded time sorts by UpdatedId;
// clear rate = Cleared / (Cleared + Failed); developer's rating uses Rating (the v7.8 meta has no separate one).
// Ties keep the title order.
enum class StageSortKey { UploadedTime, Likes, ClearRate, DownloadCount, Rating, kCount };
struct StageSort {
    StageSortKey key = StageSortKey::UploadedTime;
    bool descending = true;  // default "Uploaded time-": newest first
};
std::string stageSortLabel(StageSort s);  // "Likes-"
// The next / previous of the ten options (wraps).
StageSort stepStageSort(StageSort s, int dir);
double clearRate(const StageMeta& s);  // 0..1, or -1 when nobody played it
// Indices into `list` that match `title` (title or tags), `creator` and `style` ("" = any), sorted.
std::vector<size_t> queryStages(const std::vector<StageMeta>& list, const std::string& title, const std::string& creator,
                                const std::string& style, StageSort sort);
// Where a downloaded stage lives: <downloadDir>/<Title> [<ID>].sfmb_map. "Download once, play forever": the hub
// plays this file when it exists instead of downloading again.
std::string downloadedPath(const std::string& downloadDir, const StageMeta& stage);

// Offline stand-in: <folder>/index.json (a JSON array of StageMeta objects using the original field names, plus
// "File", "Theme", "Uploaded", "RatingCount") next to the level files it names. Likes and ratings are written back to
// index.json. seed() fills an empty folder with a few generated sample stages (made here, no original data).
class MockStageService : public IStageService {
public:
    explicit MockStageService(std::string folder);
    std::string name() const override { return "Offline samples"; }
    bool fetchList(std::vector<StageMeta>& out, std::string& error) override;
    bool download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) override;
    bool like(const StageMeta& stage, int& newCount, std::string& error) override;
    bool rate(const StageMeta& stage, int stars, double& newRating, std::string& error) override;

    // Creates <folder> with index.json and the sample levels if index.json is missing. False on a write error.
    static bool seed(const std::string& folder);
    const std::string& folder() const { return folder_; }

private:
    bool update(const std::string& id, int likeDelta, int stars, StageMeta& out, std::string& error);
    std::string folder_;
};

}  // namespace mvr
