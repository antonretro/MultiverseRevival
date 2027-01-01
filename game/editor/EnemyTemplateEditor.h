#pragma once
// Custom Enemy template editor for the Manage dialog (ours; the original has "Manage CustomEnemy Template v0.1" with the sections
// Base, Appearance, Attack, Interaction, Transformation [C, MarioMapEditor.exe strings]; its layout is not decompiled, so this
// screen's layout is ours). The key names and option lists are the original's (docs/object_index.md "C1"), see
// game/objects/CustomEnemy.h. Our extra keys use the MVR_ prefix (MVR_Gravity, MVR_Sound*): the original ignores them.
//
// Layout: field list on the left (grouped by section), a live preview on the right (a small room with a floor, two walls and a
// Mario marker, running a CustomEnemy built from the template being edited). Pure helpers (namespace enemytpl) do the data work
// so tests can drive them without a window. Keys and mouse: see EnemyTemplateEditor::draw's footer.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <SDL.h>
#include <nlohmann/json.hpp>
#include "engine/ui/UiKit.h"
#include "game/objects/CustomEnemy.h"
#include "game/objects/PixelArt.h"

namespace mvr {

namespace enemytpl {

// Mix and match: `section` (Base / Appearance / Attack / Interaction) of `to` becomes that of `from`. The ID stays.
void copySection(nlohmann::json& to, const nlohmann::json& from, const std::string& section);

// "My library" (ours): one enemy as a file of its own: {"Maker", "Templates": [it, then the ones it names], "Texture": [its art]}.
// A null entry when the level has no such template. `maker` is used only when the template does not name its own.
nlohmann::json libraryEntry(const nlohmann::json& level, const std::string& id, const std::string& maker);
// Copies an entry into a level (the level stays self-contained) and returns the template's ID there. The same enemy again
// is not copied twice; another enemy or picture with the same ID gets a new one ("Spiker 2").
std::string importLibraryEntry(nlohmann::json& level, const nlohmann::json& entry);

enum class Kind { Int, Float, Bool, Enum, Text, Pictures, Sound, TemplateRef };

struct FieldDef {
    std::string key, label, section;
    Kind kind = Kind::Int;
    std::vector<std::string> options;  // Enum: labels for 0..n-1
    double step = 1, min = 0, max = 1;
    nlohmann::json def;                // what the game uses while the key is missing (shown, and the start of a step)
};

// Every row of the editor in order (sections: Base, Appearance, Attack, Interaction, Transformation, Sounds (ours)).
const std::vector<FieldDef>& fieldDefs();
const FieldDef* findField(const std::string& key);
// Sound effect names offered for MVR_Sound* (the demo's Resources/Sound files; playSE takes them without extension).
const std::vector<std::string>& soundNames();
// The sound a MVR_Sound* key falls back to when empty (the same names CustomEnemy.cpp uses; Shoot varies with the weapon [guess]).
std::string defaultSound(const std::string& key);

// The template's value for a field, or the default.
nlohmann::json valueOf(const FieldDef& f, const nlohmann::json& tpl);
std::string valueText(const FieldDef& f, const nlohmann::json& tpl);
// Left / right on a field: writes the key (ints for enums, bool, float). false when nothing could change.
bool stepValue(const FieldDef& f, nlohmann::json& tpl, int dir, bool big, const nlohmann::json& level);
// Typed entry (Enter on a number, the ID or a picture list). false when it is rejected (not a number, empty ID).
bool setTyped(const FieldDef& f, nlohmann::json& tpl, const std::string& text);
// Puts a value in (null erases the key: back to the default). Other keys stay as they are.
void setTemplateField(nlohmann::json& tpl, const std::string& key, const nlohmann::json& value);
void unsetField(nlohmann::json& tpl, const std::string& key);
// The picture after the last one in a comma list (wraps): "Art1" -> "Art1,Art2". Empty list starts with the first picture.
std::string appendNextPicture(const nlohmann::json& level, const std::string& list);

std::vector<std::string> templateIds(const nlohmann::json& level);
std::vector<std::string> textureIds(const nlohmann::json& level);
// "Enemy1", "Enemy2", ... the first ID no template uses.
std::string freeTemplateId(const nlohmann::json& level);
// A fresh template (not yet in the level): ID = freeTemplateId, BehaviorPreset 0, Behavior 2 Walk, OnStomp 3 Squashed, and the
// level's first picture as PixelArtID when it has any.
nlohmann::json makeNewTemplate(const nlohmann::json& level);
// makeNewTemplate + append to level["CustomEnemyTemplate"]; returns its index.
int newTemplate(nlohmann::json& level);
// Renames the template `from` to `to` and every reference: a TemplateID (any object, any stage) and a TransformID (any
// template or object). Returns the number of references changed, or -1 when refused (no such template, `to` empty or already
// the ID of another template).
int renameTemplate(nlohmann::json& level, const std::string& from, const std::string& to);
// "Save this CustomEnemy as template" (the original has it): copies the object's template keys into a new template and sets the
// object's TemplateID to it. Returns the template's index.
int saveObjectAsTemplate(nlohmann::json& level, nlohmann::json& obj);

// "Edit custom enemy" on a placed one. Many levels write the settings on each object and give no TemplateID.
// The enemy keys the object carries itself (they win over its template's, as in play).
nlohmann::json fieldsOf(const nlohmann::json& obj);
// Its template: the one its TemplateID names, else one holding exactly these keys' values. -1 when there is none.
int templateFor(const nlohmann::json& level, const nlohmann::json& obj);
// After an edit, writes the changed keys to every placed copy of that enemy: the objects naming `templateId` (their own
// keys only), and the ones without a TemplateID whose keys equal `objFields`. `assignId` names a template to give those.
// Returns how many placed objects are copies of it.
int updatePlacedCopies(nlohmann::json& level, const std::string& templateId, const nlohmann::json& objFields,
                       const nlohmann::json& before, const nlohmann::json& after, const std::string& assignId);

}  // namespace enemytpl

class EnemyTemplateEditor {
public:
    enum class Result { None, Save, Cancel, DrawPicture };

    EnemyTemplateEditor() = default;
    ~EnemyTemplateEditor() { close(); }
    EnemyTemplateEditor(const EnemyTemplateEditor&) = delete;
    EnemyTemplateEditor& operator=(const EnemyTemplateEditor&) = delete;

    // index: the template's place in level["CustomEnemyTemplate"], or -1 for a new one (made, but only added on Save).
    void open(SDL_Renderer* r, const nlohmann::json& level, int index);
    // Replaces the working copy (a placed enemy's own settings over its template's); call after open.
    void load(const nlohmann::json& tpl);
    // Enemies from "My library" join the level's own as donors (call after open).
    void addDonors(const std::vector<std::pair<std::string, nlohmann::json>>& more);
    void close();
    // SDL_RENDER_DEVICE_RESET: the preview pictures are freed; textureFor makes them again from the images.
    void forgetTextures() {
        for (SDL_Texture*& t : textures_) {
            if (t) SDL_DestroyTexture(t);
            t = nullptr;
        }
    }
    bool isOpen() const { return open_; }

    // Mouse in the 416x240 menu area. `level` is read for the picture and template lists.
    Result handleEvent(const SDL_Event& e, const nlohmann::json& level);
    void tick();  // 60 Hz: the preview
    void draw(SDL_Renderer* r, const UiSkin& skin);

    const nlohmann::json& working() const { return tpl_; }
    int index() const { return index_; }
    const std::string& originalId() const { return originalId_; }
    bool editingText() const { return editing_; }
    // A typed value from the app's on-screen keyboard (pad): the row's label, its text, and the answer.
    std::string editLabel() const;
    const std::string& editBuffer() const { return editBuf_; }
    void finishTyped(const std::string& text, bool ok, const nlohmann::json& level) { editBuf_ = text; finishEdit(ok, level); }

    // "Draw picture": which picture the pixel art editor should open (its index in the Texture list, -1 = a new one) for the
    // focused picture row. After the pixel art editor saved it comes back here: a new picture is appended to that row's list.
    int pictureIndexToEdit(const nlohmann::json& level) const;
    void pictureSaved(const nlohmann::json& level, const std::string& id, bool wasNew);

    // For tests: focus a row by key, preview state.
    void focusKey(const std::string& key);
    const CustomEnemy* enemy() const { return enemy_.get(); }
    const std::string& status() const { return status_; }
    void press(int button);  // 0 stomp, 1 fire, 2 ice, 3 shell, 4 reset
    float marioX() const { return marioX_; }

    static constexpr int kRoomW = 160, kRoomH = 96;  // the preview room in UI pixels; floor row 5, walls at columns 0 and 9 (16 px tiles)

private:
    struct Row { bool header = false; int field = -1; std::string text; };
    struct Shot { float x, y, vx; int life; float vy = 0; bool bounce = false; };
    struct Btn { UiRect rc; std::string label; int id; };

    void buildRows();
    std::vector<std::pair<std::string, nlohmann::json>> donors_;  // other enemies a section can be copied from (name, template)
    size_t donor_ = 0;                                            // the next one a click on a section title takes
    void ensureVisible();
    void restart();
    void changed();  // a field changed: the preview starts again
    void loadPictures(const nlohmann::json& textures);
    SDL_Texture* textureFor(const std::string& id);
    std::vector<Btn> buttons() const;
    UiRect roomRect() const;
    void moveMario(int mx, int my);
    void startEdit(const enemytpl::FieldDef& f);
    void finishEdit(bool commit, const nlohmann::json& level);
    void playFocusedSound();
    Result doButton(int id);
    bool fieldIsPicture() const;

    bool open_ = false;
    SDL_Renderer* r_ = nullptr;
    nlohmann::json tpl_;                    // the working copy (all keys, unknown ones too)
    nlohmann::json others_ = nlohmann::json::array();  // the level's templates when it was opened (preview transforms)
    int index_ = -1;
    std::string originalId_;
    std::vector<Row> rows_;
    int focus_ = 0;                         // index into enemytpl::fieldDefs()
    int scroll_ = 0;                        // first visible row
    bool editing_ = false;
    std::string editBuf_;
    std::string status_;
    float px_ = -1, py_ = -1;               // the pointer (UI units), for the rows' hover-lit buttons (#40)

    // preview
    std::vector<PixelArtImage> images_;
    std::vector<SDL_Texture*> textures_;
    std::unique_ptr<CustomEnemy> enemy_;
    std::vector<Shot> shots_;
    float marioX_ = 130.0f, marioY_ = 80.0f;
    bool draggingMario_ = false;
    bool soundOn_ = false;
    int hurtFlash_ = 0, resetIn_ = -1, ticks_ = 0;
    std::string pictureKey_;                // the row "Draw picture" was started from
};

}  // namespace mvr
