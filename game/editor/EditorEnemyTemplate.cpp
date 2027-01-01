// Custom Enemy template editor (Manage dialog): the data helpers (namespace enemytpl), the EnemyTemplateEditor screen with its
// live preview, and the Editor glue (open / save / cancel, "Draw picture" through the pixel art editor, "Save as template").
// Ours (the original's layout is not decompiled); key names and option lists are the original's, docs/object_index.md "C1".
// Every size and speed in the preview is [guess] unless stated.
#include "game/editor/EnemyTemplateEditor.h"
#include "engine/platform/GamePad.h"
#include "game/editor/EditorLook.h"
#include <set>
#include <filesystem>
#include <map>
#include <sstream>
#include <fstream>
#include <functional>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
#include "game/editor/Editor.h"
#include "engine/platform/Vfs.h"

namespace mvr {

using nlohmann::json;

namespace enemytpl {

namespace {

std::string idOf(const json& t) {
    if (!t.is_object()) return {};
    auto it = t.find("ID");
    return it != t.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string lowered(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> splitList(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        const size_t comma = s.find(',', start);
        const std::string part = trim(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
        if (!part.empty()) out.push_back(part);
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return out;
}

std::string joinList(const std::vector<std::string>& v) {
    std::string out;
    for (const std::string& s : v) out += (out.empty() ? "" : ",") + s;
    return out;
}

bool number(const json& v, double& out) {
    if (v.is_number()) { out = v.get<double>(); return true; }
    if (v.is_boolean()) { out = v.get<bool>() ? 1.0 : 0.0; return true; }
    if (v.is_string()) {
        char* end = nullptr;
        const std::string s = v.get<std::string>();
        const double d = std::strtod(s.c_str(), &end);
        if (end != s.c_str()) { out = d; return true; }
    }
    return false;
}

template <size_t N>
std::vector<std::string> labels(const std::array<const char*, N>& a) {
    return std::vector<std::string>(a.begin(), a.end());
}

FieldDef mk(const char* section, const char* key, const char* label, Kind kind, double step = 1, double mn = 0, double mx = 1,
            json def = nullptr, std::vector<std::string> options = {}) {
    FieldDef f;
    f.section = section;
    f.key = key;
    f.label = label;
    f.kind = kind;
    f.step = step;
    f.min = mn;
    f.max = mx;
    f.def = std::move(def);
    f.options = std::move(options);
    return f;
}

FieldDef en(const char* section, const char* key, const char* label, std::vector<std::string> options, int def = 0) {
    return mk(section, key, label, Kind::Enum, 1, 0, static_cast<double>(options.size() - 1), def, std::move(options));
}

int enumIndex(const FieldDef& f, const json& v) {
    const int n = static_cast<int>(f.options.size());
    double d = 0;
    if (v.is_string()) {
        const std::string s = lowered(v.get<std::string>());
        for (int i = 0; i < n; ++i)
            if (lowered(f.options[static_cast<size_t>(i)]) == s) return i;
    }
    if (number(v, d)) return std::clamp(static_cast<int>(d), 0, std::max(0, n - 1));
    return 0;
}

std::vector<FieldDef> buildDefs() {
    using S = CustomEnemySpec;
    const char* B = "Base";
    const char* A = "Appearance";
    const char* T = "Attack";
    const char* I = "Interaction";
    const char* X = "Transformation";
    const char* O = "Sounds (ours)";
    std::vector<FieldDef> f;
    f.push_back(mk(B, "ID", "ID", Kind::Text));
    f.push_back(en(B, "BehaviorPreset", "Preset", labels(kBehaviorPresetNames), 0));
    f.push_back(en(B, "Behavior", "Behavior", labels(kBehaviorNames), 2));
    f.push_back(en(B, "WalkStyle", "Walk style", labels(kWalkStyleNames)));
    f.push_back(mk(B, "WalkSpeed", "Walk speed", Kind::Float, 0.1, 0, S::kMaxWalkSpeed, S::kDefaultWalkSpeed));
    f.push_back(en(B, "JumpStyle", "Jump style", labels(kJumpStyleNames)));
    f.push_back(mk(B, "JumpSpeed", "Jump speed", Kind::Float, 0.5, 0, 12, S::kDefaultJumpSpeed));
    f.push_back(en(B, "FlyStyle", "Fly style", labels(kFlyStyleNames)));
    f.push_back(mk(B, "FlyAngle", "Fly angle", Kind::Float, 5, -360, 360, 0.0));
    f.push_back(mk(B, "FlySpeed", "Fly speed", Kind::Float, 0.1, 0, 16, S::kDefaultFlySpeed));
    f.push_back(mk(B, "FlyDistance", "Fly distance", Kind::Float, 8, 0, 4096, S::kDefaultFlyDistance));
    f.push_back(mk(B, "FlyWaveAmount", "Wave size", Kind::Float, 1, -1024, 1024, S::kDefaultWaveAmount));
    f.push_back(mk(B, "FlyWaveFrequency", "Wave length", Kind::Float, 1, -1024, 1024, S::kDefaultWaveFrequency));
    f.push_back(en(B, "RollingStyle", "Rolling style", labels(kRollingStyleNames)));
    f.push_back(mk(B, "RollingSpeed", "Rolling speed", Kind::Float, 0.1, 0, 16, 0.0));
    f.push_back(en(B, "SwimStyle", "Swim style", labels(kSwimStyleNames)));
    f.push_back(mk(B, "AIUpdateFrequency", "AI update", Kind::Int, 1, 1, 60, S::kDefaultAIUpdate));  // range [guess]
    f.push_back(mk(B, "MVR_Gravity", "Gravity (ours)", Kind::Float, 0.01, 0, 2, S::kDefaultGravity));
    f.push_back(mk(B, "HP", "HP", Kind::Int, 10, 1, 99999, S::kDefaultHP));                                    // range [guess]
    f.push_back(mk(B, "HitBoxWidth", "Box width", Kind::Int, 1, 1, 128, 16));                               // range [guess]
    f.push_back(mk(B, "HitBoxHeight", "Box height", Kind::Int, 1, 1, 128, 16));

    f.push_back(mk(A, "PixelArtID", "Picture", Kind::Pictures));
    f.push_back(mk(A, "PixelArtID-Walk", "Picture: walk", Kind::Pictures));
    f.push_back(mk(A, "PixelArtID-Jump", "Picture: jump", Kind::Pictures));
    f.push_back(mk(A, "PixelArtID-Throw", "Picture: throw", Kind::Pictures));
    f.push_back(mk(A, "PixelArtDelay", "Picture delay", Kind::Int, 1, 1, 120, S::kDefaultPixelArtDelay));
    f.push_back(mk(A, "Winged", "Winged", Kind::Bool, 1, 0, 1, false));
    f.push_back(en(A, "WingPosition", "Wing position", labels(kWingPositionNames)));
    f.push_back(mk(A, "AbleToFlip", "Able to flip", Kind::Bool, 1, 0, 1, true));  // absent = true, as in play (CustomEnemy.h)
    f.push_back(mk(A, "ShowHPBar", "Show HP bar", Kind::Bool, 1, 0, 1, false));
    f.push_back(mk(A, "MVR_Glow", "Glow in the dark (ours)", Kind::Int, 8, 0, 255, 0));

    f.push_back(en(T, "Weapon", "Weapon", labels(kWeaponNames)));
    f.push_back(mk(T, "WeaponInterval", "Every (s)", Kind::Int, 1, 0, 60, 0));
    f.push_back(mk(T, "WeaponChance", "Chance (%)", Kind::Int, 5, 0, 100, 100));
    f.push_back(mk(T, "CanHurtPlayer", "Can hurt player", Kind::Bool, 1, 0, 1, true));
    f.push_back(mk(T, "MVR_Blast", "Blast: flips ON/OFF (ours)", Kind::Bool, 1, 0, 1, false));

    f.push_back(en(I, "OnStomp", "On stomp", labels(kOnStompNames)));
    f.push_back(en(I, "OnHitSpinJump", "On spin jump", labels(kOnStompNames)));
    f.push_back(en(I, "OnHitFireBall", "On fireball", labels(kOnHitNames)));
    f.push_back(en(I, "OnHitIceBall", "On ice ball", labels(kOnHitIceNames)));
    f.push_back(en(I, "OnHitBoomerang", "On boomerang", labels(kOnHitNames)));
    f.push_back(en(I, "OnHitShell", "On shell", labels(kOnHitNames)));
    f.push_back(en(I, "OnHitObject", "On object", labels(kOnHitNames)));
    f.push_back(en(I, "OnDie", "On die", labels(kOnDieNames)));
    f.push_back(mk(I, "CanPlayerStandOn", "Solid top", Kind::Bool, 1, 0, 1, false));
    f.push_back(mk(I, "CanBeEaten", "Can be eaten", Kind::Bool, 1, 0, 1, true));
    f.push_back(mk(I, "CanInteractWithEnemies", "Hits enemies", Kind::Bool, 1, 0, 1, false));
    f.push_back(mk(I, "PowerUp", "Power-up", Kind::Int, 1, 0, 99, 0));  // range [guess]

    f.push_back(en(X, "TransformCondition", "Condition", labels(kTransformConditionNames)));
    f.push_back(mk(X, "TransformConditionValue", "Value", Kind::Float, 1, -9999, 9999, 0.0));
    f.push_back(mk(X, "TransformDelay", "Delay (ticks)", Kind::Int, 10, 0, 3600, 0));
    f.push_back(mk(X, "TransformID", "Turns into", Kind::TemplateRef));
    f.push_back(mk(X, "TransformKeepPowerUp", "Keep power-up", Kind::Bool, 1, 0, 1, false));

    f.push_back(mk(O, "MVR_SoundStomp", "Stomp sound", Kind::Sound));
    f.push_back(mk(O, "MVR_SoundHit", "Hit sound", Kind::Sound));
    f.push_back(mk(O, "MVR_SoundDie", "Die sound", Kind::Sound));
    f.push_back(mk(O, "MVR_SoundJump", "Jump sound", Kind::Sound));
    f.push_back(mk(O, "MVR_SoundShoot", "Shoot sound", Kind::Sound));
    return f;
}

// Options a Left / Right walks through for the list-valued kinds ("" first = unset / default).
std::vector<std::string> choicesFor(const FieldDef& f, const json& tpl, const json& level) {
    std::vector<std::string> out;
    if (f.kind == Kind::Sound) {
        out.push_back("");
        for (const std::string& s : soundNames()) out.push_back(s);
    } else if (f.kind == Kind::TemplateRef) {
        out.push_back("");
        const std::string self = idOf(tpl);
        for (const std::string& s : templateIds(level))
            if (s != self) out.push_back(s);
    } else if (f.kind == Kind::Pictures) {
        out = textureIds(level);
    }
    return out;
}

}  // namespace

const std::vector<FieldDef>& fieldDefs() {
    static const std::vector<FieldDef> defs = buildDefs();
    return defs;
}

const FieldDef* findField(const std::string& key) {
    for (const FieldDef& f : fieldDefs())
        if (f.key == key) return &f;
    return nullptr;
}

const std::vector<std::string>& soundNames() {
    // The demo's Resources/Sound files (names as playSE takes them). Status: confirmed list of the demo folder.
    static const std::vector<std::string> names = {
        "1UP", "BigCoin", "BoomerangSpin", "BowserFall", "BowserFire", "BreakBlock", "BreakBridge", "BubbleBlow", "BubblePop", "BurnerFlame",
        "Cannon", "CannonBig", "CannonFast", "CannonHoming", "ChargingChuckClap", "ChargingChuckHit", "ChargingChuckRun", "CheckPoint",
        "ClapLong", "Clock", "Coin", "Combo1", "Combo2", "Combo3", "CrateBreakCrystal", "CrateBreakIce", "CrateBreakMetal",
        "CrateBreakWooden", "Die", "DieShort", "DoorClose", "DoorKey", "DoorLocked", "DoorOpen", "DoorUnlock", "Freeze", "FrozenBlockBreak",
        "HPGet", "HPLose", "HPMaxGet", "HelmetGuard1", "HitBlock", "HitGround", "IceBallBreak", "IceBallHittingFire", "Item", "ItemPop",
        "JumpBig", "JumpBumper", "JumpSmall", "JumpSpin", "JumpSpinOnce", "JumpWeird", "Kicked", "MagicBlast", "MenuTak", "MenuTok",
        "MessageBlock", "NotCorrect", "OnOffSwitch", "PipeEnter", "PowerDown", "PowerUp", "PowerUpSmoke", "PowerUpWeird", "Pressed",
        "PropellerFly", "Rocket", "RunBreak", "Score", "ShoeDead", "SwimJump", "TailAttack", "Text", "ThrowFireball", "ThrowIceBall",
        "Trampolin", "Vine", "YoshiDamaged", "YoshiFire", "YoshiSpit", "YoshiStomp", "YoshiSwallow", "YoshiTongue"};
    return names;
}

std::string defaultSound(const std::string& key) {
    if (key == "MVR_SoundStomp") return "Pressed";
    if (key == "MVR_SoundHit") return "HitBlock";
    if (key == "MVR_SoundDie") return "Kicked";
    if (key == "MVR_SoundJump") return "JumpSmall";
    return "ThrowFireball";  // shoot: varies with the weapon in the game [guess]
}

json valueOf(const FieldDef& f, const json& tpl) {
    if (tpl.is_object()) {
        auto it = tpl.find(f.key);
        if (it != tpl.end() && !it->is_null()) return *it;
    }
    return f.def;
}

std::string valueText(const FieldDef& f, const json& tpl) {
    const json v = valueOf(f, tpl);
    double d = 0;
    char buf[48];
    switch (f.kind) {
        case Kind::Bool: return number(v, d) && d != 0.0 ? "Yes" : "No";
        case Kind::Enum: {
            if (f.options.empty()) return "";
            return f.options[static_cast<size_t>(enumIndex(f, v))];
        }
        case Kind::Int: std::snprintf(buf, sizeof buf, "%d", number(v, d) ? static_cast<int>(d) : 0); return buf;
        case Kind::Float: std::snprintf(buf, sizeof buf, "%.2f", number(v, d) ? d : 0.0); return buf;
        case Kind::Text: return v.is_string() ? v.get<std::string>() : std::string();
        case Kind::Pictures: return v.is_string() && !v.get<std::string>().empty() ? v.get<std::string>() : "(none)";
        case Kind::Sound: return v.is_string() && !v.get<std::string>().empty() ? v.get<std::string>() : "(default)";
        case Kind::TemplateRef: return v.is_string() && !v.get<std::string>().empty() ? v.get<std::string>() : "(none)";
    }
    return "";
}

void setTemplateField(json& tpl, const std::string& key, const json& value) {
    if (!tpl.is_object()) tpl = json::object();
    if (value.is_null()) tpl.erase(key);
    else tpl[key] = value;
}

void unsetField(json& tpl, const std::string& key) {
    if (tpl.is_object()) tpl.erase(key);
}

bool stepValue(const FieldDef& f, json& tpl, int dir, bool big, const json& level) {
    const json v = valueOf(f, tpl);
    double d = 0;
    switch (f.kind) {
        case Kind::Bool: setTemplateField(tpl, f.key, !(number(v, d) && d != 0.0)); return true;
        case Kind::Enum: {
            const int n = static_cast<int>(f.options.size());
            if (n == 0) return false;
            setTemplateField(tpl, f.key, ((enumIndex(f, v) + dir) % n + n) % n);
            return true;
        }
        case Kind::Int: {
            const double n = (number(v, d) ? d : 0.0) + dir * f.step * (big ? 10 : 1);
            setTemplateField(tpl, f.key, static_cast<int>(std::clamp(n, f.min, f.max)));
            return true;
        }
        case Kind::Float: {
            const double n = (number(v, d) ? d : 0.0) + dir * f.step * (big ? 10 : 1);
            setTemplateField(tpl, f.key, std::round(std::clamp(n, f.min, f.max) * 1000.0) / 1000.0);
            return true;
        }
        case Kind::Text: return false;
        case Kind::Pictures: case Kind::Sound: case Kind::TemplateRef: {
            const std::vector<std::string> opts = choicesFor(f, tpl, level);
            if (opts.empty()) return false;
            const int n = static_cast<int>(opts.size());
            std::string cur = v.is_string() ? v.get<std::string>() : std::string();
            if (f.kind == Kind::Pictures) {
                const std::vector<std::string> ids = splitList(cur);
                cur = ids.empty() ? std::string() : ids[0];
                int i = -1;
                for (int k = 0; k < n; ++k)
                    if (opts[static_cast<size_t>(k)] == cur) i = k;
                i = i < 0 ? (dir > 0 ? 0 : n - 1) : ((i + dir) % n + n) % n;
                setTemplateField(tpl, f.key, opts[static_cast<size_t>(i)]);
                return true;
            }
            int i = 0;
            for (int k = 0; k < n; ++k)
                if (opts[static_cast<size_t>(k)] == cur) i = k;
            i = ((i + dir) % n + n) % n;
            const std::string& pick = opts[static_cast<size_t>(i)];
            if (pick.empty()) unsetField(tpl, f.key);
            else setTemplateField(tpl, f.key, pick);
            return true;
        }
    }
    return false;
}

bool setTyped(const FieldDef& f, json& tpl, const std::string& text) {
    const std::string t = trim(text);
    switch (f.kind) {
        case Kind::Int: case Kind::Float: {
            if (t.empty()) return false;
            char* end = nullptr;
            const double d = std::strtod(t.c_str(), &end);
            if (end == t.c_str() || *end != '\0') return false;
            const double c = std::clamp(d, f.min, f.max);
            if (f.kind == Kind::Int) setTemplateField(tpl, f.key, static_cast<int>(std::lround(c)));
            else setTemplateField(tpl, f.key, std::round(c * 1000.0) / 1000.0);
            return true;
        }
        case Kind::Text: {
            if (t.empty() || t.size() > 64) return false;
            setTemplateField(tpl, f.key, t);
            return true;
        }
        case Kind::Pictures: {
            const std::string list = joinList(splitList(t));
            if (list.empty()) unsetField(tpl, f.key);
            else setTemplateField(tpl, f.key, list);
            return true;
        }
        case Kind::Sound: case Kind::TemplateRef: {
            if (t.empty()) unsetField(tpl, f.key);
            else setTemplateField(tpl, f.key, t);
            return true;
        }
        default: return false;
    }
}

std::string appendNextPicture(const json& level, const std::string& list) {
    const std::vector<std::string> opts = textureIds(level);
    if (opts.empty()) return list;
    std::vector<std::string> ids = splitList(list);
    int next = 0;
    if (!ids.empty()) {
        for (size_t k = 0; k < opts.size(); ++k)
            if (opts[k] == ids.back()) next = static_cast<int>((k + 1) % opts.size());
    }
    ids.push_back(opts[static_cast<size_t>(next)]);
    return joinList(ids);
}

std::vector<std::string> templateIds(const json& level) {
    std::vector<std::string> out;
    if (auto it = level.find("CustomEnemyTemplate"); it != level.end() && it->is_array())
        for (const json& t : *it)
            if (const std::string id = idOf(t); !id.empty()) out.push_back(id);
    return out;
}

std::vector<std::string> textureIds(const json& level) {
    std::vector<std::string> out;
    if (auto it = level.find("Texture"); it != level.end() && it->is_array())
        for (const json& t : *it)
            if (const std::string id = idOf(t); !id.empty()) out.push_back(id);
    return out;
}

std::string freeTemplateId(const json& level) {
    const std::vector<std::string> ids = templateIds(level);
    for (int i = 1;; ++i) {
        const std::string id = "Enemy" + std::to_string(i);
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) return id;
    }
}

json makeNewTemplate(const json& level) {
    json t = json::object();
    t["ID"] = freeTemplateId(level);
    t["BehaviorPreset"] = 0;
    t["Behavior"] = 2;  // Walk
    t["OnStomp"] = 3;   // Squashed
    const std::vector<std::string> pics = textureIds(level);
    if (!pics.empty()) t["PixelArtID"] = pics[0];
    return t;
}

int newTemplate(json& level) {
    json t = makeNewTemplate(level);
    json& list = level["CustomEnemyTemplate"];
    if (!list.is_array()) list = json::array();
    list.push_back(std::move(t));
    return static_cast<int>(list.size()) - 1;
}

int renameTemplate(json& level, const std::string& from, const std::string& to) {
    if (!level.contains("CustomEnemyTemplate") || !level["CustomEnemyTemplate"].is_array() || to.empty()) return -1;
    json& list = level["CustomEnemyTemplate"];
    json* target = nullptr;
    for (json& t : list) {
        if (idOf(t) == from && !target) target = &t;
        else if (idOf(t) == to) return -1;
    }
    if (!target) return -1;
    if (from == to) return 0;
    (*target)["ID"] = to;
    int n = 0;
    struct Walk {
        static void run(json& j, const std::string& a, const std::string& b, int& count) {
            if (j.is_object()) {
                for (auto it = j.begin(); it != j.end(); ++it) {
                    if (it.key() == "Texture") continue;  // pictures: nothing to rename in there
                    if ((it.key() == "TemplateID" || it.key() == "TransformID") && it->is_string() && it->get<std::string>() == a) {
                        *it = b;
                        ++count;
                    } else {
                        run(*it, a, b, count);
                    }
                }
            } else if (j.is_array()) {
                for (json& e : j) run(e, a, b, count);
            }
        }
    };
    Walk::run(level, from, to, n);
    return n;
}

int saveObjectAsTemplate(json& level, json& obj) {
    json t = json::object();
    const std::string id = freeTemplateId(level);
    t["ID"] = id;
    if (obj.is_object())
        for (const FieldDef& f : fieldDefs()) {
            if (f.key == "ID") continue;
            if (auto it = obj.find(f.key); it != obj.end() && !it->is_null()) t[f.key] = *it;
        }
    json& list = level["CustomEnemyTemplate"];
    if (!list.is_array()) list = json::array();
    list.push_back(std::move(t));
    obj["TemplateID"] = id;
    return static_cast<int>(list.size()) - 1;
}

json fieldsOf(const json& obj) {
    json out = json::object();
    if (obj.is_object())
        for (const FieldDef& f : fieldDefs()) {
            if (f.key == "ID") continue;
            if (auto it = obj.find(f.key); it != obj.end() && !it->is_null()) out[f.key] = *it;
        }
    return out;
}

int templateFor(const json& level, const json& obj) {
    const auto list = level.find("CustomEnemyTemplate");
    if (list == level.end() || !list->is_array()) return -1;
    const std::string id = obj.value("TemplateID", std::string());
    const json own = fieldsOf(obj);
    for (size_t i = 0; i < list->size(); ++i) {
        const json& t = (*list)[i];
        if (!t.is_object()) continue;
        if (!id.empty()) {
            if (idOf(t) == id) return static_cast<int>(i);
            continue;
        }
        bool same = !own.empty();
        for (const auto& [k, v] : own.items())
            if (!t.contains(k) || t[k] != v) same = false;
        if (same) return static_cast<int>(i);
    }
    return -1;
}

int updatePlacedCopies(json& level, const std::string& templateId, const json& objFields, const json& before, const json& after,
                       const std::string& assignId) {
    std::vector<std::string> changed;
    for (const FieldDef& f : fieldDefs())
        if (f.key != "ID" && before.value(f.key, json()) != after.value(f.key, json())) changed.push_back(f.key);
    int copies = 0;
    std::function<void(json&)> walk = [&](json& j) {
        if (j.is_object() && j.value("Type", json()) == 3068) {
            const std::string named = j.value("TemplateID", std::string());
            const bool inline_ = named.empty() && !objFields.empty() && fieldsOf(j) == objFields;
            if (!inline_ && (named.empty() || named != templateId)) return;
            ++copies;
            for (const std::string& k : changed) {
                if (!inline_ && !j.contains(k)) continue;  // it takes this one from the template already
                if (after.contains(k)) j[k] = after[k];
                else j.erase(k);
            }
            if (inline_ && !assignId.empty()) j["TemplateID"] = assignId;
            return;
        }
        if (j.is_object() || j.is_array())
            for (json& child : j) walk(child);
    };
    for (auto it = level.begin(); it != level.end(); ++it)
        if (it.key() != "CustomEnemyTemplate") walk(it.value());
    return copies;
}

namespace {

// Every string under TemplateID / TransformID / MVR_Shot (`refs`), or every string at all (!`keyed`: how pictures are named).
void forStrings(json& j, bool keyed, const std::function<void(std::string&)>& f, const std::string& key = {}) {
    if (j.is_string()) {
        if (!keyed || key == "TemplateID" || key == "TransformID" || key == "MVR_Shot") f(j.get_ref<std::string&>());
    } else if (j.is_object()) {
        for (auto it = j.begin(); it != j.end(); ++it)
            if (it.key() != "ID" && it.key() != "Maker") forStrings(it.value(), keyed, f, it.key());
    } else if (j.is_array()) {
        for (json& e : j) forStrings(e, keyed, f, key);
    }
}

const json* byId(const json& list, const std::string& id) {
    if (list.is_array())
        for (const json& e : list)
            if (e.is_object() && idOf(e) == id) return &e;
    return nullptr;
}

}  // namespace

void copySection(json& to, const json& from, const std::string& section) {
    for (const FieldDef& f : fieldDefs()) {
        if (f.section != section || f.key == "ID") continue;
        if (auto it = from.find(f.key); it != from.end()) to[f.key] = *it;
        else to.erase(f.key);
    }
}

json libraryEntry(const json& level, const std::string& id, const std::string& maker) {
    const json all = level.value("CustomEnemyTemplate", json::array());
    const json art = level.value("Texture", json::array());
    std::vector<std::string> ids{id};
    json templates = json::array(), textures = json::array();
    std::set<std::string> pics;
    for (size_t i = 0; i < ids.size(); ++i) {
        const json* t = byId(all, ids[i]);
        if (!t) continue;
        json copy = *t;
        if (templates.empty() && copy.value("Maker", std::string()).empty()) copy["Maker"] = maker;
        forStrings(copy, true, [&](std::string& v) {
            if (std::find(ids.begin(), ids.end(), v) == ids.end()) ids.push_back(v);
        });
        forStrings(copy, false, [&](std::string& v) {
            std::stringstream list(v);  // picture lists: "Art1,Art2"
            for (std::string one; std::getline(list, one, ',');)
                if (const json* p = byId(art, one); p && pics.insert(one).second) textures.push_back(*p);
        });
        templates.push_back(std::move(copy));
    }
    if (!byId(templates, id)) return nullptr;
    return {{"Maker", templates[0].value("Maker", maker)}, {"Templates", templates}, {"Texture", textures}};
}

std::string importLibraryEntry(json& level, const json& entry) {
    if (!entry.is_object() || !entry.contains("Templates") || !entry["Templates"].is_array() || entry["Templates"].empty()) return {};
    json templates = entry["Templates"];
    const json textures = entry.value("Texture", json::array());
    // Puts each item under its own ID, or the next free one; `renamed` gets old -> new.
    const auto place = [&](const char* key, const json& item, std::map<std::string, std::string>& renamed) {
        json& list = level[key];
        if (!list.is_array()) list = json::array();
        const std::string base = idOf(item);
        std::string name = base;
        for (int n = 2;; ++n) {
            const json* there = byId(list, name);
            if (!there) break;
            json same = item, other = *there;
            same["ID"] = name;
            same.erase("Maker");  // the level it was saved from does not name itself on the template
            other.erase("Maker");
            if (other == same) return;  // already in the level
            name = base + " " + std::to_string(n);
        }
        if (name != base) renamed[base] = name;
        if (const json* there = byId(list, name); !there) {
            json copy = item;
            copy["ID"] = name;
            list.push_back(std::move(copy));
        }
    };
    std::map<std::string, std::string> pics, names;
    for (const json& t : textures) place("Texture", t, pics);
    if (!pics.empty())
        for (json& t : templates)
            forStrings(t, false, [&](std::string& v) {
                std::stringstream list(v);
                std::string out, one;
                bool changed = false;
                while (std::getline(list, one, ',')) {
                    if (auto it = pics.find(one); it != pics.end()) one = it->second, changed = true;
                    out += (out.empty() ? "" : ",") + one;
                }
                if (changed) v = out;
            });
    // The ones it names first, so their new IDs are known when the main one goes in.
    for (size_t i = templates.size(); i-- > 0;) {
        forStrings(templates[i], true, [&](std::string& v) {
            if (auto it = names.find(v); it != names.end()) v = it->second;
        });
        place("CustomEnemyTemplate", templates[i], names);
    }
    const std::string main = idOf(templates[0]);
    const auto it = names.find(main);
    return it == names.end() ? main : it->second;
}

}  // namespace enemytpl

// ================================================================= the screen =================================================================

namespace {

using enemytpl::FieldDef;
using enemytpl::Kind;

constexpr int kListX = 6, kListY = 62, kListW = 240, kRowH = 11, kVisible = 13;
struct EnemySection { const char* section; const char* label; kit::Icon icon; };
constexpr EnemySection kSections[] = {
    {"Base","Base",kit::Icon::Gear}, {"Appearance","Appearance",kit::Icon::Picture},
    {"Attack","Attack",kit::Icon::Fire}, {"Interaction","Interaction",kit::Icon::Hand},
    {"Transformation","Transform",kit::Icon::Shuffle}, {"Sounds (ours)","Sounds",kit::Icon::Sound}
};
static UiRect sectionRect(int index) { return {kListX + 80*(index%3), 28 + 16*(index/3), 77, 15}; }
constexpr int kLabelX = 12, kValueX = 108;  // a click left of kValueX on a typed row starts typing
// GitHub #40: every setting row has visible buttons at its right end: minus, plus (not on text rows) and back to the default
// (not on the ID row); Left / Right / Del stay as the keys for them. kRowBtnW wide each, ending at the row's right edge.
constexpr int kRowBtnW = 9, kRowEnd = kListX + kListW - 8;
enum RowBtn { kRowNone = -1, kRowMinus, kRowPlus, kRowReset };
int rowButtonAt(int x, bool steps, bool resets) {
    const int rx = kRowEnd - kRowBtnW, px = rx - kRowBtnW, mx = px - kRowBtnW;
    if (resets && x >= rx && x < kRowEnd) return kRowReset;
    if (steps && x >= px && x < rx) return kRowPlus;
    if (steps && x >= mx && x < px) return kRowMinus;
    return kRowNone;
}

void fillBox(SDL_Renderer* r, UiRect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderFillRect(r, &s);
}
void frameBox(SDL_Renderer* r, UiRect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderDrawRect(r, &s);
}
void fillBox(SDL_Renderer* r, UiRect rc, uint32_t rgb) { edlook::fill(r, rc, rgb); }  // editor theme token
void button(SDL_Renderer* r, const UiSkin& skin, UiRect rc, const std::string& label, bool on) {
    edlook::rowBack(r, rc, on, false);
    edlook::frame(r, rc, edlook::cur().border);
    skin.text(r, label, rc.x + rc.w / 2, rc.y + 3, on ? edlook::accentText() : edlook::text(), BitmapFont::Align::Center, false);
}

// Text cut from the right with "~" so it fits `maxPx`.
std::string fit(const UiSkin& skin, std::string s, int maxPx) {
    if (skin.font().textWidth(s) <= maxPx) return s;
    while (!s.empty() && skin.font().textWidth(s + "~") > maxPx) s.pop_back();
    return s + "~";
}

const char* resultName(HitResult r) {
    switch (r) {
        case HitResult::Ignored: return "Ignored";
        case HitResult::Damaged: return "Damaged";
        case HitResult::Killed: return "Killed";
        case HitResult::Pushed: return "Pushed";
        case HitResult::Paralyzed: return "Paralyzed";
        case HitResult::Immune: return "Immune";
        case HitResult::Frozen: return "Frozen";
        case HitResult::Evaporated: return "Evaporated";
        case HitResult::Squashed: return "Squashed";
        case HitResult::HurtAttacker: return "Hurt attacker";
    }
    return "";
}

}  // namespace

void EnemyTemplateEditor::buildRows() {
    rows_.clear();
    std::string section;
    const auto& defs = enemytpl::fieldDefs();
    for (size_t i = 0; i < defs.size(); ++i) {
        if (defs[i].section != section) {
            section = defs[i].section;
            Row h;
            h.header = true;
            h.text = section;
            if (!donors_.empty() && (section == "Base" || section == "Appearance" || section == "Attack" || section == "Interaction"))
                h.text += "   [click: copy from another]";
            rows_.push_back(h);
        }
        Row r;
        r.field = static_cast<int>(i);
        rows_.push_back(r);
    }
}

void EnemyTemplateEditor::open(SDL_Renderer* r, const json& level, int index) {
    close();
    r_ = r;
    open_ = true;
    index_ = -1;
    others_ = json::array();
    if (auto it = level.find("CustomEnemyTemplate"); it != level.end() && it->is_array()) others_ = *it;
    if (index >= 0 && index < static_cast<int>(others_.size()) && others_[static_cast<size_t>(index)].is_object()) {
        tpl_ = others_[static_cast<size_t>(index)];
        index_ = index;
        originalId_ = tpl_.contains("ID") && tpl_["ID"].is_string() ? tpl_["ID"].get<std::string>() : std::string();
    } else {
        tpl_ = enemytpl::makeNewTemplate(level);
        originalId_.clear();
    }
    donors_.clear();
    donor_ = 0;
    for (size_t i = 0; i < others_.size(); ++i)
        if (static_cast<int>(i) != index_ && others_[i].is_object()) donors_.push_back({others_[i].value("ID", std::string()), others_[i]});
    buildRows();
    focus_ = 0;
    scroll_ = 0;
    editing_ = false;
    status_.clear();
    marioX_ = 130.0f;
    marioY_ = 80.0f;
    soundOn_ = false;
    hurtFlash_ = 0;
    pictureKey_.clear();
    loadPictures(level.contains("Texture") ? level["Texture"] : json::array());
    restart();
}

void EnemyTemplateEditor::load(const json& tpl) {
    tpl_ = tpl;
    changed();
}

void EnemyTemplateEditor::addDonors(const std::vector<std::pair<std::string, json>>& more) {
    donors_.insert(donors_.end(), more.begin(), more.end());
    buildRows();
}

void EnemyTemplateEditor::close() {
    for (SDL_Texture* t : textures_)
        if (t) SDL_DestroyTexture(t);
    textures_.clear();
    images_.clear();
    enemy_.reset();
    shots_.clear();
    if (editing_) SDL_StopTextInput();
    editing_ = false;
    open_ = false;
}

void EnemyTemplateEditor::loadPictures(const json& textures) {
    for (SDL_Texture* t : textures_)
        if (t) SDL_DestroyTexture(t);
    images_ = textures.is_array() ? loadPixelArtImages(textures) : std::vector<PixelArtImage>{};
    textures_.assign(images_.size(), nullptr);
}

SDL_Texture* EnemyTemplateEditor::textureFor(const std::string& id) {
    for (size_t i = 0; i < images_.size(); ++i) {
        if (images_[i].id != id) continue;
        if (!textures_[i]) {
            PixelArtImage& im = images_[i];
            SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(im.rgba.data(), im.width, im.height, 32, im.width * 4, SDL_PIXELFORMAT_RGBA32);
            if (!s) return nullptr;
            textures_[i] = SDL_CreateTextureFromSurface(r_, s);
            SDL_FreeSurface(s);
            if (textures_[i]) SDL_SetTextureBlendMode(textures_[i], SDL_BLENDMODE_BLEND);
        }
        return textures_[i];
    }
    return nullptr;
}

void EnemyTemplateEditor::restart() {
    json list = others_.is_array() ? others_ : json::array();
    bool replaced = false;
    if (index_ >= 0 && index_ < static_cast<int>(list.size())) {
        list[static_cast<size_t>(index_)] = tpl_;
        replaced = true;
    }
    if (!replaced) list.push_back(tpl_);
    const CustomEnemySpec spec = resolveCustomTemplate(tpl_);
    // The enemy stands on the floor (row 5 = y 80), in the middle, facing left.
    enemy_ = std::make_unique<CustomEnemy>(80.0f, 80.0f, spec, std::make_shared<const json>(std::move(list)));
    enemy_->setFaceLeft(true);
    shots_.clear();
    resetIn_ = -1;
    hurtFlash_ = 0;
}

void EnemyTemplateEditor::changed() {
    status_.clear();
    restart();
}

void EnemyTemplateEditor::tick() {
    if (!open_) return;
    ++ticks_;
    if (!enemy_) restart();
    if (resetIn_ >= 0 && --resetIn_ < 0) { restart(); return; }
    const auto solid = [](int tx, int ty) { return tx <= 0 || tx >= 9 || ty >= 5; };
    enemy_->tick(solid, 1000.0f, marioX_, marioY_, marioX_ < enemy_->x() ? 1 : -1);
    const CustomEnemyContact c = enemy_->checkMario(marioX_, marioY_, 12.0f, 16.0f, 0.0f, marioY_);
    if (c.hurt) hurtFlash_ = 15;
    if (hurtFlash_ > 0) --hurtFlash_;
    CustomEnemyEvents ev = enemy_->takeEvents();
    if (soundOn_)
        for (const std::string& s : ev.sounds) playSE(s);
    for (const FireRequest& f : ev.fires) {
        if (f.weapon == Weapon::FanBurst) {
            for (int dy : {-1, 0, 1}) shots_.push_back({f.x, f.y, 2.5f * f.dir, 50, 1.2f * dy});
        } else if (f.weapon == Weapon::Ricochet) {
            shots_.push_back({f.x, f.y, 4.0f * f.dir, 180, 4.0f, true});
        } else shots_.push_back({f.x, f.y, 2.0f * f.dir, 50});
    }
    if (ev.transformed) status_ = "Transformed";
    for (Shot& s : shots_) {
        if (s.bounce) {
            if (s.x + s.vx < 16 || s.x + s.vx >= 144) s.vx = -s.vx;
            if (s.y + s.vy < 0 || s.y + s.vy >= 80) s.vy = -s.vy;
        }
        s.x += s.vx;
        s.y += s.vy;
        --s.life;
    }
    shots_.erase(std::remove_if(shots_.begin(), shots_.end(), [](const Shot& s) { return s.life <= 0; }), shots_.end());
    const bool lost = enemy_->x() < -24 || enemy_->x() > kRoomW + 24 || enemy_->y() < -60 || enemy_->y() > kRoomH + 60;
    if (resetIn_ < 0 && (enemy_->gone() || lost)) resetIn_ = lost ? 20 : 45;
}

void EnemyTemplateEditor::press(int b) {
    if (!enemy_ || enemy_->gone()) { restart(); return; }
    switch (b) {
        case 0: {
            const float top = enemy_->y() - enemy_->height();
            const CustomEnemyContact c = enemy_->checkMario(enemy_->x(), top + 2.0f, 12.0f, 16.0f, 3.0f, top - 6.0f);
            status_ = c.stomp ? "Stomp: Mario bounces" : c.hurt ? "Stomp: Mario is hurt" : "Stomp: nothing happens";
            break;
        }
        case 1: status_ = std::string("Fireball: ") + resultName(enemy_->hit(HitKind::FireBall, marioX_)); break;
        case 2: status_ = std::string("Iceball: ") + resultName(enemy_->hit(HitKind::IceBall, marioX_)); break;
        case 3: status_ = std::string("Shell: ") + resultName(enemy_->hit(HitKind::Shell, marioX_)); break;
        default: restart(); status_.clear(); break;
    }
}

UiRect EnemyTemplateEditor::roomRect() const { return {252, 39, kRoomW, kRoomH}; }

std::vector<EnemyTemplateEditor::Btn> EnemyTemplateEditor::buttons() const {
    std::vector<Btn> b;
    b.push_back({{10, 9, 48, 15}, "", 10});  // Back = Cancel
    b.push_back({{252, 139, 38, 14}, "Stomp", 0});
    b.push_back({{292, 139, 38, 14}, "Fire", 1});
    b.push_back({{332, 139, 38, 14}, "Ice", 2});
    b.push_back({{372, 139, 38, 14}, "Shell", 3});
    b.push_back({{252, 155, 46, 14}, "Reset", 4});
    b.push_back({{300, 155, 64, 14}, soundOn_ ? "Sound" : "Muted", 5});
    b.push_back({{366, 155, 44, 14}, "Play", 6});
    b.push_back({{252, 171, 98, 14}, "Draw picture", 7});
    b.push_back({{352, 171, 58, 14}, "Add +", 8});
    b.push_back({{252, 200, 76, 15}, "Save", 9});
    b.push_back({{334, 200, 76, 15}, "Cancel", 10});
    return b;
}

void EnemyTemplateEditor::moveMario(int mx, int my) {
    const UiRect rc = roomRect();
    marioX_ = static_cast<float>(std::clamp(mx - rc.x, 22, kRoomW - 22));  // between the walls (16 px) and Mario's half width
    marioY_ = static_cast<float>(std::clamp(my - rc.y, 16, 80));            // feet: above the floor
}

bool EnemyTemplateEditor::fieldIsPicture() const {
    return focus_ >= 0 && focus_ < static_cast<int>(enemytpl::fieldDefs().size()) &&
           enemytpl::fieldDefs()[static_cast<size_t>(focus_)].kind == Kind::Pictures;
}

void EnemyTemplateEditor::focusKey(const std::string& key) {
    const auto& defs = enemytpl::fieldDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        if (defs[i].key == key) focus_ = static_cast<int>(i);
    ensureVisible();
}

void EnemyTemplateEditor::ensureVisible() {
    int row = 0;
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i].field == focus_) row = static_cast<int>(i);
    if (row > 0 && rows_[static_cast<size_t>(row) - 1].header) --row;  // show the section title above the first row
    const int top = row, bottom = row + (rows_[static_cast<size_t>(row)].header ? 2 : 1);
    if (top < scroll_) scroll_ = top;
    if (bottom > scroll_ + kVisible) scroll_ = bottom - kVisible;
    scroll_ = std::clamp(scroll_, 0, std::max(0, static_cast<int>(rows_.size()) - kVisible));
}

std::string EnemyTemplateEditor::editLabel() const {
    const auto& defs = enemytpl::fieldDefs();
    return focus_ >= 0 && focus_ < static_cast<int>(defs.size()) ? defs[static_cast<size_t>(focus_)].label : std::string("Value");
}

void EnemyTemplateEditor::startEdit(const FieldDef& f) {
    editing_ = true;
    const json v = enemytpl::valueOf(f, tpl_);
    if (f.kind == Kind::Text || f.kind == Kind::Pictures) editBuf_ = v.is_string() ? v.get<std::string>() : std::string();
    else {
        editBuf_ = enemytpl::valueText(f, tpl_);
    }
    SDL_StartTextInput();
}

void EnemyTemplateEditor::finishEdit(bool commit, const json& level) {
    (void)level;
    SDL_StopTextInput();
    editing_ = false;
    if (!commit) return;
    const FieldDef& f = enemytpl::fieldDefs()[static_cast<size_t>(focus_)];
    if (f.key == "ID") {
        std::string id = editBuf_;
        const size_t a = id.find_first_not_of(" \t"), b = id.find_last_not_of(" \t");
        id = a == std::string::npos ? std::string() : id.substr(a, b - a + 1);
        if (id.empty()) { status_ = "The ID cannot be empty"; return; }
        for (const std::string& other : enemytpl::templateIds(json{{"CustomEnemyTemplate", others_}}))
            if (other == id && id != originalId_) { status_ = "That ID is already used"; return; }
    }
    if (!enemytpl::setTyped(f, tpl_, editBuf_)) { status_ = "Not a valid value"; return; }
    changed();
}

void EnemyTemplateEditor::playFocusedSound() {
    const FieldDef& f = enemytpl::fieldDefs()[static_cast<size_t>(focus_)];
    if (f.kind != Kind::Sound) { status_ = "Pick a sound row first"; return; }
    const json v = enemytpl::valueOf(f, tpl_);
    const std::string name = v.is_string() && !v.get<std::string>().empty() ? v.get<std::string>() : enemytpl::defaultSound(f.key);
    playSE(name);
    status_ = "Playing " + name;
}

int EnemyTemplateEditor::pictureIndexToEdit(const json& level) const {
    if (!fieldIsPicture()) return -1;
    const json v = enemytpl::valueOf(enemytpl::fieldDefs()[static_cast<size_t>(focus_)], tpl_);
    std::string first = v.is_string() ? v.get<std::string>() : std::string();
    if (const size_t c = first.find(','); c != std::string::npos) first = first.substr(0, c);
    while (!first.empty() && first.front() == ' ') first.erase(first.begin());
    while (!first.empty() && first.back() == ' ') first.pop_back();
    if (first.empty() || !level.contains("Texture") || !level["Texture"].is_array()) return -1;
    const json& list = level["Texture"];
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].is_object() && list[i].value("ID", std::string()) == first) return static_cast<int>(i);
    return -1;
}

void EnemyTemplateEditor::pictureSaved(const json& level, const std::string& id, bool wasNew) {
    loadPictures(level.contains("Texture") ? level["Texture"] : json::array());
    if (wasNew && !pictureKey_.empty()) {
        focusKey(pictureKey_);
        const FieldDef* f = enemytpl::findField(pictureKey_);
        const json v = f ? enemytpl::valueOf(*f, tpl_) : json();
        const std::string cur = v.is_string() ? v.get<std::string>() : std::string();
        enemytpl::setTemplateField(tpl_, pictureKey_, cur.empty() ? id : cur + "," + id);
    }
    changed();
}

EnemyTemplateEditor::Result EnemyTemplateEditor::doButton(int id) {
    switch (id) {
        case 0: case 1: case 2: case 3: case 4: press(id); return Result::None;
        case 5: soundOn_ = !soundOn_; return Result::None;
        case 6: playFocusedSound(); return Result::None;
        case 7:
            if (!fieldIsPicture()) { status_ = "Pick a picture row first"; return Result::None; }
            pictureKey_ = enemytpl::fieldDefs()[static_cast<size_t>(focus_)].key;
            return Result::DrawPicture;
        case 8: {
            if (!fieldIsPicture()) { status_ = "Pick a picture row first"; return Result::None; }
            // appendNextPicture needs the level's pictures: the loaded images are the same list.
            json textures = json::array();
            for (const PixelArtImage& im : images_) textures.push_back({{"ID", im.id}});
            const FieldDef& f = enemytpl::fieldDefs()[static_cast<size_t>(focus_)];
            const json v = enemytpl::valueOf(f, tpl_);
            const std::string next = enemytpl::appendNextPicture(json{{"Texture", textures}}, v.is_string() ? v.get<std::string>() : std::string());
            enemytpl::setTemplateField(tpl_, f.key, next);
            changed();
            return Result::None;
        }
        case 9: return Result::Save;
        case 10: return Result::Cancel;
    }
    return Result::None;
}

EnemyTemplateEditor::Result EnemyTemplateEditor::handleEvent(const SDL_Event& e, const json& level) {
    const auto& defs = enemytpl::fieldDefs();
    const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0, ctrl = (SDL_GetModState() & KMOD_CTRL) != 0;
    auto jumpSection = [&](int tab) {
        for (size_t i = 0; i < defs.size(); ++i) {
            if (defs[i].section != kSections[tab].section) continue;
            focus_ = static_cast<int>(i);
            scroll_ = static_cast<int>(rows_.size());
            ensureVisible();
            break;
        }
    };
    auto step = [&](int dir, bool big) {
        if (enemytpl::stepValue(defs[static_cast<size_t>(focus_)], tpl_, dir, big, level)) changed();
        else if (defs[static_cast<size_t>(focus_)].kind == Kind::Pictures) status_ = "The level has no pictures yet";
    };
    switch (e.type) {
        case SDL_TEXTINPUT:
            if (editing_ && editBuf_.size() < 200) editBuf_ += e.text.text;
            return Result::None;
        case SDL_MOUSEWHEEL:
            scroll_ = std::clamp(scroll_ - e.wheel.y * 3, 0, std::max(0, static_cast<int>(rows_.size()) - kVisible));
            return Result::None;
        case SDL_MOUSEMOTION:
            px_ = static_cast<float>(e.motion.x);
            py_ = static_cast<float>(e.motion.y);
            if (draggingMario_) moveMario(e.motion.x, e.motion.y);
            return Result::None;
        case SDL_MOUSEBUTTONUP:
            draggingMario_ = false;
            return Result::None;
        case SDL_MOUSEBUTTONDOWN: {
            const int x = e.button.x, y = e.button.y;
            if (editing_) { finishEdit(true, level); return Result::None; }
            for (int i = 0; i < 6; ++i)
                if (sectionRect(i).contains(x,y)) { jumpSection(i); return Result::None; }
            for (const Btn& b : buttons())
                if (b.rc.contains(x, y)) {
                    if ((b.id == 7 || b.id == 8) && !fieldIsPicture()) focusKey("PixelArtID");  // the picture buttons work from any row
                    return doButton(b.id);
                }
            if (roomRect().contains(x, y)) {
                draggingMario_ = true;
                moveMario(x, y);
                return Result::None;
            }
            if (x >= kListX && x < kListX + kListW && y >= kListY && y < kListY + kVisible * kRowH) {
                const int ri = scroll_ + (y - kListY) / kRowH;
                if (ri < 0 || ri >= static_cast<int>(rows_.size())) return Result::None;
                if (const Row& row = rows_[static_cast<size_t>(ri)]; row.header) {  // a section title: take the next donor's
                    const size_t cut = row.text.find("   [");
                    if (cut == std::string::npos || donors_.empty()) return Result::None;
                    const auto& [name, from] = donors_[donor_++ % donors_.size()];
                    enemytpl::copySection(tpl_, from, row.text.substr(0, cut));
                    changed();
                    status_ = row.text.substr(0, cut) + " copied from " + name;
                    return Result::None;
                }
                focus_ = rows_[static_cast<size_t>(ri)].field;
                const FieldDef& f = defs[static_cast<size_t>(focus_)];
                switch (rowButtonAt(x, f.kind != Kind::Text, f.key != "ID")) {  // #40: the row's own buttons
                    case kRowMinus: step(-1, shift); return Result::None;
                    case kRowPlus: step(1, shift); return Result::None;
                    case kRowReset:
                        enemytpl::unsetField(tpl_, f.key);
                        changed();
                        status_ = f.label + std::string(": default");
                        return Result::None;
                    default: break;
                }
                const bool typed = f.kind == Kind::Text || f.kind == Kind::Pictures || f.kind == Kind::Int || f.kind == Kind::Float;
                if (f.kind == Kind::Text || (typed && x < kValueX && e.button.button == SDL_BUTTON_LEFT)) { startEdit(f); return Result::None; }
                if (x < kValueX) return Result::None;  // the label: just focus
                int dir = (kValueX + kListX + kListW) / 2 > x ? -1 : 1;
                if (e.button.button == SDL_BUTTON_RIGHT) dir = -dir;
                if (f.kind == Kind::Bool) dir = 1;
                step(dir, shift);
            }
            return Result::None;
        }
        case SDL_KEYDOWN: {
            const SDL_Keycode k = e.key.keysym.sym;
            if (editing_) {
                if (k == SDLK_RETURN || k == SDLK_KP_ENTER) finishEdit(true, level);
                else if (k == SDLK_ESCAPE) finishEdit(false, level);
                else if (k == SDLK_BACKSPACE && !editBuf_.empty()) {
                    while (!editBuf_.empty() && (static_cast<unsigned char>(editBuf_.back()) & 0xC0) == 0x80) editBuf_.pop_back();
                    if (!editBuf_.empty()) editBuf_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
                }
                return Result::None;
            }
            const int n = static_cast<int>(defs.size());
            if (k == SDLK_ESCAPE) return Result::Cancel;
            if (ctrl && k == SDLK_s) return Result::Save;
            switch (k) {
                case SDLK_TAB:
                    for (int i = 0; i < 6; ++i)
                        if (defs[focus_].section == kSections[i].section) { jumpSection((i + (shift ? 5 : 1)) % 6); break; }
                    return Result::None;
                case SDLK_UP: focus_ = (focus_ + n - 1) % n; ensureVisible(); return Result::None;
                case SDLK_DOWN: focus_ = (focus_ + 1) % n; ensureVisible(); return Result::None;
                case SDLK_PAGEUP: focus_ = std::max(0, focus_ - 8); ensureVisible(); return Result::None;
                case SDLK_PAGEDOWN: focus_ = std::min(n - 1, focus_ + 8); ensureVisible(); return Result::None;
                case SDLK_HOME: focus_ = 0; ensureVisible(); return Result::None;
                case SDLK_END: focus_ = n - 1; ensureVisible(); return Result::None;
                case SDLK_LEFT: step(-1, shift); return Result::None;
                case SDLK_RIGHT: step(1, shift); return Result::None;
                case SDLK_RETURN: case SDLK_KP_ENTER: {
                    const FieldDef& f = defs[static_cast<size_t>(focus_)];
                    if (f.kind == Kind::Text || f.kind == Kind::Pictures || f.kind == Kind::Int || f.kind == Kind::Float) startEdit(f);
                    else step(1, false);
                    return Result::None;
                }
                case SDLK_DELETE: {
                    const FieldDef& f = defs[static_cast<size_t>(focus_)];
                    if (f.key == "ID") { status_ = "The ID stays"; return Result::None; }
                    enemytpl::unsetField(tpl_, f.key);
                    changed();
                    return Result::None;
                }
                case SDLK_BACKSPACE: {  // a picture list: drop the last picture
                    const FieldDef& f = defs[static_cast<size_t>(focus_)];
                    if (f.kind != Kind::Pictures) return Result::None;
                    std::string cur = enemytpl::valueOf(f, tpl_).is_string() ? enemytpl::valueOf(f, tpl_).get<std::string>() : std::string();
                    if (const size_t c = cur.rfind(','); c != std::string::npos) cur.erase(c);
                    else cur.clear();
                    if (cur.empty()) enemytpl::unsetField(tpl_, f.key);
                    else enemytpl::setTemplateField(tpl_, f.key, cur);
                    changed();
                    return Result::None;
                }
                case SDLK_1: return doButton(0);
                case SDLK_2: return doButton(1);
                case SDLK_3: return doButton(2);
                case SDLK_4: return doButton(3);
                case SDLK_r: return doButton(4);
                case SDLK_m: return doButton(5);
                case SDLK_p: return doButton(6);
                case SDLK_d: return doButton(7);
                case SDLK_a: return doButton(8);
                case SDLK_LEFTBRACKET: marioX_ = std::max(22.0f, marioX_ - 4.0f); return Result::None;
                case SDLK_RIGHTBRACKET: marioX_ = std::min(static_cast<float>(kRoomW - 22), marioX_ + 4.0f); return Result::None;
                default: return Result::None;
            }
        }
        default: return Result::None;
    }
}

void EnemyTemplateEditor::draw(SDL_Renderer* r, const UiSkin& skin) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    const auto& defs = enemytpl::fieldDefs();
    const std::string id = tpl_.contains("ID") && tpl_["ID"].is_string() ? tpl_["ID"].get<std::string>() : std::string();
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    SDL_Rect area;  // the menu area: kit::beginScaled drops the viewport, this screen is laid out inside it
    SDL_RenderGetViewport(r, &area);
    kit::beginScaled(r, static_cast<float>(screenLayout().uiScale));
    SDL_RenderSetViewport(r, &area);
    const kit::Look& K = kit::look();
    auto F = [](const UiRect& u) { return kit::FRect{static_cast<float>(u.x), static_cast<float>(u.y), static_cast<float>(u.w), static_cast<float>(u.h)}; };
    // Text cut with "..." to `maxW`, centred on the row (y, h).
    auto label = [&](std::string s, float x, float y, float h, float size, kit::Argb c, kit::Align al, float maxW,
                     kit::Weight w = kit::Weight::Regular) {
        if (kit::textW(s, size, w) > maxW) {
            while (!s.empty() && kit::textW(s + "...", size, w) > maxW) s.pop_back();
            s += "...";
        }
        kit::textMid(r, s, x, y, h, size, c, al, w);
    };
    constexpr float kTxt = 6.0f, kTiny = 5.0f;
    const kit::FRect win{2, 2, 412, 236};
    kit::window(r, win);
    kit::headerStrip(r, {win.x, win.y, win.w, 24});
    kit::backButton(r, {});
    label(id, 104, win.y, 24, 7, K.text, kit::Align::Left, 200, kit::Weight::Bold);
    label("Custom enemy", win.r() - 8, win.y, 24, kTiny, K.textDim, kit::Align::Right, 90);

    // ---- field list
    for (int i = 0; i < 6; ++i) {
        const auto& tab = kSections[i];
        const auto box = F(sectionRect(i));
        const bool active = defs[focus_].section == tab.section;
        const bool hover = box.contains(px_,py_);
        kit::roundFill(r,box,7,active || hover ? K.hover : K.panel);
        kit::roundFrame(r,box,7,active ? 0.9f : 0.5f,active ? K.focus : K.border);
        kit::icon(r,tab.icon,box.x+10,box.cy(),9,active ? K.accent : K.text);
        label(tab.label,box.x+18,box.y,box.h,kTxt,K.text,kit::Align::Left,box.w-21,kit::Weight::Bold);
    }
    for (int i = 0; i < kVisible; ++i) {
        const int ri = scroll_ + i;
        if (ri >= static_cast<int>(rows_.size())) break;
        const Row& row = rows_[static_cast<size_t>(ri)];
        const float y = static_cast<float>(kListY + i * kRowH);
        if (row.header) {
            label(row.text, kListX + 4.0f, y, kRowH, kTxt, K.accent, kit::Align::Left, kListW - 12.0f, kit::Weight::Bold);
            continue;
        }
        const FieldDef& f = defs[static_cast<size_t>(row.field)];
        const bool foc = row.field == focus_;
        const bool isSet = tpl_.contains(f.key) && !tpl_[f.key].is_null();
        const kit::FRect rowRc{kListX + 0.0f, y, kListW - 8.0f, kRowH - 1.0f};
        if (foc) {
            kit::roundFill(r, rowRc, rowRc.h / 2.0f, K.hover);
            kit::roundFrame(r, rowRc, rowRc.h / 2.0f, 0.75f, K.focus);
        }
        label(f.label, kLabelX + 0.0f, y, rowRc.h, kTxt, K.text, kit::Align::Left, kValueX - kLabelX - 4.0f);
        std::string v;
        if (foc && editing_) v = editBuf_ + ((ticks_ / 20) % 2 ? "_" : " ");
        else {
            v = enemytpl::valueText(f, tpl_);
            if (const size_t p = v.find(" player"); p != std::string::npos) v.erase(p, 7);  // "Chase (Smooth)": it fits
            if (foc && f.kind != Kind::Text) v = "< " + v + " >";  // arrows on the row in use
        }
        // #40: minus / plus / default buttons at the row's right end (hover lit; the default one dim while the value is the default)
        const bool steps = f.kind != Kind::Text, resets = f.key != "ID";
        const int over = rowButtonAt(static_cast<int>(px_), steps, resets);
        const bool rowHover = py_ >= y && py_ < y + rowRc.h;
        float valueRight = rowRc.r() - 6;
        for (int b = kRowMinus; b <= kRowReset; ++b) {
            if ((b == kRowReset && !resets) || (b != kRowReset && !steps)) continue;
            const float bx = static_cast<float>(kRowEnd - (3 - b) * kRowBtnW);
            const kit::FRect brc{bx + 0.5f, y + 1.0f, kRowBtnW - 1.0f, rowRc.h - 2.0f};
            const bool lit = rowHover && over == b;
            kit::roundFill(r, brc, 2.0f, lit ? K.accent : K.panelAlt);
            const kit::Icon ic = b == kRowMinus ? kit::Icon::Minus : b == kRowPlus ? kit::Icon::Plus : kit::Icon::Reset;
            kit::icon(r, ic, brc.cx(), brc.cy(), 6.0f, lit ? K.accentText : b == kRowReset && !isSet ? K.textDim : K.text);
            valueRight = std::min(valueRight, bx - 2.0f);
        }
        const float room = valueRight - kValueX;
        while (foc && editing_ && v.size() > 1 && kit::textW(v, kTxt) > room) v.erase(v.begin());  // typing: show the end
        label(v, valueRight, y, rowRc.h, kTxt, isSet || f.kind == Kind::Text ? K.text : K.textDim, kit::Align::Right, room);
    }
    if (const int n = static_cast<int>(rows_.size()); n > kVisible) {
        const kit::FRect track{kListX + kListW - 5.0f, kListY + 0.0f, 3, kVisible * kRowH - 1.0f};
        kit::roundFill(r, track, 1.5f, K.border);
        const float h = track.h * kVisible / n;
        kit::roundFill(r, {track.x, track.y + (track.h - h) * scroll_ / std::max(1, n - kVisible), track.w, h}, 1.5f, K.accent);
    }

    const UiRect room = roomRect();
    label("Preview (drag Mario)", room.x + room.w / 2.0f, room.y - 11.0f, 10, kTiny, K.textDim, kit::Align::Center, 160);
    for (const Btn& b : buttons())
        if (!b.label.empty())  // the Back pill is drawn above; its entry is only for clicks
        kit::button(r, 0xE7000u + static_cast<uint32_t>(b.id), F(b.rc), b.label, b.id == 9, {}, kit::Icon::None, kTiny);
    const std::string note = !status_.empty() ? status_ : enemy_ && !enemy_->spec().found ? "No picture: a block is shown" : "";
    label(note, 252, 188, 9, kTiny, K.accent, kit::Align::Left, 158);
    std::string keys = editing_ ? "Type the value   Enter OK   Esc cancel"
                                : "Left/Right change  Enter type  Del default";
    if (PadPrompts::active)  // the pad mapping (Editor::padPopup)
        keys = "D-Pad change   " + Prompt::label(Prompt::Confirm) + " type   " + Prompt::label(Prompt::Menu) + " save   " +
               Prompt::label(Prompt::Back) + " cancel";
    label(keys, 208, 221, 12, kTiny, K.textDim, kit::Align::Center, 396);
    kit::end(r);

    // ---- preview room
    fillBox(r, room, 0x20, 0x30, 0x58);
    const SDL_Rect clip{room.x, room.y, room.w, room.h};
    SDL_RenderSetClipRect(r, &clip);
    fillBox(r, {room.x, room.y + 80, room.w, 16}, 0x70, 0x50, 0x30);       // floor (tile row 5)
    fillBox(r, {room.x, room.y, 16, 80}, 0x70, 0x50, 0x30);                // left wall (column 0)
    fillBox(r, {room.x + room.w - 16, room.y, 16, 80}, 0x70, 0x50, 0x30);  // right wall (column 9)
    fillBox(r, {room.x, room.y + 80, room.w, 1}, 0x98, 0x78, 0x50);
    const bool blink = hurtFlash_ > 0 && (hurtFlash_ / 3) % 2;
    const UiRect mario{room.x + static_cast<int>(marioX_) - 6, room.y + static_cast<int>(marioY_) - 16, 12, 16};
    fillBox(r, mario, blink ? 0xE0 : 0x40, blink ? 0x30 : 0x60, blink ? 0x30 : 0xE0, 0xE0);
    frameBox(r, mario, 0xFF, 0xFF, 0xFF, 0xA0);
    skin.text(r, "M", mario.x + 6, mario.y + 4, edlook::text(), BitmapFont::Align::Center, false);
    if (enemy_) {
        const CustomEnemy& ce = *enemy_;
        const float hw = ce.halfWidth(), hh = ce.height() * ce.squashScale();
        const SDL_Rect dst{room.x + static_cast<int>(std::lround(ce.x() - hw)), room.y + static_cast<int>(std::lround(ce.y() - hh)),
                           std::max(1, static_cast<int>(std::lround(hw * 2.0f))), std::max(1, static_cast<int>(std::lround(hh)))};
        SDL_Texture* tex = textureFor(ce.currentPictureId());
        if (tex) {
            if (ce.frozen()) SDL_SetTextureColorMod(tex, 150, 200, 255);
            SDL_SetTextureAlphaMod(tex, ce.flashing() ? 110 : 255);
            // Match drawCustomEnemyArt. The yellow hitbox can be narrower than the artwork.
            int w = 0, h = 0;
            SDL_QueryTexture(tex, nullptr, nullptr, &w, &h);
            const int scale = ce.spec().powerUp ? 2 : 1;
            const int height = std::max(1, int(std::lround(h * scale * ce.squashScale())));
            const SDL_Rect art{room.x + int(std::lround(ce.x())) - w * scale / 2,
                               room.y + int(std::lround(ce.y() + ce.spec().pictureDrop * scale)) - height,
                               w * scale, height};
            SDL_RenderCopyEx(r, tex, nullptr, &art, ce.rotation(), nullptr,
                             static_cast<SDL_RendererFlip>((ce.flipX() ? SDL_FLIP_HORIZONTAL : 0) | (ce.flipY() ? SDL_FLIP_VERTICAL : 0)));
            SDL_SetTextureColorMod(tex, 255, 255, 255);
            SDL_SetTextureAlphaMod(tex, 255);
        } else {
            fillBox(r, {dst.x, dst.y, dst.w, dst.h}, 0xA0, 0x40, 0x80, 0xB0);  // no picture: a plain block
            skin.text(r, "?", dst.x + dst.w / 2, dst.y + dst.h / 2 - 4, edlook::text(), BitmapFont::Align::Center, false);
        }
        frameBox(r, {dst.x, dst.y, dst.w, dst.h}, 0xFF, 0xE0, 0x40, 0x90);  // the hit box
        if (ce.spec().showHPBar) {
            const int bw = std::max(8, dst.w);
            fillBox(r, {dst.x, dst.y - 5, bw, 3}, 0x30, 0x10, 0x10);
            fillBox(r, {dst.x, dst.y - 5, static_cast<int>(bw * ce.hpRatio()), 3}, 0x40, 0xD0, 0x40);
        }
    }
    for (const Shot& s : shots_) fillBox(r, {room.x + static_cast<int>(s.x) - 1, room.y + static_cast<int>(s.y) - 1, 3, 3}, 0xFF, 0x80, 0x20);
    SDL_RenderSetClipRect(r, nullptr);
    frameBox(r, room, 0xA0, 0xA0, 0xB8);
}

// ================================================================= Editor glue =================================================================

// Manage > Enter on a template row (index) or "New enemy template..." (-1). Nothing in the level changes until Save.
// One "Custom" tile per template of the open level and a "My library" tile per saved enemy, at the end of the tab that has
// the "Custom Enemy" tile.
void Editor::syncCustomPalette() {
    const std::vector<std::string> ids = enemytpl::templateIds(viewer_.levelData());
    if (libraryDirty_ || libraryFrom_ != viewer_.styleSpriteDirs()) loadLibrary();
    static std::set<std::string> names;  // the entries' name / tpl pointers (never freed: palette copies hold them)
    const auto intern = [&](const std::string& n) { return names.insert(n).first->c_str(); };
    std::vector<std::string> want = ids;
    std::vector<std::string> shelf, own;
    for (const auto& [stem, entry] : library_) {
        want.push_back("lib:" + stem);
        if (stem[0] == '&') shelf.push_back(stem.substr(1));
        if (stem[0] == '@') own.push_back(stem.substr(1));
    }
    news_.meet("c", shelf);
    news_.meet("c@" + viewer_.styleName(), own);
    for (PaletteTab& tab : paletteTabsMutable()) {
        bool home = false;
        for (const PalettePanel& p : tab.panels)
            for (const PaletteButton& b : p.buttons) home = home || (!b.variants.empty() && b.variants[0].type == 3068 && !*b.variants[0].tpl);
        if (!home) continue;
        const auto ours = [](const PalettePanel& p) { return std::string(p.name) == "Custom" || std::string(p.name) == "My library" || std::string(p.name) == "Style enemies" || std::string(p.name) == "Creatures"; };
        std::vector<std::string> shown;
        for (const PalettePanel& p : tab.panels)
            if (ours(p))
                for (const PaletteButton& b : p.buttons) shown.push_back(b.variants[0].tpl);
        if (shown == want) break;
        while (!tab.panels.empty() && ours(tab.panels.back())) tab.panels.pop_back();
        if (!ids.empty()) {
            PalettePanel panel{"Custom", {}};
            for (const std::string& id : ids) panel.buttons.push_back({{{3068, intern(id), 161, intern(id)}}});
            tab.panels.push_back(std::move(panel));
        }
        // The open style's own enemies ("@"), the ones that come with the game for every style ("&"), then the player's.
        for (const auto& [mark, name] : {std::pair{'@', "Style enemies"}, std::pair{'&', "Creatures"}, std::pair{' ', "My library"}}) {
            PalettePanel panel{name, {}};
            for (const auto& [stem, entry] : library_) {
                const char kind = stem[0] == '@' || stem[0] == '&' ? stem[0] : ' ';
                if (kind == mark) panel.buttons.push_back({{{3068, intern(kind == ' ' ? stem : stem.substr(1)), 161, intern("lib:" + stem)}}});
            }
            if (!panel.buttons.empty()) tab.panels.push_back(std::move(panel));
        }
        break;
    }
    if (*current_.tpl && std::find(want.begin(), want.end(), current_.tpl) == want.end()) current_ = {121, "Ground", 3};  // gone
    if (mode_ == Mode::Edit && tool_ == Tool::Draw && current_.type == 3068 && !*current_.tpl) {
        current_ = prevBrush_;
        openEnemyTemplate(-1);
    } else if (current_.type != 3068 || *current_.tpl) {
        prevBrush_ = current_;
    }
}

std::filesystem::path Editor::libraryDir() const { return std::filesystem::u8path(saveDir_) / "EnemyLibrary"; }

void Editor::loadLibrary() {
    libraryDirty_ = false;
    library_.clear();
    clearLibraryIcons();
    // The style's own enemies: GameThemes/<style>/EnemyLibrary, beside its Sprite folder (Wonder's).
    libraryFrom_ = viewer_.styleSpriteDirs();
    // Its index.json names them, with one small picture of all the icons ({"Icons": sheet, "Size": px, "Enemies": [names]}), so opening the
    // editor reads two small files; each enemy ("File") is read when it is first placed.
    const auto readShelf = [&](const std::filesystem::path& folder, const char* mark) {
        std::string text;
        if (!vfs::readText(folder / "index.json", text)) return;
        const json index = json::parse(text, nullptr, false);
        if (!index.is_object() || !index.contains("Enemies") || !index["Enemies"].is_array()) return;
        const std::string sheet = index.contains("Icons") && index["Icons"].is_string() ? index["Icons"].get<std::string>() : std::string();
        const int size = std::clamp(index.contains("Size") && index["Size"].is_number_integer() ? index["Size"].get<int>() : 64, 8, 512);
        int k = 0;
        for (const json& n : index["Enemies"]) {
            const std::string name = n.is_string() ? n.get<std::string>() : std::string();
            const int at = k++;
            if (name.empty() || name.find_first_of("/\\:") != std::string::npos) continue;
            library_.try_emplace(mark + name, json{{"File", (folder / (name + ".json")).generic_string()}, {"Sheet", sheet}, {"Size", size}, {"At", at}});
        }
    };
    for (const std::string& dir : libraryFrom_) readShelf(std::filesystem::path(dir).parent_path() / "EnemyLibrary", "@");
    // "Creatures": Resources/EnemyLibrary of any data folder, the same in every style (the ones of the rebuilt showcase stages).
    for (const std::string& dir : viewer_.dataDirs()) readShelf(std::filesystem::path(dir) / "Resources" / "EnemyLibrary", "&");
    std::error_code ec;
    for (const auto& f : std::filesystem::directory_iterator(libraryDir(), ec)) {
        if (f.path().extension() != ".json") continue;
        std::ifstream in(f.path(), std::ios::binary);
        json e = json::parse(in, nullptr, false);
        if (e.is_object() && e.contains("Templates")) {
            const auto stem = f.path().stem().u8string();
            library_[std::string(stem.begin(), stem.end())] = std::move(e);
        }
    }
}

const json* Editor::libraryEntry(const std::string& stem) {
    const auto it = library_.find(stem);
    if (it == library_.end()) return nullptr;
    json& entry = it->second;
    if (!entry.contains("Templates")) {
        std::string text;
        if (!entry.contains("File") || !vfs::readText(entry["File"].get<std::string>(), text)) return nullptr;
        json whole = json::parse(text, nullptr, false);
        if (!whole.is_object() || !whole.contains("Templates")) return nullptr;
        for (const char* key : {"Templates", "Texture", "Maker"})
            if (whole.contains(key)) entry[key] = std::move(whole[key]);
    }
    return &entry;
}

void Editor::clearLibraryIcons() {
    for (auto& [stem, icon] : libraryIcons_)
        if (icon.tex) SDL_DestroyTexture(icon.tex);
    libraryIcons_.clear();
}

bool Editor::saveToLibrary(const std::string& templateId) {
    const json& level = viewer_.levelData();
    const std::string maker = level.value("Creator", std::string());
    const json entry = enemytpl::libraryEntry(level, templateId, maker);
    if (entry.is_null()) return false;
    std::string stem = templateId;
    for (char& c : stem)
        if (std::string("<>:\"/\\|?*.").find(c) != std::string::npos || static_cast<unsigned char>(c) < 32) c = '_';
    if (stem.empty()) stem = "Enemy";
    if (libraryDirty_) loadLibrary();
    std::string name = stem;
    for (int n = 2; library_.count(name) && library_[name] != entry; ++n) name = stem + " " + std::to_string(n);
    std::error_code ec;
    std::filesystem::create_directories(libraryDir(), ec);
    std::ofstream out(libraryDir() / std::filesystem::u8path(name + ".json"), std::ios::binary | std::ios::trunc);
    out << entry.dump(1);
    out.close();
    libraryDirty_ = true;
    return static_cast<bool>(out);
}

// A library tile's picture: the saved enemy's own art; false when it has none (the palette icon is drawn).
bool Editor::drawLibraryIcon(const std::string& stem, SDL_Rect box) {
    const auto it = library_.find(stem);
    if (it == library_.end()) return false;
    if (const std::string sheet = it->second.value("Sheet", std::string()); !sheet.empty()) {  // the style's own: from its icon picture
        constexpr int kPerRow = 8;
        const int size = it->second.value("Size", 64), at = it->second.value("At", 0);
        PixelArtImage im;
        im.hdSheet = sheet;
        im.hdX = at % kPerRow * size;
        im.hdY = at / kPerRow * size;
        im.hdW = im.hdH = size;
        SDL_Rect src{};
        if (SDL_Texture* tex = viewer_.sharpPicture(im, src)) {
            const int side = std::min(box.w, box.h);
            const SDL_Rect dst{box.x + (box.w - side) / 2, box.y + (box.h - side) / 2, side, side};
            drawTexture(r_, tex, &src, &dst);
            return true;
        }
    }
    if (!libraryIcons_.count(stem)) {
        LibraryIcon& icon = libraryIcons_[stem];
        const json* entry = libraryEntry(stem);
        if (!entry) return false;
        const json& templates = (*entry)["Templates"];
        if (!templates.is_array() || templates.empty()) return false;
        const CustomEnemy ce(0.0f, 0.0f, resolveCustomTemplate(templates[0]), std::make_shared<const json>(templates));
        const std::string id = ce.currentPictureId();
        json one = json::array();  // only that picture is unpacked
        for (const json& t : entry->value("Texture", json::array()))
            if (!id.empty() && t.is_object() && t.value("ID", std::string()) == id) one.push_back(t);
        std::vector<PixelArtImage> art = loadPixelArtImages(one);
        if (art.empty()) return false;
        icon.image = std::move(art[0]);
        PixelArtImage& im = icon.image;
        if (SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(im.rgba.data(), im.width, im.height, 32, im.width * 4, SDL_PIXELFORMAT_RGBA32)) {
            icon.tex = SDL_CreateTextureFromSurface(r_, surf);
            SDL_FreeSurface(surf);
        }
    }
    const LibraryIcon& icon = libraryIcons_[stem];
    if (SDL_Texture* tex = icon.tex) {
        const PixelArtImage& im = icon.image;
        SDL_Rect src{0, 0, im.width, im.height};
        if (SDL_Texture* sharp = viewer_.sharpPicture(im, src)) tex = sharp;
        const float scale = std::min(1.0f, std::min(box.w / static_cast<float>(im.width), box.h / static_cast<float>(im.height)));
        const int w = std::max(1, static_cast<int>(im.width * scale)), h = std::max(1, static_cast<int>(im.height * scale));
        const SDL_Rect dst{box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h};
        drawTexture(r_, tex, &src, &dst);
        return true;
    }
    return false;
}

bool Editor::armCustom(const std::string& id) {
    syncCustomPalette();
    for (const PaletteTab& tab : paletteTabs())
        for (const PalettePanel& p : tab.panels)
            for (const PaletteButton& b : p.buttons)
                for (const PaletteEntry& e : b.variants)
                    if (!id.empty() && id == e.tpl) {
                        current_ = e;
                        tool_ = Tool::Draw;
                        return true;
                    }
    return false;
}

void Editor::openEnemyTemplate(int index) {
    if (libraryDirty_) loadLibrary();
    json level = viewer_.levelData();  // plus the library's pictures, so a copied Appearance previews
    json& art = level["Texture"];
    if (!art.is_array()) art = json::array();
    std::vector<std::pair<std::string, json>> donors;
    for (const auto& [stem, entry] : library_) {
        if (stem[0] == '@' || !entry.contains("Templates") || !entry["Templates"].is_array() || entry["Templates"].empty()) continue;
        donors.push_back({stem + " (My library)", entry["Templates"][0]});
        for (const json& t : entry.value("Texture", json::array()))
            if (std::none_of(art.begin(), art.end(), [&](const json& a) { return a.value("ID", std::string()) == t.value("ID", std::string()); })) art.push_back(t);
    }
    tplEd_.open(r_, level, index);
    tplEd_.addDonors(donors);
    tplReturn_ = Mode::Manage;
    tplPlaced_ = false;
    mode_ = Mode::EnemyTemplate;
}

void Editor::editPlacedEnemy(const json& obj) {
    const json copy = obj;  // openEnemyTemplate must not outlive a reference into the level
    const int index = enemytpl::templateFor(viewer_.levelData(), copy);
    openEnemyTemplate(index);
    tplObjFields_ = enemytpl::fieldsOf(copy);
    json working = tplEd_.working();
    if (index < 0) working = json{{"ID", working.value("ID", std::string("Enemy1"))}};  // not the new-enemy starter
    for (const auto& [k, v] : tplObjFields_.items()) working[k] = v;
    tplEd_.load(working);
    tplOpened_ = tplEd_.working();
    tplPlaced_ = true;
    tplReturn_ = Mode::Edit;
}

bool Editor::editCustomTile(const PaletteEntry& entry) {
    if (entry.type != 3068 || !*entry.tpl) return false;
    const std::vector<std::string> ids = enemytpl::templateIds(viewer_.levelData());
    const auto it = std::find(ids.begin(), ids.end(), std::string(entry.tpl));
    if (it == ids.end()) return false;  // a "My library" tile
    const json& list = viewer_.levelData()["CustomEnemyTemplate"];
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].is_object() && list[i].value("ID", std::string()) == *it) {
            openEnemyTemplate(static_cast<int>(i));
            tplReturn_ = Mode::Edit;
            return true;
        }
    return false;
}

void Editor::handleEnemyTemplateEvent(const SDL_Event& e) {
    switch (tplEd_.handleEvent(e, viewer_.levelData())) {
        case EnemyTemplateEditor::Result::Save: commitEnemyTemplate(); break;
        case EnemyTemplateEditor::Result::Cancel:
            tplEd_.close();
            mode_ = tplReturn_;
            toast(tplPlaced_ ? "Enemy not changed" : "Template not saved");
            break;
        case EnemyTemplateEditor::Result::DrawPicture: {
            const int index = tplEd_.pictureIndexToEdit(viewer_.levelData());
            pixelReturn_ = Mode::EnemyTemplate;
            pixelFromNew_ = index < 0;
            openPixelArt(index);
            if (mode_ != Mode::PixelArt) pixelReturn_ = Mode::Manage;  // could not open
            break;
        }
        case EnemyTemplateEditor::Result::None: break;
    }
}

// Save: the working copy goes into the level's CustomEnemyTemplate list (the same entry when it is an old one, else appended) as
// one undo step; a changed ID renames every TemplateID / TransformID that named it.
void Editor::commitEnemyTemplate() {
    json& level = viewer_.levelData();
    if (tplPlaced_ && tplEd_.working() == tplOpened_) {  // looked, changed nothing: the level stays as it was
        tplEd_.close();
        mode_ = tplReturn_;
        return;
    }
    pushUndo();
    json tpl = tplEd_.working();
    const std::string oldId = tplEd_.originalId();
    const std::string newId = tpl.contains("ID") && tpl["ID"].is_string() ? tpl["ID"].get<std::string>() : std::string();
    json& list = level["CustomEnemyTemplate"];
    if (!list.is_array()) list = json::array();
    const int index = tplEd_.index();
    if (index >= 0 && index < static_cast<int>(list.size())) {
        if (!oldId.empty()) tpl["ID"] = oldId;  // renameTemplate below moves it (and the references) together
        list[static_cast<size_t>(index)] = tpl;
        if (!oldId.empty() && oldId != newId) enemytpl::renameTemplate(level, oldId, newId);
    } else {
        list.push_back(tpl);
    }
    // A section copied from a library enemy may name pictures the level does not have yet.
    for (const auto& [stem, entry] : library_) {
        const json pics = entry.value("Texture", json::array());
        for (const json& t : pics) {
            const std::string id = t.value("ID", std::string());
            if (id.empty() || tpl.dump().find(id) == std::string::npos) continue;
            json& art = level["Texture"];
            if (!art.is_array()) art = json::array();
            if (std::none_of(art.begin(), art.end(), [&](const json& a) { return a.value("ID", std::string()) == id; })) art.push_back(t);
        }
    }
    int copies = 0;
    if (tplPlaced_)
        copies = enemytpl::updatePlacedCopies(level, newId, tplObjFields_, tplOpened_, tplEd_.working(), index < 0 ? newId : std::string());
    viewer_.objectsChanged();
    markDirty();
    tplEd_.close();
    mode_ = tplReturn_;
    toast(tplPlaced_ ? "Saved " + newId + ": " + std::to_string(copies) + (copies == 1 ? " enemy updated" : " enemies updated")
                     : "Saved template " + newId);
}

void Editor::drawEnemyTemplate() { tplEd_.draw(r_, skin_); }

}  // namespace mvr
