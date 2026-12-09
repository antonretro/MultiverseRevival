#pragma once
// The kit text prompt (ours, docs/modals.md): one small window for every "type a value" question in the editor
// (Save as, level code, property and stage-setting fields, F2 text, BGM name, song import path, clear-condition
// numbers ...). Kit window over the editor, a header with the question, a text field with a caret, and real Cancel / OK
// pill buttons (OK is the area-coloured primary). The keys show only as small badges on those buttons (Anthony's "no
// key-only features" rule): Enter / pad A on OK, Esc / pad B on Cancel. Layout is shared by drawing and clicks.
#include <string>
#include <string_view>
#include "engine/ui/Kit.h"

struct SDL_Renderer;

namespace mvr::textprompt {

struct Layout {
    kit::FRect win, head, field, cancel, ok;
};
// Centred in a canvas cw x ch (kit units: the editor's UI units).
Layout layout(float cw, float ch);

enum class Hit { None, Field, Cancel, Ok, Outside };
Hit hit(const Layout& l, float x, float y);

struct View {
    std::string label;   // the question ("Save as (name)")
    std::string text;    // what is typed so far
    float mouseX = -1, mouseY = -1;
    Hit down = Hit::None;  // where the left button / finger went down (Ok / Cancel: that pill squashes while the pointer is on it)
};
// Draws inside an open kit canvas (kit::beginScaled). The OK / Cancel badges follow the device in use (Prompt::label).
void draw(SDL_Renderer* r, const Layout& l, const View& v);

// The badge words on the two buttons ("Enter" / "Esc", or the pad's A / B), for tests.
std::string okBadge();
std::string cancelBadge();

}  // namespace mvr::textprompt
