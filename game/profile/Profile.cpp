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
    return p;
}

nlohmann::json toJson(const Profile& p) {
    const Profile s = sanitized(p);
    return {{"Name", s.name}, {"Flag", s.flag}, {"AvatarBg", s.avatarBg}, {"Avatar", pixelart::makeEntry("Avatar", s.avatar)}};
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
    return sanitized(std::move(p));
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
