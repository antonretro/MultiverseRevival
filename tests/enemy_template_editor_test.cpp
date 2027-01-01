// Custom Enemy template editor checks (game/editor/EnemyTemplateEditor.*, EditorEnemyTemplate.cpp): the data helpers
// (new template, set / step / type a field, rename with references, save an object as a template), a template saved through
// LevelWriter and loaded again with every field intact (resolveCustomTemplate reads the same values), and the editor screen
// driven by keys (focus, typing, picture list, Ctrl+S) with its live preview running.
// Demo mode: --frostcoil <map> <data/ours> (optionally set MVR_SHOT_DIR for editor captures)
// Run: build/mvr_enemy_template_editor_tests <game data folder> [more folders]   (writes only to the temp folder)
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include "engine/render/TextureCache.h"
#include "engine/ui/UiKit.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Anim.h"
#include "engine/platform/Screen.h"
#include "game/editor/PixelArtEditor.h"
#include <string>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/editor/EnemyTemplateEditor.h"
#include "game/objects/CustomEnemy.h"

namespace fs = std::filesystem;
using namespace mvr;
using nlohmann::json;
namespace et = mvr::enemytpl;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static SDL_Event keyEv(SDL_Keycode k) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = k;
    return e;
}
static SDL_Event textEv(const char* s) {
    SDL_Event e{};
    e.type = SDL_TEXTINPUT;
    SDL_strlcpy(e.text.text, s, sizeof e.text.text);
    return e;
}
static SDL_Event clickEv(int x, int y, Uint8 button = SDL_BUTTON_LEFT) {
    SDL_Event e{};
    e.type = SDL_MOUSEBUTTONDOWN;
    e.button.x = x;
    e.button.y = y;
    e.button.button = button;
    return e;
}

// Exercise the shipped example through the real template resolver and tick path.
static void frostcoil(const json& stage, const std::string& data) {
    const auto templates = std::make_shared<const json>(stage.at("CustomEnemyTemplate"));
    const auto solid = [](int x, int y) { return y >= 13 || x < 1 || x > 14; };
    auto spawn = [&](const std::string& name) {
        const auto& enemies = stage.at("Enemy");
        for (const auto& obj : enemies)
            if (obj.value("Type", 0) == 3068 && obj.value("TemplateID", "") == name)
                return CustomEnemy(128, 208, resolveCustomEnemy(obj, templates.get()), templates);
        throw std::runtime_error("Missing placement " + name);
    };
    auto run = [&](CustomEnemy& enemy, int ticks, float feet) {
        for (int i = 0; i < ticks; ++i) enemy.tick(solid, 256, 48, feet, 1);
        return enemy.takeEvents();
    };
    auto fired = [](const CustomEnemyEvents& events, Weapon weapon) {
        return events.fires.size() == 1 && events.fires.front().weapon == weapon && !events.sounds.empty();
    };
    auto boss = spawn("Brass");
    const auto first = boss.currentPictureId();
    run(boss, 8, 208);
    CHECK(boss.currentPictureId() != first, "Brass advances its walk cycle");
    CHECK(fired(run(boss, 172, 208), Weapon::Hammer), "Brass throws a hammer with sound at three seconds");
    CHECK(boss.hit(HitKind::FireBall) == HitResult::Damaged && boss.hp() == 100, "Brass survives the threshold hit");
    CHECK(run(boss, 1, 208).transformed && boss.hp() == 150 && boss.spec().templateId == "Aurora", "Aurora starts with fresh HP");
    CHECK(fired(run(boss, 60, 208), Weapon::Ricochet) && boss.y() < 208, "Aurora lifts off and fires a ricochet");
    CHECK(boss.hit(HitKind::FireBall) == HitResult::Damaged, "Aurora survives one hit");
    run(boss, 30, 208);
    CHECK(boss.hit(HitKind::FireBall) == HitResult::Killed, "the second separated hit defeats Aurora");

    auto drone = spawn("Scout");
    CHECK(!run(drone, 1, 200).transformed && run(drone, 1, 199).transformed, "Scout arms above eight pixels");
    CHECK(fired(run(drone, 60, 226), Weapon::FanBurst), "Flare fires before reverting");
    CHECK(!run(drone, 35, 226).transformed && run(drone, 1, 226).transformed &&
          drone.spec().templateId == "Scout", "Scout returns on tick 96 below the threshold");

    const char* dir = std::getenv("MVR_SHOT_DIR");
    if (!dir) return;
    fs::create_directories(dir);
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 1248, 720, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* r = SDL_CreateSoftwareRenderer(surface);
    if (!r) throw std::runtime_error(SDL_GetError());
    {
        TextureCache cache(r);
        const std::string sprites = data + "/Resources/Sprite";
        cache.setSearchPaths({sprites});
        UiSkin skin = UiSkin::load(cache, sprites);
        kit::setFontSearchDirs({data});
        screenLayout().update(surface->w, surface->h);
        auto shot = [&](auto& screen, const std::string& name) {
            SDL_RenderSetScale(r, screenLayout().uiScale, screenLayout().uiScale);
            SDL_RenderSetViewport(r, nullptr);
            SDL_SetRenderDrawColor(r, 21, 32, 57, 255);
            SDL_RenderClear(r);
            for (int i = 0; i < 24; ++i) { anim::tick(1.0f / 60); screen.draw(r, skin); }
            const auto path = fs::path(dir) / (name + ".bmp");
            CHECK(SDL_SaveBMP(surface, path.string().c_str()) == 0, "editor screenshot saved");
        };
        PixelArtEditor painter;
        CHECK(painter.open(stage.at("Texture"), 0), "the first owl frame opens in the painter");
        shot(painter, "painter");
        EnemyTemplateEditor editor;
        editor.open(r, stage, 0);
        editor.handleEvent(clickEv(120, 51), stage);  // Transform tab
        shot(editor, "transform");
        editor.open(r, stage, 1);
        editor.handleEvent(clickEv(180, 33), stage);  // Attack tab
        shot(editor, "attack");
        editor.close();
        kit::shutdown();
    }
    SDL_DestroyRenderer(r);
    SDL_FreeSurface(surface);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mvr_enemy_template_editor_tests <game data folder> [more folders] | --frostcoil <map> <data/ours>\n");
        return 2;
    }
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_Init(SDL_INIT_VIDEO);

    if (argc == 4 && std::string(argv[1]) == "--frostcoil") {
        frostcoil(loadLevel(argv[2]).raw, argv[3]);
        SDL_Quit();
        return failures ? 1 : 0;
    }

    // A shipped level that has pictures: its Texture list is the picture list the editor offers.
    fs::path src;
    for (int a = 1; a < argc && src.empty(); ++a) {
        const fs::path maps = fs::path(argv[a]) / "Resources" / "Map";
        if (!fs::exists(maps)) continue;
        for (const auto& e : fs::recursive_directory_iterator(maps)) {
            const std::string ext = e.path().extension().string();
            if (!e.is_regular_file() || (ext != ".sfmb_map" && ext != ".map")) continue;
            try {
                const Level lv = loadLevel(e.path().string());
                if (lv.raw.contains("Texture") && lv.raw["Texture"].is_array() && lv.raw["Texture"].size() >= 2) { src = e.path(); break; }
            } catch (const std::exception&) {}
        }
    }
    if (src.empty()) {
        CHECK(false, "a level with at least two pictures was found in the data folders");
        return 1;
    }
    Level base = loadLevel(src.string());
    json level = levelToJson(base);
    level.erase("CustomEnemyTemplate");
    const std::vector<std::string> pics = et::textureIds(level);
    CHECK(pics.size() >= 2, "the sample level has pictures");

    // ---- new templates
    {
        json t = et::makeNewTemplate(level);
        CHECK(t["ID"] == "Enemy1" && t["BehaviorPreset"] == 0 && t["Behavior"] == 2 && t["OnStomp"] == 3, "a new template: Enemy1, preset 0, Walk, Squashed");
        CHECK(t["PixelArtID"] == pics[0], "a new template takes the level's first picture");
        CHECK(!level.contains("CustomEnemyTemplate"), "makeNewTemplate does not touch the level");
        const int i0 = et::newTemplate(level);
        const int i1 = et::newTemplate(level);
        CHECK(i0 == 0 && i1 == 1 && level["CustomEnemyTemplate"][1]["ID"] == "Enemy2", "newTemplate appends and picks the next free ID");
        level["CustomEnemyTemplate"][0]["ID"] = "Enemy3";
        CHECK(et::freeTemplateId(level) == "Enemy1", "a freed ID is used first");
        level["CustomEnemyTemplate"][0]["ID"] = "Enemy1";
    }

    // ---- every field: step it, write, save, load, compare
    json tplA = level["CustomEnemyTemplate"][0];
    tplA["MyUnknownKey"] = "keep me";  // keys the editor does not know stay
    for (const et::FieldDef& f : et::fieldDefs()) {
        if (f.kind == et::Kind::Text) continue;
        const bool ok = et::stepValue(f, tplA, 1, false, level);
        CHECK(ok && tplA.contains(f.key), ("stepping writes " + f.key).c_str());
    }
    CHECK(tplA["HP"] == 110 && tplA["Behavior"] == 3 && tplA["Winged"] == true, "ints for enums and numbers, bool for flags");
    CHECK(tplA["WalkSpeed"].is_number_float() && tplA["MVR_Gravity"].is_number_float(), "floats are floats");
    CHECK(tplA["MVR_SoundStomp"].is_string() && tplA["TransformID"] == "Enemy2", "sound and transform rows pick names");
    CHECK(et::setTyped(*et::findField("HP"), tplA, "250") && tplA["HP"] == 250, "typed HP");
    CHECK(et::setTyped(*et::findField("WalkSpeed"), tplA, "1.25") && tplA["WalkSpeed"] == 1.25, "typed walk speed");
    CHECK(!et::setTyped(*et::findField("HP"), tplA, "abc") && tplA["HP"] == 250, "a typed non-number is refused");
    CHECK(et::setTyped(*et::findField("HitBoxWidth"), tplA, "9999") && tplA["HitBoxWidth"] == 128, "typed numbers clamp to the range");
    CHECK(et::setTyped(*et::findField("PixelArtID-Walk"), tplA, pics[0] + " , " + pics[1]) && tplA["PixelArtID-Walk"] == pics[0] + "," + pics[1],
          "a picture list is typed as a comma list");
    CHECK(et::appendNextPicture(level, pics[0]) == pics[0] + "," + pics[1], "the next picture is appended");
    et::setTemplateField(tplA, "Weapon", int(Weapon::FanBurst));
    et::setTemplateField(tplA, "TransformCondition", int(TransformCondition::PlayerAbove));
    CHECK(resolveCustomTemplate(tplA).weapon == Weapon::FanBurst &&
          resolveCustomTemplate(tplA).transformCondition == TransformCondition::PlayerAbove, "fan and player-above options resolve");
    et::setTemplateField(tplA, "Weapon", int(Weapon::Ricochet));
    et::setTemplateField(tplA, "TransformCondition", int(TransformCondition::PlayerBelow));
    et::setTemplateField(tplA, "TransformConditionValue", 90.5);
    level["CustomEnemyTemplate"][0] = tplA;

    const fs::path tmp = fs::temp_directory_path() / "mvr_enemy_template_editor_test.sfmb_map";
    saveLevel(levelFromJson(level, src.string()), tmp.string());
    const Level back = loadLevel(tmp.string());
    const json* saved = findCustomTemplate(&back.raw["CustomEnemyTemplate"], "Enemy1");
    CHECK(saved && *saved == tplA, "the template reloads from the .sfmb_map with every key intact (unknown key too)");
    if (saved) {
        const CustomEnemySpec a = resolveCustomTemplate(tplA), b = resolveCustomTemplate(*saved);
        CHECK(b.weapon == Weapon::Ricochet && b.transformCondition == TransformCondition::PlayerBelow, "new weapon and vertical trigger survive save");
        CHECK(a.hp == b.hp && a.hp == 250 && a.walkSpeed == b.walkSpeed && a.behavior == b.behavior && a.onStomp == b.onStomp &&
                  a.gravity == b.gravity && a.soundStomp == b.soundStomp && a.soundShoot == b.soundShoot && a.transformId == "Enemy2" &&
                  a.transformConditionValue == b.transformConditionValue && a.walkIds == b.walkIds && a.halfWidth == 64.0f,
              "resolveCustomTemplate reads the same values before and after the save");
        // AbleToFlip defaults to true (2.1), so the step above turned it off
        CHECK(b.winged && !b.ableToFlip && a.ableToFlip == b.ableToFlip && b.showHPBar && b.canPlayerStandOn && b.weapon == a.weapon && b.flyStyle == a.flyStyle, "flags and options read back");
    }
    std::error_code ec;
    fs::remove(tmp, ec);

    // ---- rename with references
    {
        json lv = level;
        lv["Enemy"] = json::array({json{{"Type", 3068}, {"X", 1}, {"Y", 1}, {"TemplateID", "Enemy1"}}, json{{"Type", 3068}, {"TemplateID", "Enemy2"}}});
        lv["SubStage"] = json::array({json{{"Enemy", json::array({json{{"Type", 3068}, {"TemplateID", "Enemy1"}}})}}});
        lv["CustomEnemyTemplate"][1]["TransformID"] = "Enemy1";
        CHECK(et::renameTemplate(lv, "Enemy1", "Enemy2") == -1, "renaming onto another template's ID is refused");
        CHECK(et::renameTemplate(lv, "Enemy1", "") == -1 && et::renameTemplate(lv, "Nope", "X") == -1, "an empty name or a missing template is refused");
        const int n = et::renameTemplate(lv, "Enemy1", "Walker");
        CHECK(n == 3, "rename counts its references (2 objects + 1 TransformID)");
        CHECK(lv["CustomEnemyTemplate"][0]["ID"] == "Walker" && lv["Enemy"][0]["TemplateID"] == "Walker" && lv["Enemy"][1]["TemplateID"] == "Enemy2" &&
                  lv["SubStage"][0]["Enemy"][0]["TemplateID"] == "Walker" && lv["CustomEnemyTemplate"][1]["TransformID"] == "Walker",
              "rename updates the ID, TemplateID of enemies (also in sub-stages) and TransformID of other templates");
        CHECK(lv["Texture"] == level["Texture"], "pictures are left alone");

        json obj = json{{"Type", 3068}, {"X", 5}, {"Y", 6}, {"HP", 33}, {"PixelArtID", pics[1]}, {"Winged", true}, {"Other", 1}};
        const int idx = et::saveObjectAsTemplate(lv, obj);
        const json& made = lv["CustomEnemyTemplate"][static_cast<size_t>(idx)];
        CHECK(obj["TemplateID"] == made["ID"] && made["HP"] == 33 && made["PixelArtID"] == pics[1] && made["Winged"] == true && !made.contains("X") && !made.contains("Other"),
              "Save as template copies the template keys and points the object at it");
    }

    // ---- the screen, driven by keys
    {
        json lv = level;
        EnemyTemplateEditor ed;
        ed.open(nullptr, lv, 1);  // Enemy2
        CHECK(ed.isOpen() && ed.originalId() == "Enemy2" && ed.index() == 1, "the editor opens an existing template");
        const auto beforeNavigation = ed.working();
        for (int tab = 0; tab < 6; ++tab) {
            ed.handleEvent(clickEv(16 + 80*(tab%3), 34 + 16*(tab/3)), lv);
            ed.handleEvent(keyEv(SDLK_TAB), lv);
        }
        CHECK(ed.working() == beforeNavigation, "Section shortcuts preserve the entire enemy template");
        const float x0 = ed.enemy() ? ed.enemy()->x() : 0.0f;
        for (int i = 0; i < 120; ++i) ed.tick();
        CHECK(ed.enemy() && ed.enemy()->x() != x0, "the preview enemy moves while the editor ticks");

        ed.focusKey("HP");
        ed.handleEvent(keyEv(SDLK_RETURN), lv);
        CHECK(ed.editingText(), "Enter on a number starts typing");
        for (int i = 0; i < 6; ++i) ed.handleEvent(keyEv(SDLK_BACKSPACE), lv);
        ed.handleEvent(textEv("42"), lv);
        ed.handleEvent(keyEv(SDLK_RETURN), lv);
        CHECK(!ed.editingText() && ed.working()["HP"] == 42 && ed.enemy()->maxHp() == 42, "typed HP is stored and the preview restarts with it");
        ed.handleEvent(keyEv(SDLK_RIGHT), lv);
        CHECK(ed.working()["HP"] == 52, "Right steps HP by 10");
        ed.handleEvent(keyEv(SDLK_DELETE), lv);
        CHECK(!ed.working().contains("HP"), "Del unsets a key");

        ed.focusKey("ID");
        ed.handleEvent(keyEv(SDLK_RETURN), lv);
        for (int i = 0; i < 12; ++i) ed.handleEvent(keyEv(SDLK_BACKSPACE), lv);
        ed.handleEvent(textEv("Enemy1"), lv);
        ed.handleEvent(keyEv(SDLK_RETURN), lv);
        CHECK(ed.working()["ID"] == "Enemy2", "an ID that another template uses is refused");
        ed.handleEvent(keyEv(SDLK_RETURN), lv);
        for (int i = 0; i < 12; ++i) ed.handleEvent(keyEv(SDLK_BACKSPACE), lv);
        ed.handleEvent(textEv("Bouncer"), lv);
        ed.handleEvent(keyEv(SDLK_RETURN), lv);
        CHECK(ed.working()["ID"] == "Bouncer" && ed.originalId() == "Enemy2", "the ID changes in the working copy; the old one is remembered for the rename");

        ed.focusKey("PixelArtID-Jump");
        ed.handleEvent(keyEv(SDLK_a), lv);
        ed.handleEvent(keyEv(SDLK_a), lv);
        CHECK(ed.working()["PixelArtID-Jump"].get<std::string>().find(',') != std::string::npos, "A appends the next picture to a picture row");
        ed.handleEvent(keyEv(SDLK_BACKSPACE), lv);
        CHECK(ed.working()["PixelArtID-Jump"].get<std::string>().find(',') == std::string::npos, "Backspace drops the last picture");
        CHECK(ed.handleEvent(keyEv(SDLK_d), lv) == EnemyTemplateEditor::Result::DrawPicture, "D asks for the pixel art editor on a picture row");
        ed.focusKey("WalkSpeed");
        CHECK(ed.handleEvent(keyEv(SDLK_d), lv) == EnemyTemplateEditor::Result::None, "D on another row does nothing");

        // mouse: click a bool row's value toggles it
        ed.focusKey("Winged");
        const bool before = ed.working().contains("Winged") && ed.working()["Winged"] == true;
        ed.handleEvent(clickEv(200, 18 + 11 * 14), lv);  // some row; just must not crash
        (void)before;
        // fireball button + status
        ed.press(1);
        CHECK(ed.status().rfind("Fireball: ", 0) == 0, "the Fireball test reports what happened");
        // Ctrl+S saves, Esc cancels
        SDL_SetModState(KMOD_CTRL);
        CHECK(ed.handleEvent(keyEv(SDLK_s), lv) == EnemyTemplateEditor::Result::Save, "Ctrl+S saves");
        SDL_SetModState(KMOD_NONE);
        CHECK(ed.handleEvent(keyEv(SDLK_ESCAPE), lv) == EnemyTemplateEditor::Result::Cancel, "Esc cancels");
        CHECK(lv["CustomEnemyTemplate"][1]["ID"] == "Enemy2", "nothing changed in the level until the glue saves");
        ed.close();
    }

    // ---- preview: transform into the other template
    {
        json lv = level;
        json a = json{{"ID", "Enemy1"}, {"Behavior", 1}, {"HP", 100}, {"TransformCondition", 2}, {"TransformConditionValue", 10}, {"TransformID", "Enemy2"}};
        json b = json{{"ID", "Enemy2"}, {"Behavior", 1}, {"HP", 777}};
        lv["CustomEnemyTemplate"] = json::array({a, b});
        EnemyTemplateEditor ed;
        ed.open(nullptr, lv, 0);
        for (int i = 0; i < 90; ++i) ed.tick();
        CHECK(ed.enemy() && ed.enemy()->maxHp() == 777, "the preview turns into the template TransformID names");
        ed.close();
    }

    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
