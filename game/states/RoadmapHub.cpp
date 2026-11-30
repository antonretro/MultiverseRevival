#include "game/states/RoadmapHub.h"
#include "game/states/LevelViewer.h"
#include "engine/ui/UiKit.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include <filesystem>
#include <fstream>
#include <set>

namespace mvr {
RoadmapHub::RoadmapHub(LevelViewer& viewer,std::vector<std::string> dirs):viewer_(viewer),dataDirs_(std::move(dirs)){
    if(char* p=SDL_GetPrefPath("MultiverseRevival","MultiverseRevival")){file_=(std::filesystem::path(p)/"world.json").string();SDL_free(p);}
    try{std::ifstream f(file_);if(f){nlohmann::json j;f>>j;world_=roadmap::WorldMap::load(j);}}catch(const std::exception& e){message_=std::string("World load failed: ")+e.what();}
    std::set<int> seen;
    for(auto& tab:paletteTabs())for(auto& panel:tab.panels)for(auto& button:panel.buttons)for(auto e:button.variants)if(e.type>=3000&&e.type<4000&&seen.insert(e.type).second)enemies_.push_back(e);
    styles_=viewer_.styleNames();
}
RoadmapHub::~RoadmapHub(){shutdown();}
void RoadmapHub::shutdown(){if(preview_)SDL_DestroyTexture(preview_);preview_=nullptr;galleryViewer_.reset();}
void RoadmapHub::open(){active_=true;openAt_=anim::now();hover_=-1;viewer_.releaseInput();cursor_={std::floor(viewer_.playerX()/16)*16,std::floor(viewer_.playerY()/16)*16};}
void RoadmapHub::save(){
    try{if(file_.empty())throw std::runtime_error("No writable settings folder");std::ofstream f(file_+".tmp");f<<world_.json().dump(2);f.close();if(!f)throw std::runtime_error("Cannot write world file");std::filesystem::copy_file(file_+".tmp",file_,std::filesystem::copy_options::overwrite_existing);std::filesystem::remove(file_+".tmp");message_="World saved";}catch(const std::exception& e){message_=e.what();}
}
void RoadmapHub::key(SDL_Keycode k){
    if(k==SDLK_ESCAPE||k==SDLK_F6){active_=false;return;}
    if(k>=SDLK_1&&k<=SDLK_4){tab_=int(k-SDLK_1);message_.clear();return;}
    if(k==SDLK_g){viewer_.enableGhost(!viewer_.ghostEnabled());message_=viewer_.ghostEnabled()?"Ghost race ON: restart for a full run":"Ghost race OFF";return;}
    if(tab_==0){
        const int count=(int)viewer_.levelCount();
        if(k==SDLK_e){edit_=!edit_;connect_=-1;}
        if(k==SDLK_F2){world_.style=(world_.style+1)%3;message_="Style changed; S saves";}
        if(k==SDLK_s)save();
        if(k==SDLK_LEFTBRACKET&&count)level_=(level_+count-1)%count;
        if(k==SDLK_RIGHTBRACKET&&count)level_=(level_+1)%count;
        if(edit_&&k==SDLK_a&&count&&world_.nodes.size()<256){const int old=node_;world_.nodes.push_back({(int)world_.nodes.size()%12*2,(int)world_.nodes.size()/12*2,viewer_.levelPath(level_),false});node_=(int)world_.nodes.size()-1;if(node_>0&&world_.style==0)world_.connect(old,node_);}
        if(world_.nodes.empty())return;
        node_=std::clamp(node_,0,(int)world_.nodes.size()-1);
        if(k==SDLK_TAB){node_=(node_+1)%(int)world_.nodes.size();return;}
        if(edit_){
            auto& n=world_.nodes[node_];
            if(k==SDLK_LEFT)n.x=std::max(0,n.x-1);if(k==SDLK_RIGHT)n.x=std::min(24,n.x+1);
            if(k==SDLK_UP)n.y=std::max(0,n.y-1);if(k==SDLK_DOWN)n.y=std::min(9,n.y+1);
            if(k==SDLK_c){if(connect_<0){connect_=node_;message_="Tab to destination, then C";}else{world_.connect(connect_,node_);connect_=-1;message_="Path connected";}}
            if(k==SDLK_RETURN&&count){n.level=viewer_.levelPath(level_);message_="Level assigned";}
            if(k==SDLK_DELETE){world_.erase(node_);node_=std::max(0,node_-1);connect_=-1;}
        }else{
            if(k==SDLK_LEFT)node_=world_.neighbor(node_,-1,0);if(k==SDLK_RIGHT)node_=world_.neighbor(node_,1,0);
            if(k==SDLK_UP)node_=world_.neighbor(node_,0,-1);if(k==SDLK_DOWN)node_=world_.neighbor(node_,0,1);
            if(k==SDLK_RETURN||k==SDLK_z){
                if(!world_.unlocked(node_)){message_="Clear a connected stage first";return;}
                const auto& path=world_.nodes[node_].level;
                for(size_t i=0;i<viewer_.levelCount();++i)if(viewer_.levelPath(i)==path){launch_=(int)i;runNode_=node_;active_=false;return;}
                message_="Stage missing: reassign it in Edit mode";
            }
        }
    }else if(tab_==1){
        if(k==SDLK_LEFT)cursor_.x=std::max(8.0f,cursor_.x-16);if(k==SDLK_RIGHT)cursor_.x=std::min(float(viewer_.level().widthTiles*16-8),cursor_.x+16);
        if(k==SDLK_UP)cursor_.y=std::max(16.0f,cursor_.y-16);if(k==SDLK_DOWN)cursor_.y=std::min(float(viewer_.level().heightTiles*16-16),cursor_.y+16);
        if(k==SDLK_RETURN){if(draft_.points.size()<256){draft_.points.push_back(cursor_);message_="Point added";}}
        if(k==SDLK_BACKSPACE&&!draft_.points.empty())draft_.points.pop_back();
        if(k==SDLK_l)draft_.loop=!draft_.loop;
        if(k==SDLK_MINUS)draft_.speed=std::max(.1f,draft_.speed-.1f);if(k==SDLK_EQUALS)draft_.speed=std::min(8.0f,draft_.speed+.1f);
        if(k==SDLK_s){
            if(draft_.points.size()<2){message_="Add at least two points";return;}
            auto& j=viewer_.levelData()["MVRTracks"];if(!j.is_array())j=nlohmann::json::array();j.push_back(draft_.json());viewer_.objectsChanged();draft_.points.clear();message_="Track added. Save level in editor to keep it.";
        }
        if(k==SDLK_DELETE){auto& j=viewer_.levelData()["MVRTracks"];if(j.is_array()&&!j.empty()){j.erase(j.size()-1);viewer_.objectsChanged();message_="Last track removed. Save level in editor.";}}
    }else if(tab_==2){
        if(k==SDLK_TAB){galleryKind_=(galleryKind_+1)%2;gallery_=0;previewIndex_=-1;}
        const int count=galleryKind_?(int)styles_.size():(int)enemies_.size();
        if(count){if(k==SDLK_DOWN||k==SDLK_RIGHT)gallery_=(gallery_+1)%count;if(k==SDLK_UP||k==SDLK_LEFT)gallery_=(gallery_+count-1)%count;}
    }else{
        if(k==SDLK_UP||k==SDLK_LEFT)character_=(character_+2)%3;if(k==SDLK_DOWN||k==SDLK_RIGHT)character_=(character_+1)%3;
        if(k==SDLK_RETURN||k==SDLK_z){message_=viewer_.setRoadmapCharacter(character_)?"Character selected":"Required costume art is missing from your data";}
    }
}
bool RoadmapHub::cleared(){
    if(runNode_<0)return false;
    if(runNode_<(int)world_.nodes.size()){world_.nodes[runNode_].cleared=true;node_=runNode_;save();}
    runNode_=-1;active_=true;tab_=0;return true;
}

// ================================================================ the kit screen (D13)

namespace {
using kit::FRect;
using kit::Icon;
constexpr float kSmall = 13.0f / 3, kBody = 14.0f / 3, kTitle = 20.0f / 3, kEdge = 6;
enum HitId { kTab0 = 0, kClose = 10, kGhost, kModePlay, kModeEdit, kStyle, kSave, kPrev, kNext, kKind0, kKind1, kRoute0, kRoute1, kSlower, kFaster,
             kAddPoint, kUndo, kAddTrack, kDelTrack, kPlay, kAddNode, kConnect, kRemove, kAssign, kStagePrev, kStageNext, kPick0 = 40, kNode0 = 100 };

bool held() { return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0; }
kit::Interact bi(bool over, bool disabled = false) { return {over, over && held(), false, disabled}; }
float btnH(const kit::Canvas& cv) { return cv.pixel || cv.w < 300 ? 18.0f : 15.0f; }
float btnW(std::string_view s, bool icon) { return kit::textW(s, kBody, kit::Weight::Bold) + 40.0f / 3 + (icon ? 16.0f / 3 + 8.0f / 3 : 0); }
float chipW(std::string_view s, bool dot) { return (dot ? 8.0f / 3 : 4.0f) + (dot ? 8.0f : 0.0f) + kit::textW(s, kSmall, kit::Weight::Bold) + 4; }
void sectionLabel(SDL_Renderer* r, std::string_view s, float x, float y) { kit::textSpaced(r, s, x, y, 3.6f, kit::look().textDim, 0.1f); }
}  // namespace

void RoadmapHub::pointer(int x, int y, bool click) {
    if (!active_) return;
    const ScreenLayout& sl = screenLayout();
    const float k = static_cast<float>(sl.uiScale) / kit::scaleFor(sl.outH);
    ptrX_ = static_cast<float>(x) * k;
    ptrY_ = static_cast<float>(y) * k;
    hover_ = -1;
    for (const Hit& h : hits_)
        if (h.rc.contains(ptrX_, ptrY_)) hover_ = h.id;
    if (!click) return;
    if (hover_ >= 0) {
        hit(hover_);
        return;
    }
    if (tab_ == 1 && trackMap_.w > 0 && trackMap_.contains(ptrX_, ptrY_)) {  // a click on the stage picture puts the cursor there
        const float wpx = static_cast<float>(std::max(1, viewer_.level().widthTiles * 16)), hpx = static_cast<float>(std::max(1, viewer_.level().heightTiles * 16));
        const float sx = trackOx_ + (ptrX_ - trackMap_.x) / trackScale_, sy = (ptrY_ - trackMap_.y) / trackScale_;
        cursor_.x = std::clamp(std::round(sx / 16) * 16, 8.0f, std::max(8.0f, wpx - 8));
        cursor_.y = std::clamp(std::round(sy / 16) * 16, 16.0f, std::max(16.0f, hpx - 16));
        anim::cue(UiSfx::Move);
    }
}

void RoadmapHub::wheel(int dy) {
    if (!active_ || dy == 0) return;
    if (tab_ == 2) { key(dy > 0 ? SDLK_LEFT : SDLK_RIGHT); anim::cue(UiSfx::Tick); }
    else if (tab_ == 3) { key(dy > 0 ? SDLK_UP : SDLK_DOWN); anim::cue(UiSfx::Tick); }
    else if (tab_ == 0 && edit_) key(dy > 0 ? SDLK_LEFTBRACKET : SDLK_RIGHTBRACKET);
}

// What a press on a hit rectangle does: the same as the key (so the keyboard and the pointer share one path).
void RoadmapHub::hit(int id) {
    anim::cue(UiSfx::Ok);
    if (id >= kNode0) {
        const int n = id - kNode0;
        if (n < 0 || n >= static_cast<int>(world_.nodes.size())) return;
        if (n == node_ && !edit_) key(SDLK_RETURN);  // a second press on the chosen stage plays it
        else node_ = n;
        return;
    }
    if (id >= kPick0 && id < kPick0 + 3) {
        if (character_ == id - kPick0) key(SDLK_RETURN);
        else { character_ = id - kPick0; anim::cue(UiSfx::Move); }
        return;
    }
    switch (id) {
        case kTab0: case kTab0 + 1: case kTab0 + 2: case kTab0 + 3: tab_ = id - kTab0; message_.clear(); break;
        case kClose: key(SDLK_ESCAPE); break;
        case kGhost: key(SDLK_g); break;
        case kModePlay: if (edit_) key(SDLK_e); break;
        case kModeEdit: if (!edit_) key(SDLK_e); break;
        case kStyle: key(SDLK_F2); break;
        case kSave: key(SDLK_s); break;
        case kPlay: key(SDLK_RETURN); break;
        case kAddNode: key(SDLK_a); break;
        case kConnect: key(SDLK_c); break;
        case kRemove: key(SDLK_DELETE); break;
        case kAssign: key(SDLK_RETURN); break;
        case kStagePrev: key(SDLK_LEFTBRACKET); break;
        case kStageNext: key(SDLK_RIGHTBRACKET); break;
        case kPrev: key(SDLK_LEFT); break;
        case kNext: key(SDLK_RIGHT); break;
        case kKind0: if (galleryKind_ != 0) key(SDLK_TAB); break;
        case kKind1: if (galleryKind_ != 1) key(SDLK_TAB); break;
        case kRoute0: if (draft_.loop) key(SDLK_l); break;
        case kRoute1: if (!draft_.loop) key(SDLK_l); break;
        case kSlower: key(SDLK_MINUS); break;
        case kFaster: key(SDLK_EQUALS); break;
        case kAddPoint: key(SDLK_RETURN); break;
        case kUndo: key(SDLK_BACKSPACE); break;
        case kAddTrack: key(SDLK_s); break;
        case kDelTrack: key(SDLK_DELETE); break;
        default: break;
    }
}

void RoadmapHub::draw(SDL_Renderer* r, const UiSkin& skin) {
    if (!active_) return;
    kit::loadFonts(r);
    kit::setPixelFont(&skin);
    const kit::Canvas cv = kit::begin(r);
    const kit::Look& lk = kit::look();
    hits_.clear();
    trackMap_ = {};
    auto add = [&](FRect rc, int id) { hits_.push_back({rc, id}); };
    const float now = anim::now();
    const float pOpen = anim::reduceMotion() ? 1.0f : std::clamp((now - openAt_) / 0.26f, 0.0f, 1.0f);
    kit::scrim(r, 0.5f * anim::kOut.at(std::clamp((now - openAt_) / anim::tMove, 0.0f, 1.0f)));

    // ---- the window
    const bool compact = cv.w < 300;
    const float footH = 26, headH = 24;
    const float W = compact ? cv.w : std::min(392.0f, cv.w - 12), H = compact ? cv.h : std::min(224.0f, cv.h - 8);
    const FRect win{std::round((cv.w - W) / 2), std::round((cv.h - H) / 2), W, H};
    const FRect head{win.x, win.y, W, headH}, foot{win.x, win.b() - footH, W, footH}, body{win.x, win.y + headH, W, H - headH - footH};
    const bool layered = pOpen < 1 && layer_.begin(r);
    kit::window(r, win);
    kit::roundFill(r, {win.x, win.y, W, headH + kit::rWindow}, kit::rWindow, lk.panelAlt);
    kit::roundFill(r, {win.x, win.b() - footH - kit::rWindow, W, footH + kit::rWindow}, kit::rWindow, lk.panelAlt);
    kit::fill(r, body, lk.window);
    const float px1 = 1.0f / cv.scale;
    kit::fill(r, {win.x, body.y - px1, W, px1}, lk.border);
    kit::fill(r, {win.x, body.b(), W, px1}, lk.border);

    // ---- header: title, tabs, ghost switch
    float x = win.x + kEdge;
    kit::icon(r, Icon::Build, x + 11.0f / 3, head.cy(), 22.0f / 3, lk.accent, true);
    x += 22.0f / 3 + 10.0f / 3;
    const char* title = compact || cv.pixel ? "Workshop" : "Revival Workshop";
    kit::textMid(r, title, x, head.y, head.h, kTitle, lk.text, kit::Align::Left, kit::Weight::Heavy);
    x += kit::textW(title, kTitle, kit::Weight::Heavy) + 8;
    const float ghostW = compact || cv.pixel ? 18.0f : kit::textW("Ghost race", kSmall, kit::Weight::Bold) + kit::kSwitchW + 10;
    const std::vector<kit::TabItem> tabItems{{"Worlds", Icon::Flag}, {"Tracks", Icon::Goal}, {"Gallery", Icon::Gallery}, {"Characters", Icon::Char}};
    const float avail = win.r() - kEdge - ghostW - 6 - x;
    const bool iconsOnly = kit::tabsWidth(tabItems, kBody, false) > avail;
    const float tabsH = cv.pixel ? 18.0f : 15.0f;
    std::vector<FRect> tabRects;
    const FRect track{x, head.cy() - tabsH / 2, std::min(avail, kit::tabsWidth(tabItems, kBody, iconsOnly)), tabsH};
    kit::tabs(r, anim::id("rw.tabs"), track, tabItems, tab_, hover_ >= kTab0 && hover_ < kTab0 + 4 ? hover_ : -1, &tabRects, kBody, iconsOnly);
    for (size_t i = 0; i < tabRects.size(); ++i) add(tabRects[i], kTab0 + static_cast<int>(i));
    {
        const bool on = viewer_.ghostEnabled();
        const float gx = win.r() - kEdge - ghostW;
        const FRect gr{gx - 2, head.y + 3, ghostW + 4, head.h - 6};
        add(gr, kGhost);
        if (hover_ == kGhost) kit::roundFill(r, gr, kit::rSmall, lk.hover);
        float tx = gx;
        if (!compact && !cv.pixel) {
            kit::textMid(r, "Ghost race", gx, head.y, head.h, kSmall, lk.textSoft, kit::Align::Left, kit::Weight::Bold);
            tx = gx + kit::textW("Ghost race", kSmall, kit::Weight::Bold) + 5;
        }
        kit::toggle(r, anim::id("rw.ghost"), tx, head.cy() - kit::kSwitchH / 2, on);
    }

    // ---- footer: hint or message, Close
    const float bh = btnH(cv);
    {
        const float cw = btnW("Close", true);
        const FRect cb{foot.r() - kEdge - cw, foot.cy() - bh / 2, cw, bh};
        add(cb, kClose);
        kit::button(r, anim::id("rw.close"), cb, "Close", false, bi(hover_ == kClose), Icon::Close);
        const float tx = foot.x + kEdge, tw = cb.x - tx - 8;
        if (!message_.empty()) {
            kit::icon(r, Icon::Info, tx + 4, foot.cy(), 8, lk.accent, true);
            kit::textMid(r, kit::fit(message_, kBody, tw - 12, kit::Weight::Bold), tx + 11, foot.y, foot.h, kBody, lk.accent, kit::Align::Left, kit::Weight::Bold);
        } else {
            const bool px = cv.pixel;
            const char* hint = tab_ == 0 ? (edit_ ? (px ? "A add, Tab node, C connect, Del remove" : "A add   Tab node   Arrows move   C connect   [ ] stage   Enter assign   Del remove")
                                                   : (px ? "Arrows follow paths, Enter plays" : "Arrows follow the paths   Enter plays the stage   Tab inspects   E edits   F2 style"))
                               : tab_ == 1 ? (px ? "Arrows move, Enter point, S add" : "Arrows move   Enter adds a point   Backspace undoes   L loop   - / + speed   S adds the track")
                               : tab_ == 2 ? (px ? "Arrows browse, Tab switches" : "Arrows or wheel browse   Tab switches enemies and styles")
                                           : (px ? "Arrows choose, Enter select" : "Arrows choose   Enter selects   1 to 4 switch tabs");
            kit::textMid(r, kit::fit(hint, kSmall, tw, kit::Weight::Bold), tx, foot.y, foot.h, kSmall, lk.textDim, kit::Align::Left, kit::Weight::Bold);
        }
    }

    const FRect in = body.inset(6);
    if (tab_ == 0) {
        // ---- Worlds: toolbar, the map, the chosen stage
        static const char* names[] = {"SMB1", "SMB3", "SMW"};
        float tx = in.x;
        std::vector<FRect> seg;
        const FRect modeR{tx, in.y, kit::segmentedWidth({"Play", "Edit"}, kSmall), bh};
        kit::segmented(r, anim::id("rw.mode"), modeR, {"Play", "Edit"}, edit_ ? 1 : 0, &seg, kSmall);
        if (seg.size() == 2) { add(seg[0], kModePlay); add(seg[1], kModeEdit); }
        tx = modeR.r() + 5;
        const float stw = btnW("Style", true) - 2, svw = btnW("Save", true) - 2;
        const FRect styleR{tx, in.y, stw, bh}, saveR{tx + stw + 4, in.y, svw, bh};
        add(styleR, kStyle);
        add(saveR, kSave);
        kit::button(r, anim::id("rw.style"), styleR, "Style", false, bi(hover_ == kStyle), Icon::Picture);
        kit::button(r, anim::id("rw.save"), saveR, "Save", false, bi(hover_ == kSave), Icon::Check);
        const std::string worldName = std::string(names[std::clamp(world_.style, 0, 2)]) + " world";
        const float wcw = chipW(worldName, false);
        if (saveR.r() + 6 + wcw < in.r()) kit::chip(r, in.r() - wcw, in.y + bh / 2 - 5, worldName);

        const bool needEditBar = edit_;
        const float editH = needEditBar ? bh + 4 : 0;
        const float stripH = std::max(bh, kit::lineH(kBody) + 6);
        FRect map{in.x, in.y + bh + 5, in.w, in.h - bh - 5 - editH - stripH - 4};
        static const kit::Argb sky[3] = {0xFF2D5A9B, 0xFFAF8237, 0xFF378C5A};
        const kit::Argb c = sky[std::clamp(world_.style, 0, 2)];
        kit::roundGradient(r, map, kit::rCard, kit::mix(c, 0xFFFFFFFF, 0.12f), kit::mix(c, 0xFF000000, 0.35f));
        kit::roundFrame(r, map, kit::rCard, px1, lk.rim);
        const FRect inner = map.inset(14, 11);
        auto pos = [&](const roadmap::WorldNode& n) { return std::pair<float, float>{inner.x + static_cast<float>(n.x) * inner.w / 24.0f, inner.y + static_cast<float>(n.y) * inner.h / 9.0f}; };
        for (auto [a, b] : world_.links) {
            if (a < 0 || b < 0 || a >= static_cast<int>(world_.nodes.size()) || b >= static_cast<int>(world_.nodes.size())) continue;
            const auto p = pos(world_.nodes[a]), q = pos(world_.nodes[b]);
            kit::line(r, p.first, p.second, q.first, q.second, 2.4f, kit::argb(0x000000, 90));
            kit::line(r, p.first, p.second, q.first, q.second, 1.4f, kit::argb(0xF5DC91));
        }
        const float breath = anim::breathe();
        for (int i = 0; i < static_cast<int>(world_.nodes.size()); ++i) {
            const auto& n = world_.nodes[i];
            const auto p = pos(n);
            const bool unlocked = world_.unlocked(i), sel = i == node_, hov = hover_ == kNode0 + i;
            const float rad = 4.6f + (hov ? 0.8f : 0.0f);
            if (sel) kit::glow(r, {p.first - rad, p.second - rad, rad * 2, rad * 2}, rad, lk.accent, 0.6f + 0.4f * breath);
            kit::circle(r, p.first, p.second + 0.8f, rad + 0.6f, kit::argb(0x000000, 110));
            const kit::Argb fillC = n.cleared ? lk.ok : unlocked ? kit::argb(0xF5BE46) : kit::argb(0x5A5F6A);
            kit::circle(r, p.first, p.second, rad + 0.6f, kit::argb(0xFFFFFF));
            kit::circle(r, p.first, p.second, rad, fillC);
            if (n.cleared) kit::icon(r, Icon::Check, p.first, p.second, rad * 1.5f, kit::argb(0x0B2A12), true);
            else if (!unlocked) kit::icon(r, Icon::Lock, p.first, p.second, rad * 1.4f, kit::argb(0xDADDE3), true);
            if (sel) kit::ring(r, p.first, p.second, rad + 2.6f, 1.0f, kit::argb(0xFFFFFF));
            if (connect_ == i) kit::ring(r, p.first, p.second, rad + 4.2f, 0.9f, lk.warn);
            add({p.first - 7, p.second - 7, 14, 14}, kNode0 + i);
        }
        if (world_.nodes.empty()) {
            kit::text(r, "No stages on this world yet", map.cx(), map.cy() - 8, kBody, kit::argb(0xFFFFFF), kit::Align::Center, kit::Weight::Bold);
            kit::text(r, "Switch to Edit and add your first stage", map.cx(), map.cy() + 2, kSmall, kit::argb(0xFFFFFF, 210), kit::Align::Center);
        }
        // the stage strip under the map
        const FRect strip{in.x, map.b() + 4, in.w, stripH};
        std::string lab;
        if (edit_ && viewer_.levelCount()) lab = viewer_.levelLabel(level_);
        else if (!world_.nodes.empty()) lab = std::filesystem::path(world_.nodes[std::clamp(node_, 0, static_cast<int>(world_.nodes.size()) - 1)].level).stem().string();
        float sx = strip.x;
        if (edit_ && viewer_.levelCount()) {
            const float iw = bh;
            add({sx, strip.cy() - bh / 2, iw, bh}, kStagePrev);
            kit::iconButton(r, anim::id("rw.sp"), {sx, strip.cy() - bh / 2, iw, bh}, Icon::Left, bi(hover_ == kStagePrev));
            sx += iw + 4;
            add({strip.r() - iw, strip.cy() - bh / 2, iw, bh}, kStageNext);
            kit::iconButton(r, anim::id("rw.sn"), {strip.r() - iw, strip.cy() - bh / 2, iw, bh}, Icon::Right, bi(hover_ == kStageNext));
            kit::textMid(r, kit::fit(lab, kBody, strip.r() - iw - 4 - sx, kit::Weight::Bold), sx, strip.y, strip.h, kBody, lk.text, kit::Align::Left, kit::Weight::Bold);
        } else if (!lab.empty()) {
            const bool cl = node_ >= 0 && node_ < static_cast<int>(world_.nodes.size()) && world_.nodes[node_].cleared;
            const bool un = node_ >= 0 && node_ < static_cast<int>(world_.nodes.size()) && world_.unlocked(node_);
            const char* st = cl ? "Cleared" : un ? "Unlocked" : "Locked";
            const float stw2 = chipW(st, true);
            kit::chip(r, strip.r() - stw2, strip.cy() - 5, st, cl ? lk.ok : un ? lk.accent : lk.textDim);
            kit::icon(r, Icon::Flag, sx + 5, strip.cy(), 9, lk.accent, true);
            kit::textMid(r, kit::fit(lab, kBody, strip.r() - stw2 - 8 - (sx + 14)), sx + 14, strip.y, strip.h, kBody, lk.text, kit::Align::Left, kit::Weight::Bold);
            if (!edit_ && !(strip.r() - stw2 - 8 - (sx + 14) < 90)) {
                const float pw = btnW("Play", true);
                const FRect pb{strip.r() - stw2 - 6 - pw, strip.cy() - bh / 2, pw, bh};
                add(pb, kPlay);
                kit::button(r, anim::id("rw.play"), pb, "Play", true, bi(hover_ == kPlay, !un), Icon::Play);
            }
        } else {
            kit::textMid(r, "E then A adds your first stage", sx, strip.y, strip.h, kBody, lk.textSoft);
        }
        if (needEditBar) {
            float ex = in.x;
            const float ey = in.b() - bh;
            auto ebtn = [&](const char* t, Icon g, int id) {
                const float w = btnW(t, true) - 2;
                const FRect b{ex, ey, w, bh};
                add(b, id);
                kit::button(r, anim::id("rw.e", static_cast<uint32_t>(id)), b, t, false, bi(hover_ == id), g);
                ex += w + 4;
            };
            ebtn("Add", Icon::Plus, kAddNode);
            ebtn("Connect", Icon::Goal, kConnect);
            ebtn("Assign", Icon::Check, kAssign);
            ebtn("Remove", Icon::Trash, kRemove);
        }
    } else if (tab_ == 1) {
        // ---- Tracks: the stage picture with the draft, the numbers and buttons
        const float sideW = compact ? in.w : std::min(150.0f, in.w * 0.4f);
        const FRect side{compact ? in.x : in.r() - sideW, compact ? in.y + in.h * 0.55f : in.y, sideW, compact ? in.h * 0.45f : in.h};
        const FRect mapPanel{in.x, in.y, compact ? in.w : in.w - sideW - 6, compact ? in.h * 0.55f - 4 : in.h};
        kit::panel(r, mapPanel);
        const float wpx = static_cast<float>(std::max(16, viewer_.level().widthTiles * 16)), hpx = static_cast<float>(std::max(16, viewer_.level().heightTiles * 16));
        FRect m = mapPanel.inset(7);
        // Fit the whole stage when it is close to the picture's shape; a long stage shows a window that follows the cursor.
        const float sc = std::max(m.h / hpx, std::min(m.w / wpx, m.h / hpx));
        const float viewW = std::min(wpx, m.w / sc), ox = std::clamp(cursor_.x - viewW / 2, 0.0f, wpx - viewW);
        m = {m.cx() - viewW * sc / 2, m.cy() - hpx * sc / 2, viewW * sc, hpx * sc};
        kit::roundFill(r, m, kit::rSmall, lk.bg);
        kit::roundFrame(r, m, kit::rSmall, px1, lk.border);
        trackMap_ = m;
        trackOx_ = ox;
        trackScale_ = sc;
        SDL_Rect clipR{static_cast<int>(std::floor(m.x)), static_cast<int>(std::floor(m.y)), static_cast<int>(std::ceil(m.w)) + 1, static_cast<int>(std::ceil(m.h)) + 1};
        SDL_RenderSetClipRect(r, &clipR);
        for (float gx = std::ceil(ox / 16) * 16; gx < ox + viewW; gx += 16)
            if (gx > ox) kit::fill(r, {m.x + (gx - ox) * sc, m.y, px1, m.h}, kit::withAlpha(lk.border, 0.5f));
        for (float gy = 16; gy < hpx; gy += 16) kit::fill(r, {m.x, m.y + gy * sc, m.w, px1}, kit::withAlpha(lk.border, 0.5f));
        auto dotp = [&](roadmap::Point p) { return std::pair<float, float>{m.x + (p.x - ox) * sc, m.y + p.y * sc}; };
        int saved = 0;
        const nlohmann::json& data = viewer_.levelData();
        if (data.contains("MVRTracks") && data["MVRTracks"].is_array()) {
            for (const auto& t : data["MVRTracks"]) {
                ++saved;
                if (!t.contains("Points") || !t["Points"].is_array()) continue;
                const auto& pts = t["Points"];
                for (size_t i = 1; i < pts.size(); ++i) {
                    if (!pts[i].is_array() || pts[i].size() != 2 || !pts[i - 1].is_array() || pts[i - 1].size() != 2) continue;
                    if (!pts[i][0].is_number() || !pts[i][1].is_number() || !pts[i - 1][0].is_number() || !pts[i - 1][1].is_number()) continue;
                    const auto a = dotp({pts[i - 1][0].get<float>(), pts[i - 1][1].get<float>()}), b = dotp({pts[i][0].get<float>(), pts[i][1].get<float>()});
                    kit::line(r, a.first, a.second, b.first, b.second, 1.0f, kit::withAlpha(lk.textDim, 0.8f));
                }
            }
        }
        for (size_t i = 1; i < draft_.points.size(); ++i) {
            const auto a = dotp(draft_.points[i - 1]), b = dotp(draft_.points[i]);
            kit::line(r, a.first, a.second, b.first, b.second, 1.6f, lk.accent);
        }
        for (const auto& p : draft_.points) {
            const auto d = dotp(p);
            kit::circle(r, d.first, d.second, 2.0f, lk.accent);
            kit::circle(r, d.first, d.second, 0.9f, kit::argb(0xFFFFFF));
        }
        {
            const auto d = dotp(cursor_);
            const float pulse = 0.5f + 0.5f * anim::breathe();
            kit::ring(r, d.first, d.second, 3.2f + pulse * 0.8f, 0.9f, lk.warn);
            kit::line(r, d.first - 5, d.second, d.first + 5, d.second, 0.7f, lk.warn);
            kit::line(r, d.first, d.second - 5, d.first, d.second + 5, 0.7f, lk.warn);
        }
        SDL_RenderSetClipRect(r, nullptr);
        // the side panel
        kit::panel(r, side);
        const FRect si = side.inset(7, 6);
        float y = si.y;
        sectionLabel(r, "DRAFT TRACK", si.x, y);
        y += kit::lineH(kSmall) + 2;
        auto kv = [&](const char* k, const std::string& v) {
            kit::text(r, k, si.x, y, kBody, kit::look().textSoft);
            kit::text(r, v, si.r(), y, kBody, kit::look().text, kit::Align::Right, kit::Weight::Bold);
            y += kit::lineH(kBody) + 0.5f;
        };
        kv("Cursor", std::to_string(static_cast<int>(cursor_.x)) + ", " + std::to_string(static_cast<int>(cursor_.y)));
        kv("Points", std::to_string(draft_.points.size()));
        kv("Saved tracks", std::to_string(saved));
        y += 2;
        std::vector<FRect> seg;
        const FRect routeR{si.x, y, std::min(si.w, kit::segmentedWidth({"Ping-pong", "Loop"}, kSmall)), bh};
        kit::segmented(r, anim::id("rw.route"), routeR, {"Ping-pong", "Loop"}, draft_.loop ? 1 : 0, &seg, kSmall);
        if (seg.size() == 2) { add(seg[0], kRoute0); add(seg[1], kRoute1); }
        y += bh + 3;
        {
            char buf[16];
            std::snprintf(buf, sizeof buf, "%.1f", draft_.speed);
            const float iw = bh;
            const FRect a{si.x, y, iw, bh}, b{si.r() - iw, y, iw, bh};
            add(a, kSlower);
            add(b, kFaster);
            kit::iconButton(r, anim::id("rw.slow"), a, Icon::Minus, bi(hover_ == kSlower));
            kit::iconButton(r, anim::id("rw.fast"), b, Icon::Plus, bi(hover_ == kFaster));
            kit::textMid(r, std::string("Speed ") + buf, si.cx(), y, bh, kBody, lk.text, kit::Align::Center, kit::Weight::Bold);
            y += bh + 3;
        }
        const float half = (si.w - 4) / 2;
        auto btn2 = [&](const char* t, Icon g, int id, int col, bool primary) {
            const FRect b{si.x + col * (half + 4), y, half, bh};
            add(b, id);
            kit::button(r, anim::id("rw.t", static_cast<uint32_t>(id)), b, kit::fit(t, kBody, half - 20), primary, bi(hover_ == id), g);
        };
        if (si.b() - y >= bh * 2 + 3) {
            btn2("Point", Icon::Plus, kAddPoint, 0, false);
            btn2("Undo", Icon::Undo, kUndo, 1, false);
            y += bh + 3;
            btn2("Add track", Icon::Check, kAddTrack, 0, true);
            btn2("Remove", Icon::Trash, kDelTrack, 1, false);
        }
    } else if (tab_ == 2) {
        // ---- Gallery: enemies or styles, one at a time
        const int count = galleryKind_ ? static_cast<int>(styles_.size()) : static_cast<int>(enemies_.size());
        std::vector<FRect> seg;
        const FRect kindR{in.x, in.y, kit::segmentedWidth({"Enemies", "Styles"}, kSmall), bh};
        kit::segmented(r, anim::id("rw.kind"), kindR, {"Enemies", "Styles"}, galleryKind_, &seg, kSmall);
        if (seg.size() == 2) { add(seg[0], kKind0); add(seg[1], kKind1); }
        const float ny = in.y;
        {  // prev / count / next on the right
            const float iw = bh;
            const FRect nb{in.r() - iw, ny, iw, bh}, pb{in.r() - iw * 2 - 4 - 46, ny, iw, bh};
            const std::string cnt = count ? std::to_string(gallery_ + 1) + " / " + std::to_string(count) : "0 / 0";
            add(pb, kPrev);
            add(nb, kNext);
            kit::iconButton(r, anim::id("rw.prev"), pb, Icon::Left, bi(hover_ == kPrev, count < 2));
            kit::iconButton(r, anim::id("rw.next"), nb, Icon::Right, bi(hover_ == kNext, count < 2));
            kit::textMid(r, cnt, (pb.r() + nb.x) / 2, ny, bh, kSmall, lk.textSoft, kit::Align::Center, kit::Weight::Bold);
        }
        const FRect area{in.x, in.y + bh + 5, in.w, in.h - bh - 5};
        kit::panel(r, area);
        if (!count) {
            kit::text(r, "Nothing to show yet", area.cx(), area.cy() - 4, kBody, lk.textDim, kit::Align::Center);
        } else if (galleryKind_) {
            if (!preview_) preview_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 416, 240);
            if (preview_ && previewIndex_ != gallery_) {
                if (!galleryViewer_) galleryViewer_ = std::make_unique<LevelViewer>(r, dataDirs_);
                const auto themes = galleryViewer_->previewThemes(styles_[gallery_]);
                if (!themes.empty() && galleryViewer_->renderPreview(styles_[gallery_], themes.front(), preview_)) previewIndex_ = gallery_;
            }
            const FRect ai = area.inset(8);
            const float nameH = kit::lineH(9.0f) + 3;
            FRect pv{ai.x, ai.y, ai.w, ai.h - nameH};
            const float s = std::min(pv.w / 416.0f, pv.h / 240.0f);
            pv = {pv.cx() - 416 * s / 2, pv.y, 416 * s, 240 * s};
            if (preview_ && previewIndex_ == gallery_) {
                const SDL_FRect d{pv.x, pv.y, pv.w, pv.h};
                SDL_RenderCopyF(r, preview_, nullptr, &d);
                kit::roundFrame(r, pv, kit::rSmall, px1, lk.rim);
            } else {
                kit::roundFill(r, pv, kit::rSmall, lk.bg);
                kit::textMid(r, "Drawing the preview...", pv.cx(), pv.y, pv.h, kBody, lk.textDim, kit::Align::Center);
            }
            kit::textMid(r, styles_[gallery_], ai.cx(), pv.b() + 1, nameH, 9.0f, lk.text, kit::Align::Center, kit::Weight::Heavy);
        } else {
            const auto& e = enemies_[gallery_];
            const FRect ai = area.inset(10);
            const float icon = std::min(ai.h - 4, 64.0f);
            const FRect box{ai.x + 4, ai.cy() - icon / 2 - 2, icon + 8, icon + 8};
            kit::roundFill(r, box, kit::rCard, lk.bg);
            kit::roundFrame(r, box, kit::rCard, px1, lk.border);
            if (SDL_Texture* t = skin.textures().get("DesignPalette")) {
                const SDL_Rect src{(e.icon % 16) * 32, (e.icon / 16) * 32, 32, 32};
                const SDL_FRect dst{box.x + 4, box.y + 4, icon, icon};
                SDL_RenderCopyF(r, t, &src, &dst);
            }
            float tx = box.r() + 12, y = box.y + 2;
            sectionLabel(r, "ENEMY", tx, y);
            y += kit::lineH(kSmall) + 2;
            kit::text(r, kit::fit(e.name, 9.0f, ai.r() - tx, kit::Weight::Heavy), tx, y, 9.0f, lk.text, kit::Align::Left, kit::Weight::Heavy);
            y += kit::lineH(9.0f) + 4;
            const bool done = objectStatus(e.type) == ObjectStatus::Done;
            kit::chip(r, tx, y, "Type " + std::to_string(e.type));
            y += 14;
            kit::chip(r, tx, y, done ? "Implemented" : "Unfinished or partial", done ? lk.ok : lk.warn);
            y += 14;
            if (done) kit::text(r, "Accuracy unverified", tx, y, kSmall, lk.textDim);
        }
    } else {
        // ---- Characters: three cards
        static const char* names[] = {"Mario", "Wario", "Yoshi"};
        static const char* abil[] = {"The classic moves.", "Run + Down on the ground: a shoulder charge.", "Hold Jump to flutter. Run to eat what is ahead."};
        static const Icon icons[] = {Icon::Char, Icon::Coin, Icon::Egg};
        static const kit::Argb cols[] = {0xFFE52521, 0xFFF2C300, 0xFF3FAE49};
        const float gap = 6;
        const bool stack = compact;
        const float cwid = stack ? in.w : (in.w - 2 * gap) / 3, chh = stack ? (in.h - 2 * gap - 14) / 3 : in.h - 16;
        for (int i = 0; i < 3; ++i) {
            const FRect c = stack ? FRect{in.x, in.y + static_cast<float>(i) * (chh + gap), cwid, chh} : FRect{in.x + static_cast<float>(i) * (cwid + gap), in.y, cwid, chh};
            const bool cur = i == character_, chosen = viewer_.roadmapCharacter() == i, hov = hover_ == kPick0 + i;
            add(c, kPick0 + i);
            kit::shadow(r, c, kit::rCard, cur || hov ? 2 : 1);
            kit::roundFill(r, c, kit::rCard, cur ? lk.hover : hov ? kit::mix(lk.panel, lk.hover, 0.5f) : lk.panel);
            kit::roundFrame(r, c, kit::rCard, px1, cur ? lk.accent : lk.rim);
            const float disc = std::min(22.0f, chh * 0.4f);
            const float dcx = stack ? c.x + disc / 2 + 10 : c.cx(), dcy = stack ? c.cy() : c.y + 8 + disc / 2;
            kit::circle(r, dcx, dcy, disc / 2 + 1.2f, kit::withAlpha(cols[i], 0.9f));
            kit::circle(r, dcx, dcy, disc / 2, kit::mix(cols[i], 0xFF000000, 0.35f));
            kit::icon(r, icons[i], dcx, dcy, disc * 0.62f, kit::argb(0xFFFFFF), true);
            float ty = stack ? c.y + 5 : dcy + disc / 2 + 5;
            const float tx0 = stack ? dcx + disc / 2 + 10 : c.cx();
            const kit::Align al = stack ? kit::Align::Left : kit::Align::Center;
            kit::text(r, names[i], tx0, ty, 8.0f, lk.text, al, kit::Weight::Heavy);
            ty += kit::lineH(8.0f) + 1;
            const float wrapW = stack ? c.r() - tx0 - 8 : c.w - 14;
            int lines = 0;
            std::string word, line;
            const std::string ab = abil[i];
            std::vector<std::string> ls;
            for (size_t k = 0; k <= ab.size(); ++k) {
                if (k == ab.size() || ab[k] == ' ') {
                    if (word.empty()) continue;
                    const std::string trial = line.empty() ? word : line + " " + word;
                    if (!line.empty() && kit::textW(trial, kSmall) > wrapW) { ls.push_back(line); line = word; }
                    else line = trial;
                    word.clear();
                } else word.push_back(ab[k]);
            }
            if (!line.empty()) ls.push_back(line);
            for (const std::string& l : ls) {
                if (ty + kit::lineH(kSmall) > c.b() - 12 && !stack) break;
                kit::text(r, l, tx0, ty, kSmall, lk.textSoft, al);
                ty += kit::lineH(kSmall);
                ++lines;
            }
            if (chosen) {
                const float w = chipW("Selected", true);
                kit::chip(r, stack ? c.r() - w - 6 : c.cx() - w / 2, stack ? c.b() - 14 : c.b() - 14, "Selected", lk.ok);
            }
        }
        if (!cv.pixel) kit::textMid(r, kit::fit("Wario and Yoshi use the costume art supplied with your game data.", kSmall, in.w), in.x, in.b() - 12, 12, kSmall, lk.textDim);
    }

    kit::roundFrame(r, win, kit::rWindow, px1, lk.rim);  // the glass rim over the strips
    if (layered) layer_.end(r, anim::kOut.at(pOpen), 0.94f + 0.06f * anim::kSnap.at(pOpen), 0);
    kit::end(r);
}
}  // namespace mvr
