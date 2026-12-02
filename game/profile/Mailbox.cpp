#include "game/profile/Mailbox.h"

namespace mvr::mail {

namespace {
State& storage() {
    static State s;
    return s;
}
bool& dirty() {
    static bool d = false;
    return d;
}
}  // namespace

std::vector<Mail> build(const std::vector<changelog::Entry>& entries, const std::string& playerName) {
    std::vector<Mail> out;
    Mail welcome;
    welcome.id = "welcome";
    welcome.from = "Multiverse Revival";
    welcome.subject = "Welcome to Multiverse Revival!";
    welcome.date = entries.empty() ? std::string() : entries.back().date;  // the first version's date
    welcome.body = {"Hi " + (playerName.empty() ? std::string("player") : playerName) + ",",
                    "",
                    "This is your inbox. When the online service is available, replies, likes and stage news will land here.",
                    "",
                    "Until then it keeps the game's own news: what changed in every version, newest first.",
                    "",
                    "Have fun, and make something great!"};
    for (const changelog::Entry& e : entries) {
        Mail m;
        m.id = "v:" + e.version;
        m.from = "Multiverse Revival";
        m.subject = "What's new in " + e.version + (e.title.empty() ? std::string() : ": " + e.title);
        m.date = e.date;
        for (const std::string& c : e.changes) m.body.push_back("- " + c);
        out.push_back(std::move(m));
    }
    out.push_back(std::move(welcome));  // the welcome mail is the oldest: last in newest-first order
    return out;
}

const State& state() { return storage(); }
void setState(State s) { storage() = std::move(s); }
bool isRead(const std::string& id) { return storage().read.count(id) > 0; }
bool isDeleted(const std::string& id) { return storage().deleted.count(id) > 0; }

void markRead(const std::string& id) {
    if (storage().read.insert(id).second) dirty() = true;
}
void markUnread(const std::string& id) {
    if (storage().read.erase(id) > 0) dirty() = true;
}
void markAllRead(const std::vector<Mail>& all) {
    for (const Mail& m : all) markRead(m.id);
}
void remove(const std::string& id) {
    if (storage().deleted.insert(id).second) dirty() = true;
}
void restoreAll() {
    if (!storage().deleted.empty()) {
        storage().deleted.clear();
        dirty() = true;
    }
}

std::vector<Mail> visible(const std::vector<Mail>& all) {
    std::vector<Mail> out;
    for (const Mail& m : all)
        if (!isDeleted(m.id)) out.push_back(m);
    return out;
}

int unread(const std::vector<Mail>& all) {
    int n = 0;
    for (const Mail& m : all)
        if (!isDeleted(m.id) && !isRead(m.id)) ++n;
    return n;
}

bool takeDirty() {
    const bool d = dirty();
    dirty() = false;
    return d;
}

nlohmann::json toJson(const State& s) {
    nlohmann::json j = nlohmann::json::object();
    j["Read"] = nlohmann::json::array();
    j["Deleted"] = nlohmann::json::array();
    for (const std::string& id : s.read) j["Read"].push_back(id);
    for (const std::string& id : s.deleted) j["Deleted"].push_back(id);
    return j;
}

State fromJson(const nlohmann::json& j) {
    State s;
    if (!j.is_object()) return s;
    auto fill = [&](const char* key, std::set<std::string>& into) {
        auto it = j.find(key);
        if (it == j.end() || !it->is_array()) return;
        for (const auto& v : *it)
            if (v.is_string()) into.insert(v.get<std::string>());
    };
    fill("Read", s.read);
    fill("Deleted", s.deleted);
    return s;
}

}  // namespace mvr::mail
