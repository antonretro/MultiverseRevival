#include "game/profile/Profile.h"
#include <algorithm>

namespace mvr::profile {

std::string cleanName(const std::string& raw) {
    std::string out;
    for (unsigned char c : raw)
        if (c >= 0x20 && c <= 0x7E) out.push_back(static_cast<char>(c));
    const size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos) return kDefaultName;
    out = out.substr(first, out.find_last_not_of(' ') - first + 1);
    if (out.size() > kMaxName) out.resize(kMaxName);
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out.empty() ? std::string(kDefaultName) : out;
}

int clampFlag(int flag) {
    if (flag < 0) return kNoFlag;
    return flag >= kFlagCount ? kFlagCount - 1 : flag;
}

Profile sanitized(Profile p) {
    p.name = cleanName(p.name);
    p.flag = clampFlag(p.flag);
    if (p.avatar.w != kAvatarSide || p.avatar.h != kAvatarSide) p.avatar = pixelart::Bitmap(kAvatarSide, kAvatarSide);
    std::vector<pixelart::Bitmap> keep;  // wrong-sized slots are dropped, at most kMaxSlots are kept; the active index follows
    int newActive = -1;
    for (size_t i = 0; i < p.slots.size(); ++i) {
        const bool ok = p.slots[i].w == kAvatarSide && p.slots[i].h == kAvatarSide && static_cast<int>(keep.size()) < kMaxSlots;
        if (!ok) continue;
        if (static_cast<int>(i) == p.activeSlot) newActive = static_cast<int>(keep.size());
        keep.push_back(std::move(p.slots[i]));
    }
    p.slots = std::move(keep);
    p.activeSlot = newActive;
    return p;
}

nlohmann::json toJson(const Profile& p) {
    const Profile s = sanitized(p);
    nlohmann::json slots = nlohmann::json::array();
    for (size_t i = 0; i < s.slots.size(); ++i) slots.push_back(pixelart::makeEntry("Slot" + std::to_string(i + 1), s.slots[i]));
    return {{"Name", s.name}, {"Flag", s.flag}, {"AvatarBg", s.avatarBg}, {"Avatar", pixelart::makeEntry("Avatar", s.avatar)},
            {"Slots", slots}, {"ActiveSlot", s.activeSlot}};
}

Profile fromJson(const nlohmann::json& j) {
    Profile p;
    if (!j.is_object()) return p;
    if (auto it = j.find("Name"); it != j.end() && it->is_string()) p.name = it->get<std::string>();
    if (auto it = j.find("Flag"); it != j.end() && it->is_number_integer()) p.flag = it->get<int>();
    if (auto it = j.find("AvatarBg"); it != j.end() && it->is_number_integer())
        p.avatarBg = std::clamp(it->get<int>(), 0, static_cast<int>(kAvatarBgs.size()) - 1);
    if (auto it = j.find("Avatar"); it != j.end()) {
        if (auto b = pixelart::decodeEntry(*it)) p.avatar = std::move(*b);
    }
    if (auto it = j.find("Slots"); it != j.end() && it->is_array())
        for (const auto& e : *it) {
            auto b = pixelart::decodeEntry(e);  // a bad entry becomes an empty (dropped) slot, so indices still line up below
            p.slots.push_back(b ? std::move(*b) : pixelart::Bitmap(0, 0));
        }
    if (auto it = j.find("ActiveSlot"); it != j.end() && it->is_number_integer()) p.activeSlot = it->get<int>();
    return sanitized(std::move(p));
}

bool slotsFull(const Profile& p) { return static_cast<int>(p.slots.size()) >= kMaxSlots; }

int addSlot(Profile& p, const pixelart::Bitmap& b) {
    if (slotsFull(p) || b.w != kAvatarSide || b.h != kAvatarSide) return -1;
    p.slots.push_back(b);
    return static_cast<int>(p.slots.size()) - 1;
}

bool setSlot(Profile& p, int i, const pixelart::Bitmap& b) {
    if (i < 0 || i >= static_cast<int>(p.slots.size()) || b.w != kAvatarSide || b.h != kAvatarSide) return false;
    p.slots[static_cast<size_t>(i)] = b;
    if (i == p.activeSlot) p.avatar = b;
    return true;
}

int duplicateSlot(Profile& p, int i) {
    if (i < 0 || i >= static_cast<int>(p.slots.size())) return -1;
    return addSlot(p, p.slots[static_cast<size_t>(i)]);
}

bool deleteSlot(Profile& p, int i) {
    if (i < 0 || i >= static_cast<int>(p.slots.size())) return false;
    p.slots.erase(p.slots.begin() + i);
    if (p.activeSlot == i) p.activeSlot = -1;  // the picture stays as the avatar, it is just no longer a slot
    else if (p.activeSlot > i) --p.activeSlot;
    return true;
}

bool useSlot(Profile& p, int i) {
    if (i < 0 || i >= static_cast<int>(p.slots.size())) return false;
    p.avatar = p.slots[static_cast<size_t>(i)];
    p.activeSlot = i;
    return true;
}

namespace {
Profile& storage() {
    static Profile p;
    return p;
}
}  // namespace

const Profile& current() { return storage(); }

void setCurrent(const Profile& p) { storage() = sanitized(p); }

}  // namespace mvr::profile
