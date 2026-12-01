// Options > Server: pick or type the level server, test the connection.
// D1b: was the `Server` code of app/main.cpp (tick, frame, event loop).
#include "game/screens/AppContext.h"
#include "game/screens/Screens.h"

namespace mvr::screens {

bool Server::event(SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) return true;
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        const MenuPointer p = menuPointer(e);
        a.serverScreen.pointer(p.mx + mvr::screenLayout().menuX, p.my + mvr::screenLayout().menuY, p.click);
        return true;
    }
    if (a.serverScreen.editing() && (e.type == SDL_TEXTINPUT || e.type == SDL_KEYDOWN || e.type == SDL_KEYUP)) {
        if (e.type == SDL_TEXTINPUT) a.serverScreen.typeText(e.text.text);
        else if (e.type == SDL_KEYDOWN) {
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_BACKSPACE) a.serverScreen.backspace();
            else if (k == SDLK_ESCAPE) a.serverScreen.cancelEdit();
            else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { if (a.serverScreen.submitEdit() == mvr::ServerScreen::Action::Use) a.useServer(a.serverScreen.chosen()); }
            else if (k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) {
                char* clip = SDL_GetClipboardText();
                if (clip) { a.serverScreen.typeText(clip); SDL_free(clip); }
            }
        }
        return true;
    }
    return false;
}

void Server::update(const UiInput& in) {
    if (mvr::ProbeResult probe; a.onlineProbe.poll(probe)) {
        const std::string why = probe.ok ? std::string() : mvr::tlsProblemMessage(probe.detail);
        a.serverScreen.setStatus(probe.ok ? "OK: the server answered in " + std::to_string(probe.ms) + " ms." : why.empty() ? probe.detail : why);
        a.options.setOnlineStatus(probe.ok ? "OK " + std::to_string(probe.ms) + " ms" : probe.status ? "not ready" : "offline", probe.detail);
    }
    const mvr::ServerScreen::Action act = a.serverScreen.update(in);
    if (a.serverScreen.editing() && a.wantsOsk() && !a.osk.active()) {  // "Custom address..." with a pad: the on-screen keyboard
        const std::string& st = a.serverScreen.status();  // after a bad address: why, and its text again
        a.osk.open(st.empty() ? std::string("Server address") : st, a.serverScreen.draft().empty() ? std::string("https://") : a.serverScreen.draft(),
                   200, mvr::OnScreenKeyboard::Kind::Url,
                   [this](const std::string& t) {
                       a.serverScreen.setDraft(t);
                       if (a.serverScreen.submitEdit() == mvr::ServerScreen::Action::Use) a.useServer(a.serverScreen.chosen());
                   },
                   [this] { a.serverScreen.cancelEdit(); });
    }
    switch (act) {
        case mvr::ServerScreen::Action::Use: a.useServer(a.serverScreen.chosen()); break;
        case mvr::ServerScreen::Action::Test:
            if (a.onlineProbe.start(a.onlineCfg.onlineServer)) a.serverScreen.setStatus("Asking " + mvr::serverHost(a.onlineCfg.onlineServer) + " ...");
            break;
        case mvr::ServerScreen::Action::Back: a.screen = ScreenId::Options; break;
        default: break;
    }
}

const MenuScreenBase* Server::menu() {
    return &a.serverScreen;
}

void Server::drawUi(SDL_Renderer* r, [[maybe_unused]] int uw, [[maybe_unused]] int uh) {
    a.serverScreen.draw(r, a.skin);
}

}  // namespace mvr::screens
