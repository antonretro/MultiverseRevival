#pragma once
#include <string>
#include <nlohmann/json.hpp>

namespace mvr {

// 3068 Custom Enemy: an enemy the level's author built from a pixel-art picture (the editor's "Manage CustomEnemy Template").
// Original: demo 2.1 enemy factory FUN_00461130, case 0xbfc (= 3068) @ _global.c l.67285 (PixelArtMetaEnemy / CustomEnemy vftable;
// the ctor names the PixelArtID-Walk, PixelArtID-Jump and PixelArtID-Throw lists) [C].
// Level data: the object (Enemy list, Type 3068) carries its own keys (PixelArtID, WalkSpeed, HitBoxWidth/Height, OnStomp, ...)
// and may name a template with "TemplateID"; templates live in the level's "CustomEnemyTemplate" list, matched by "ID" [C,
// read from the shipped demo levels]. Object keys win over template keys [guess].
//
// What runs: a walker. It walks at WalkSpeed (default 0.5, the Goomba speed), turns at walls (not at ledges) [guess], stomps
// die unless OnStomp is 0 [guess], and a side touch hurts. Behavior / FlyStyle (flyers, lifts) and the walk / jump / throw
// lists are not run yet [guess: no flyer code]; the first PixelArtID-Walk (or PixelArtID) picture is drawn.
// E4 (demo 2.1): the RTTI vftables are CustomEnemy 00bcadc8 (384 slots) and PixelArtMetaEnemy 00bcff4c (385 slots) [C,
// found from the MSVC RTTI in Mario.exe]. The slot bodies that run walk, stomp, hit and flyer logic are not read yet, so the
// numbers below stay [guess]; the rule set is still open work (docs/object_index.md, E4).
struct CustomEnemySpec {
    static constexpr float kDefaultWalkSpeed = 0.5f;  // [C] Goomba walk speed (Enemy.cpp kWalkSpeed); the template default is [guess]
    static constexpr float kMaxWalkSpeed = 4.0f;      // [guess] clamp for broken values

    bool found = false;               // true when the object or its template gave any picture or data; false = placeholder walker
    std::string pictureId;            // first ID of PixelArtID-Walk, else PixelArtID ("Imported,Imported_1" -> "Imported")
    float halfWidth = 8.0f;           // HitBoxWidth / 2 (default 8, the walker box [C, walkerTouch callers])
    float height = 16.0f;             // HitBoxHeight (default 16, the walker box [C])
    float walkSpeed = kDefaultWalkSpeed;
    bool stompable = true;            // OnStomp != 0 [guess]
};

namespace detail {
inline const nlohmann::json* customField(const nlohmann::json& obj, const nlohmann::json* tpl, const char* key) {
    if (auto it = obj.find(key); it != obj.end() && !it->is_null()) return &*it;
    if (tpl) {
        if (auto it = tpl->find(key); it != tpl->end() && !it->is_null()) return &*it;
    }
    return nullptr;
}

// The first entry of a comma list: "Imported,Imported_1" -> "Imported". Blank or missing gives "".
inline std::string firstPictureId(const nlohmann::json* v) {
    if (!v || !v->is_string()) return {};
    const std::string s = v->get<std::string>();
    const size_t comma = s.find(',');
    std::string first = comma == std::string::npos ? s : s.substr(0, comma);
    const size_t a = first.find_first_not_of(" \t"), b = first.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : first.substr(a, b - a + 1);
}
}  // namespace detail

// obj: the Enemy-list object (Type 3068). templates: the level's "CustomEnemyTemplate" array, or nullptr when the level has none.
// Never throws; a missing template or picture gives found == false (a walker with the placeholder frame).
inline CustomEnemySpec resolveCustomEnemy(const nlohmann::json& obj, const nlohmann::json* templates) {
    CustomEnemySpec s;
    if (!obj.is_object()) return s;
    const nlohmann::json* tpl = nullptr;
    if (auto ref = obj.find("TemplateID"); ref != obj.end() && ref->is_string() && templates && templates->is_array()) {
        for (const auto& t : *templates) {
            if (t.is_object() && t.value("ID", std::string()) == ref->get<std::string>()) {
                tpl = &t;
                break;
            }
        }
    }

    s.pictureId = detail::firstPictureId(detail::customField(obj, tpl, "PixelArtID-Walk"));
    if (s.pictureId.empty()) s.pictureId = detail::firstPictureId(detail::customField(obj, tpl, "PixelArtID"));
    s.found = tpl != nullptr || !s.pictureId.empty();

    if (const nlohmann::json* w = detail::customField(obj, tpl, "HitBoxWidth"); w && w->is_number() && w->get<double>() > 0.0)
        s.halfWidth = static_cast<float>(w->get<double>()) * 0.5f;
    if (const nlohmann::json* h = detail::customField(obj, tpl, "HitBoxHeight"); h && h->is_number() && h->get<double>() > 0.0)
        s.height = static_cast<float>(h->get<double>());
    if (const nlohmann::json* sp = detail::customField(obj, tpl, "WalkSpeed"); sp && sp->is_number()) {
        const double v = sp->get<double>();
        s.walkSpeed = v < 0.0 ? 0.0f : v > CustomEnemySpec::kMaxWalkSpeed ? CustomEnemySpec::kMaxWalkSpeed : static_cast<float>(v);
    }
    if (const nlohmann::json* st = detail::customField(obj, tpl, "OnStomp"); st && st->is_number()) s.stompable = st->get<double>() != 0.0;
    return s;
}

}  // namespace mvr
