// The editor's music picker (ours, 1.0 Beta 4): game/editor/MusicPicker.h for the window, engine/audio/MusicLibrary.h for
// the library and the level keys ("MVRMusic", BGM Area "Music/<id>", "MVRMidis").
#include "game/editor/Editor.h"

#include "engine/audio/MusicLibrary.h"
#include "engine/platform/Vfs.h"

namespace mvr {

using nlohmann::json;

std::string Editor::musicFieldText(const Field& f, const json& data) const {
    const auto it = data.find(f.key);
    const std::string v = it != data.end() && it->is_string() ? it->get<std::string>() : std::string();
    if (v.empty()) return f.key == "BGM" ? "(none)" : "Style music";
    std::string id = v;
    if (f.key == "BGM") {
        if (v.rfind(musiclib::kAreaPrefix, 0) != 0) return v;  // a style track ("Name" / "Style:Name")
        id = v.substr(std::string(musiclib::kAreaPrefix).size());
    }
    const SongInfo* s = musiclib::find(id);
    return s ? s->title : id + " (missing)";
}

void Editor::openMusicPicker(const Field& f, json* data, std::function<void(const std::string&)> changed) {
    musicKey_ = f.key;
    musicData_ = data;
    musicChanged_ = std::move(changed);
    std::string cur;
    if (auto it = data->find(f.key); it != data->end() && it->is_string()) cur = it->get<std::string>();
    if (f.key == "BGM") cur = cur.rfind(musiclib::kAreaPrefix, 0) == 0 ? cur.substr(std::string(musiclib::kAreaPrefix).size()) : "";
    musicReturn_ = mode_ == Mode::Music ? musicReturn_ : mode_;
    musicPicker_.open(cur, f.key == "BGM");
    mode_ = Mode::Music;
}

void Editor::commitMusic(const std::string& id) {
    if (!musicData_) return;
    pushUndo();
    json& data = *musicData_;
    if (musicKey_ == "BGM") data["BGM"] = id.empty() ? std::string() : std::string(musiclib::kAreaPrefix) + id;
    else if (id.empty()) data.erase(musicKey_);
    else data[musicKey_] = id;
    // A MIDI travels inside the stage (level file, level code, online upload): it is small. OGG / MP3 stay local.
    if (const SongInfo* s = musiclib::find(id); s && s->midi) {
        std::vector<uint8_t> bytes;
        if (vfs::read(s->path, bytes) && bytes.size() < 512 * 1024)
            viewer_.levelData()["MVRMidis"][id] = musiclib::base64Encode(bytes);
    }
    if (musicChanged_) musicChanged_(musicKey_);
}

void Editor::handleMusicEvent(const SDL_Event& e) {
    auto leave = [this] {
        musicPicker_.close();
        mode_ = musicReturn_;
    };
    switch (musicPicker_.handleEvent(e)) {
        case MusicPicker::Result::Assign: {
            const std::string id = musicPicker_.chosen();
            leave();
            commitMusic(id);
            const SongInfo* s = musiclib::find(id);
            toast(id.empty() ? std::string(musicKey_ == "BGM" ? "Area song cleared" : "Style music")
                             : "Music: " + (s ? s->title : id) + (s && !s->midi ? " (stays on this PC)" : ""));
            break;
        }
        case MusicPicker::Result::Cancel: leave(); break;
        case MusicPicker::Result::TypeName: {  // a style track for a BGM Area, typed like the original's ("Name" / "Style:Name")
            leave();
            json* data = musicData_;
            auto changed = musicChanged_;
            std::string cur;
            if (auto it = data->find("BGM"); it != data->end() && it->is_string()) cur = it->get<std::string>();
            prompt("BGM (Name or Style:Name)", cur, [this, data, changed](const std::string& text) {
                pushUndo();
                (*data)["BGM"] = text;
                if (changed) changed("BGM");
            });
            break;
        }
        case MusicPicker::Result::ImportPrompt: {
            prompt("Song file to import (full path)", "", [this](const std::string& path) {
                musicPicker_.importFile(path);
                mode_ = Mode::Music;
            });
            break;
        }
        case MusicPicker::Result::None: break;
    }
}

}  // namespace mvr
