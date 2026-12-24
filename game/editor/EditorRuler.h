// The editor's text ruler: its buttons are as wide as their labels, so a click has to measure text exactly as the drawing did.
#pragma once

#include <SDL.h>

#include "engine/ui/Kit.h"

namespace mvr {

// While it lives, kit::textW answers as inside Editor::drawUi: the editor's own scale (whatever drew last: a toast, the FPS counter
// and the pad cursor leave theirs) and the small sizes' text floor. Without it a click on one ribbon tab opened the next one.
struct EditorRuler {
    EditorRuler(SDL_Renderer* r, double uiScale, float textFloor) {
        if (r) {
            kit::beginScaled(r, static_cast<float>(uiScale));
            kit::end(r);  // only the measuring is wanted: the renderer's own scale and viewport go back
        }
        kit::setMinTextScale(textFloor);
    }
    ~EditorRuler() { kit::setMinTextScale(0); }
    EditorRuler(const EditorRuler&) = delete;
    EditorRuler& operator=(const EditorRuler&) = delete;
};

}  // namespace mvr
