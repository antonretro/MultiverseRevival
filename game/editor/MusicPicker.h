#pragma once
// Music picker (ours, 1.0 Beta 4): the editor's window for choosing a stage's or a BGM Area's song from the music
// library (engine/audio/MusicLibrary.h). Songs are grouped by source game with that game's credits; the focused song
// can be previewed and its loop points tuned and saved (the song's .bgm sidecar), a MIDI's SoundFont overridden, and
// new songs imported into Music/Custom. Keys: see MusicPicker::draw's footer.
#include <string>
#include <vector>
#include <SDL.h>
#include "engine/audio/MusicLibrary.h"
#include "engine/ui/UiKit.h"

namespace mvr {

class MusicPicker {
public:
    enum class Result { None, Assign, Cancel, TypeName, ImportPrompt };

    // current: the song id now set ("" = the style's music). area: a BGM Area (offers "Type a BGM name").
    void open(const std::string& current, bool area);
    void close();  // stops the preview
    Result handleEvent(const SDL_Event& e);
    void tick() { ++ticks_; }
    void draw(SDL_Renderer* r, const UiSkin& skin);

    std::string chosen() const;  // song id, "" = the style's music
    // Imports a file (the native dialog, or a path typed in the editor's prompt) and focuses it. false + status on error.
    bool importFile(const std::string& path);
    const std::string& status() const { return status_; }

private:
    struct Row {
        bool header = false;
        std::string text;  // header: game; else title
        int song = -1;     // index into musiclib::songs(); -1 with !header = "Style music"
    };
    void build(const std::string& focusId);
    void move(int delta);
    const SongInfo* focusedSong() const;
    void preview(bool restart);
    void nudgeLoop(bool begin, int ms);
    void saveLoop();
    void resetLoop();
    void cycleSoundFont();
    UiRect listRect() const { return {6, 20, 236, 186}; }

    std::vector<Row> rows_;
    int focus_ = 0, scroll_ = 0;
    bool area_ = false;
    std::string previewPath_;
    LoopPoints edit_;      // loop of the previewed song as edited (ms)
    bool loopDirty_ = false;
    std::string status_;
    int statusTicks_ = 0;
    int ticks_ = 0;
};

}  // namespace mvr
