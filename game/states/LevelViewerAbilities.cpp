// Ability cards: the stage's "AbilityFlag" bits (engine/assets/AbilityFlag.h) applied to Mario.
#include <algorithm>
#include <cmath>
#include "engine/assets/AbilityFlag.h"
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "game/states/LevelViewer.h"

namespace mvr {

static constexpr int T = Level::kTileSize;

// ---- Item box (card ItemBox 0x20) ----
// Demo 2.1 [C]: getting one of these items with the card on calls FUN_005b5e60 (pickup switch l.359262):
//   Mushroom 2002, Fire Flower 2004, the suits 2021 2022 2026 2027 2029-2033 2042 2044 2045 2052, Cloud 2034.
// FUN_005b5e60: a Mushroom goes in only when the box is empty and Mario is already big; any other item puts what Mario had
// (his form's item; a plain big Mario counts as a Mushroom) in the box, but a Mushroom never replaces a stored item.
// "ItemStackStore". Button 6 pressed (FUN_005b5f10 via l.345714) drops the stored item from the top of the view, centred
// on the camera, and empties the box; "ItemStackRelease" [C]. The item falls like a placed item (ours).
static int itemForForm(powerup::Form f) {
    if (f == powerup::Form::Fire) return 2004;
    for (const int id : {2021, 2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2052, 2991})
        if (powerup::formForItem(id) == f) return id;
    return -1;
}

void LevelViewer::stashForItemBox(int newType) {
    if (!hasAbility(ability::ItemBox)) return;
    static constexpr int kBoxItems[] = {2002, 2004, 2021, 2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2044, 2045, 2052};
    if (std::find(std::begin(kBoxItems), std::end(kBoxItems), newType) == std::end(kBoxItems)) return;
    int stored = -1;
    if (newType == 2002) {
        if (player_.big() && reserveItem_ < 0) stored = 2002;
    } else {
        const int had = form_ != powerup::Form::None ? itemForForm(form_) : (player_.big() ? 2002 : -1);
        if (had >= 0 && !(had == 2002 && reserveItem_ >= 0)) stored = had;
    }
    if (stored < 0) return;
    reserveItem_ = stored;
    playSE("ItemStackStore");
}

void LevelViewer::useItemBox() {
    if (reserveItem_ < 0 || !playing_ || dyingTicks_ > 0) return;
    const int tx = static_cast<int>((camX_ + screenLayout().worldW * 0.5) / T);
    const int ty = std::max(0, static_cast<int>(camY_ / T));
    items_.push_back(Item::placed(itemKindFor(reserveItem_), tx, ty, reserveItem_));
    reserveItem_ = -1;
    playSE("ItemStackRelease");
}

void LevelViewer::updateItemBox() {
    const bool press = input_.item && !itemHeld_;
    itemHeld_ = input_.item;
    if (press && hasAbility(ability::ItemBox)) useItemBox();
}

// ---- Ground pound (card GroundPound 0x200) ----
// Start [C]: in the air, Down newly pressed, and the gate FUN_005e7c20 (Demo): card 0x200, hands empty (+0x110), no re-pound
// timer (+0x14c < 1), not in form 0xe -> state 0xe. Entry (v5.22 ControllableObject.c:3656 [C]): vx 0, vy -0.5.
// Fall (Demo FUN_005dbfa0; that it is the pound's state is [I]): gravity 0.5 a tick for the first 8 ticks, then 2.5, falling at
// most 5.0; after 12 ticks Up cancels it (vy -1.0, no re-pound for 16 ticks) [C]. Landing: dust (effect 0x1391) to both
// sides [C].
// Enemies (Demo FUN_005d6fb0, called by the pound tick while falling faster than 1.0) [C]: every object overlapping Mario's
// lower half (his box from its middle down to 2 px under his feet) is asked canBeAttacked(3, Mario) (vtable +1000) and, on yes,
// gets hit state 0x48 with attack type 3. Goomba / Koopa / Red Koopa / Bob-omb take it always (FUN_00568bc0), Spiny too
// (FUN_00477bf0 lets type 3 through), Buzzy unless +0x7d (FUN_00478670), Piranha Plants except 0xbcc (FUN_0046cda0). So the
// pound goes through them instead of stomping; here they are knocked away like a star kill ("Kicked", 200) [I: the 0x48
// reaction and its score are not read]. Mario keeps falling (the vy -3.0 bounce, state 0x49, needs an object whose +0x39c says
// so after the hit; Goomba's FUN_005ad420 says no in 0x48) [I: which classes bounce him].
// Landing (Demo FUN_005d73c0 from FUN_005dbfa0) [C]: for each tile under his width (x - w/2 .. x + w/2) that is solid with a
// free tile above, by its kind (FUN_00599e90: brick 1 / Flip 0x98 = 1, "?" 2 / 0xa1 / 0xa2 = 4, Note 4 / Music 0xa8 = 6; the
// hidden block 3 is kind 0, never hit) and Mario's form (+0xb0: 1 = small):
//   small: brick, "?" or On/Off 0xb0 -> FUN_0058b7e0, the block hit (bumps, gives its item; a brick does NOT break);
//   big: "?" / On/Off -> hit; brick with contents -> hit (item), empty and breakable -> FUN_0058ad90 breaks it; an empty Flip
//   block -> FUN_005973f0 (tile off, spinning object 0x179a), with contents -> hit;
//   Note / Music -> FUN_0058cc60 (the note block's own reaction: our landing on a note block already does it).
// Then "Cannon" when landing faster than 1.5, and the dust only when faster than 1.0 [C]. No bounce on landing: state 2
// (0x6d on some ground) and vy 0 [C].
// Beta 6 (Anthony: "constant somersaulting, too floaty"). Traced in Demo 2.1 (tools/accuracy/harness/orig_tracer.py, Mario's
// state / sprite / y / vy every tick, E:/mvr_tmp/gameplay/orig_pound_*.csv) and read in the decomp [C]:
//   entry (FUN_005d2b50 case 0xe): vx 0; vy -0.5, or -(g / 0.3) * 0.5 when the stage gravity factor g is under 0.3;
//   fall (FUN_005dbfa0 -> vfunc +0x138 = FUN_005663a0): vy += g * 0.5 for the state's first 8 ticks, then g * 2.5, at most 5.0
//     (accel x0.25 / max x0.5 in water). With the default g 0.33 that is +0.165 a tick: the 6-frame flip (delay 2, played once,
//     then the last frame held) happens almost in place, about 2 px of drop in 8 ticks, then he drops at 5 px a tick.
//     Before, ours added 0.5 / 2.5 without g (3x the hang-time fall), and the player tick still read Left / Right (drift).
//   landing: state 0xf "GroundPoundDelay" (FUN_005dc4a0) for 13 ticks: last pound frame, no buttons, no movement; then stand.
//     Down held after its 4th tick -> state 0x10 "GroundPoundPress" (FUN_005dc560), which lands again at once (blocks under
//     him hit again) and goes back to 0xf: holding Down keeps him pressed down [C; traced: 0xf / 0x10 every 6 ticks].
// #69 (Anthony agreed): Demo 2.1 stops on the first block (state 0xf after one landing); ours goes THROUGH a stack: when everything
// he landed on broke (empty bricks, crates), the pound carries on falling until something solid is under him. Returns that.
bool LevelViewer::poundLand(float landVy) {
    const auto liveCrates = [&] {
        int n = 0;
        for (const StageGizmo& g : b3_.gizmos) n += (g.active && g.type == 6065 && g.crateHp >= 1) ? 1 : 0;
        return n;
    };
    const int cratesBefore = liveCrates();
    int bricksBroken = 0, solidKept = 0;
    // Landed on a crate: the pound's message 0x48 (below) reaches it here too. FUN_005d6fb0 runs before the move, so a
    // fall of up to 5 px a tick lands on a crate top that was more than 2 px under his feet unhit; here it is hit as
    // he lands [I: the original's order between that call and the landing is not settled].
    if (landVy > 1.0f) poundCrates(player_.x() - player_.halfWidth(), player_.y() - player_.height() * 0.5f,
                                   player_.x() + player_.halfWidth(), player_.y() + 2.0f);
    const int ty = static_cast<int>(std::floor((player_.y() + 1.0f) / T));
    const int x0 = static_cast<int>(std::floor((player_.x() - player_.halfWidth()) / T));
    const int x1 = static_cast<int>(std::floor((player_.x() + player_.halfWidth()) / T));
    bool onOffHit = false;  // two On/Off blocks under one landing would flip twice and cancel out: flip once
    for (int tx = x0; tx <= x1; ++tx) {
        if (collisionAt(tx, ty - 1) == TileCollision::Solid) continue;
        const uint16_t id = level_.tileAt(tx, ty);
        if (id == 0xB0) {
            if (onOffHit) continue;
            onOffHit = true;
        }
        // hitBlock is the head-bump code with the same split as FUN_005d73c0: small Mario only bumps a brick, big
        // Mario breaks an empty one, a Flip block spins, a "?" block gives its item, On/Off flips.
        // A Message Block opens its message, the same as a bump from below: ours (Anthony's choice). Demo 2.1 does not:
        // its MapObjectMessageBlock only places tile 0x14, which FUN_00599e90 calls kind 3, and FUN_005d73c0 hits
        // only kinds 1 / 4 / 6 and 0xb0 [C]; it is no live object either, so FUN_005d6fb0 cannot reach it [C].
        const bool message = std::any_of(b3_.messageBlocks.begin(), b3_.messageBlocks.end(),
                                         [&](const MessageBlock& mb) { return mb.tileX() == tx && mb.tileY() == ty; });
        if (id == 1 || id == 2 || id == 152 || id == 0xB0 || message) {
            hitBlock(tx, ty, false);
            ++poundBlockHits_;
            if (level_.tileAt(tx, ty) == 0 && id == 1) ++bricksBroken;
        }
        if (collisionAt(tx, ty) == TileCollision::Solid) ++solidKept;
    }
    if (landVy > 1.5f) { playSE("Cannon"); ++poundCannons_; }
    if (landVy > 1.0f) {
        spawnEffect(FxKind::Dust, player_.x() - 8.0f, player_.y() - 4.0f);
        spawnEffect(FxKind::Dust, player_.x() + 8.0f, player_.y() - 4.0f);
    }
    const bool cratesBroke = liveCrates() < cratesBefore;
    return landVy > 1.0f && (bricksBroken > 0 || cratesBroke) && solidKept == 0;
}

void LevelViewer::updateGroundPound(bool wasOnGround) {
    const bool downEdge = input_.down && !poundDownHeld_;
    poundDownHeld_ = input_.down;
    if (poundCooldown_ > 0) --poundCooldown_;
    if (poundLandAge_ >= 0) {  // state 0xf (FUN_005dc4a0)
        if (!player_.onGround() || player_.swimming() || dyingTicks_ > 0) { poundLandAge_ = -1; poundPressTick_ = false; return; }  // fell off
        player_.slide(0.0f);
        if (poundPressTick_) { poundPressTick_ = false; return; }  // 0xf entered again, age 0
        if (poundLandAge_ > 3 && input_.down) {  // state 0x10: presses again, lands this tick, back to 0xf next tick
            poundLand(0.0f);
            poundLandAge_ = 0;
            poundPressTick_ = true;
            return;
        }
        if (poundLandAge_ > 12) { poundLandAge_ = -1; return; }  // state 2
        ++poundLandAge_;
        return;
    }
    if (pounding_) {
        if (player_.onGround() || player_.swimming() || player_.inWater() || b1_.vine >= 0) {
            if (player_.onGround()) {
                if (poundLand(poundVy_)) { poundVy_ = std::max(poundVy_, 3.0f); player_.push(0.0f, poundVy_); return; }  // #69: through the stack
                // After resolving breakable blocks, slide instead of entering
                // the stationary landing delay on a ramp.
                poundLandAge_ = player_.beginPoundSlide() ? -1 : 0;
                poundPressTick_ = false;
            }
            pounding_ = false;
            return;
        }
        if (poundVy_ > 1.0f) {  // FUN_005d6fb0: the enemies under him
            const float l = player_.x() - player_.halfWidth(), r = player_.x() + player_.halfWidth();
            const float top = player_.y() - player_.height() * 0.5f, bottom = player_.y() + 2.0f;
            poundCrates(l, top, r, bottom);  // crates: message 0x48 too (LevelViewer::poundCrates)
            for (ChainChomp& c : b2_.chomps)  // #70: the pound frees a chomp from its stake (box: 16 wide, 14 tall, on the stake's spot)
                if (c.chained() && c.stakeX() + 8.0f > l && c.stakeX() - 8.0f < r && c.stakeY() > top && c.stakeY() - 14.0f < bottom && c.freeFromStake()) {
                    playSE("Cannon");
                    ++poundEnemyHits_;
                }
            for (Enemy& e : enemies_) {
                if (e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
                if (e.kind() == Enemy::Kind::Piranha && e.type() == 0xbcc) continue;
                if (e.x() + e.halfWidth() < l || e.x() - e.halfWidth() > r || e.y() < top || e.y() - e.height() > bottom) continue;
                e.knockAway(player_.x());
                awardKill(200);
                playSE("Kicked");
                ++poundEnemyHits_;
            }
        }
        // FUN_005dbfa0: gravity by the state's age (0 on the first tick after the entry; traced: 8 ticks of +0.165), then the Up cancel.
        const int age = poundTicks_++;
        poundVy_ += stageGravity_ * (age < 8 ? 0.5f : 2.5f);
        if (poundVy_ > 5.0f) poundVy_ = 5.0f;
        if (age > 12 && input_.up) {  // cancel: vy -1.0, no re-pound for 16 ticks, the fall state [C]
            pounding_ = false;
            poundCooldown_ = 16;
            player_.push(0.0f, -1.0f);
            return;
        }
        player_.push(0.0f, poundVy_);
        return;
    }
    if (!downEdge || wasOnGround || player_.onGround() || !hasAbility(ability::GroundPound) || holding() || poundCooldown_ > 0) return;
    if (player_.swimming() || player_.inWater() || b1_.vine >= 0 || flying_ || propellerEquipped()) return;
    pounding_ = true;
    poundTicks_ = 0;
    poundVy_ = stageGravity_ < 0.3f ? -(stageGravity_ / 0.3f) * 0.5f : -0.5f;  // FUN_005d2b50 case 0xe (DAT_00c329bc -0.5) [C]
    player_.setSpinJump(false);
    player_.push(0.0f, poundVy_);
}

// ---- Carrying (card CarryObject 0x1) ----
// v5.22 [C]: on touch, FUN_004cc650 asks the object "can you be carried" (vfunction185) and Mario "can you carry"
// (ControllableObject::vfunction186); both yes and his held slot (+0xd8) empty -> he takes it (vfunction162, no sound),
// otherwise the touch goes on as a stomp / kick. vfunction186: ability bit 0x1 (FUN_00441350(1)) and button 5 (Run,
// the button AutoAccel forces [C]) held, and Mario not in one of a list of states (0xe..0x34, not decoded) [C].
// Each tick (vfunction247) he keeps it while Run is held and he still may carry; else vfunction164 lets go [C]:
// button 3 held -> 0x6a place, button 2 held -> 0x6b kick up, neither -> 0x37 kick, each with "Kicked" [C]; buttons 2 / 3 =
// Up / Down [I: 0 / 1 are left / right (AutoWalk), 4 jump (NoJump), 5 run]. Then no pickup for 16 ticks (+0xc = 0x10) [C].
// Not recovered [guess]: the list of states that cannot carry (here: climbing, in a pipe, riding Yoshi / the shoe / the clown
// car), and what a held shell does to an enemy (here the SMW rule: both are knocked out).
bool LevelViewer::canCarry() const {
    return hasAbility(ability::CarryObject) && input_.run && dyingTicks_ == 0 && b1_.vine < 0 && pipeEnterTicks_ == 0 &&
           pipeExitTicks_ == 0 && b3_.yoshiRider < 0 && b3_.shoeRider < 0 && b3_.clownRider < 0;
}

// Where the held shell sits (Beta 6 #18). Demo 2.1 [C]: each tick FUN_005e6600 puts the held object (+0x110) at the carrier's
// position + anchor x scale; the anchor is vtable slot 0x65c = FUN_005e9390, the same function in Mario, Luigi, Toad, Peach,
// NyleLuigi and CostumeCharacter (read from the exe's RTTI vtables):
//   x   12 in front (-12 facing left); 4 in states 0x2b..0x2e (not built here [I])
//   y   small (form +0xb0 == 1): -2, crouching 0; any bigger form: crouching -2, else (int)(box height x 1/32 x -8.0)
//       (DAT_00c32568 = 0.03125, DAT_00c32b3c = -8.0), so a quarter of the box above his feet: SMB 32 -> 8, Toad 24 -> 6.
// 7.8 has the same rule (FUN_00673e10). The box height here is ours (the style's sprite-measured box, Player::height()).
// Before: x was his half width + the shell's - 2 (11) and y a fixed 6 for every big form, so the shell sat low in big
// hands and the same for every character and style.
void LevelViewer::carryAnchor(float& x, float& y) const {
    const float dx = 12.0f;
    float dy;
    if (!player_.big()) dy = player_.crouching() ? 0.0f : -2.0f;
    else if (player_.crouching()) dy = -2.0f;
    else dy = static_cast<float>(static_cast<int>(player_.height() * 0.03125f * -8.0f));
    x = player_.x() + player_.facing() * dx;
    y = player_.y() + dy;
}

void LevelViewer::pickUp(int index) {
    heldEnemy_ = index;
    Enemy& s = enemies_[static_cast<size_t>(index)];
    if (s.frozen()) {  // an ice block (Enemy.h freeze) stays frozen in his hands; its wider box keeps the old spacing [ours]
        const float holdY = player_.y() - (player_.big() && !player_.crouching() ? 6.0f : 2.0f);
        s.holdIce(player_.x() + player_.facing() * (player_.halfWidth() + s.solidHalfWidth() - 2.0f), holdY);
        return;
    }
    float holdX, holdY;
    carryAnchor(holdX, holdY);
    s.hold(holdX, holdY);
}

void LevelViewer::releaseCarry() {
    if (heldEnemy_ < 0 || heldEnemy_ >= static_cast<int>(enemies_.size())) { heldEnemy_ = -1; return; }
    Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
    const bool right = player_.facing() > 0;
    if (s.frozen()) {  // ice block: set down, tossed up or kicked (FrozenIce 0x48 / 0x4a -> thrown [C]; speeds as the shell's [I])
        if (input_.down) s.placeIce(player_.x() + player_.facing() * (player_.halfWidth() + s.solidHalfWidth()), player_.y(), right);
        else if (input_.up) s.throwIce(right, true);
        else { s.throwIce(right, false); kickPoseTicks_ = 8; }
    } else if (input_.down) s.releasePlace(player_.x() + player_.facing() * (player_.halfWidth() + s.halfWidth()), player_.y());  // 0x6a
    else if (input_.up) s.releaseUp(right);  // 0x6b
    else if (s.sizeScale() > 1.0f && !s.galoomba() && player_.onGround()) {
        // Roll a giant shell along the floor. The usual upward toss clips the
        // lintel above a two-tile opening before the shell can pass through.
        const float dir = right ? 1.0f : -1.0f;
        float x = player_.x() + dir * (player_.halfWidth() + s.halfWidth());
        const float y = player_.y();
        // The carry pose can overlap a nearby wall. Launch from its near face.
        const int first = static_cast<int>(std::floor((player_.x() + dir * player_.halfWidth()) / T));
        const int last = static_cast<int>(std::floor((x + dir * s.halfWidth()) / T));
        for (int col = first; ; col += right ? 1 : -1) {
            bool wall = false;
            for (int row = static_cast<int>(std::floor((y - s.height()) / T)); row * T < y; ++row)
                if (collisionFor(col, row, kMoverEnemy) == TileCollision::Solid) wall = true;
            if (wall) {
                x = (right ? col : col + 1) * T - dir * s.halfWidth();
                break;
            }
            if (col == last) break;
        }
        s.releasePlace(x, y);
        s.kick(x - dir);
        kickPoseTicks_ = 8;
    }
    else { s.releaseKick(right); kickPoseTicks_ = 8; }  // 0x37; the Kick frame's length is ours
    playSE("Kicked");
    releasedEnemy_ = heldEnemy_;
    heldEnemy_ = -1;
    carryCooldown_ = 16;
}

void LevelViewer::dropCarry() {
    if (heldEnemy_ >= 0 && heldEnemy_ < static_cast<int>(enemies_.size()) && enemies_[static_cast<size_t>(heldEnemy_)].held()) {
        Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
        if (s.frozen()) s.placeIce(s.x(), s.y(), s.x() >= player_.x());
        else s.releasePlace(s.x(), s.y());
    }
    heldEnemy_ = -1;
    if (heldBobomb_ >= 0 && heldBobomb_ < static_cast<int>(b3_.bobombs.size())) b3_.bobombs[static_cast<size_t>(heldBobomb_)].throwBomb(0, 0);
    heldBobomb_ = -1;
    if (heldPow_ >= 0 && heldPow_ < static_cast<int>(b3_.powBlocks.size())) b3_.powBlocks[static_cast<size_t>(heldPow_)].throwBlock(0, 0, false);  // dropped: no slam (PowBlock.h)
    heldPow_ = -1;
    if (heldPSwitch_ >= 0 && heldPSwitch_ < static_cast<int>(pSwitches_.size())) pSwitches_[static_cast<size_t>(heldPSwitch_)].release(0, 0);
    heldPSwitch_ = -1;
    if (heldLight_ >= 0 && heldLight_ < static_cast<int>(b3_.lightBlocks.size())) b3_.lightBlocks[static_cast<size_t>(heldLight_)].release(0, 0);
    heldLight_ = -1;
}

void LevelViewer::updateCarry() {
    if (kickPoseTicks_ > 0) --kickPoseTicks_;
    if (carryCooldown_ > 0) --carryCooldown_;
    if (heldEnemy_ < 0) return;
    if (heldEnemy_ >= static_cast<int>(enemies_.size())) { heldEnemy_ = -1; return; }
    if (!enemies_[static_cast<size_t>(heldEnemy_)].held()) {
        // The ice block melted in his hands (Enemy::tick thaw lets go): the enemy turns away from him and he does not touch
        // it for the same 16 ticks as a let-go shell, so it cannot hurt him at once [ours].
        Enemy& t = enemies_[static_cast<size_t>(heldEnemy_)];
        if (!t.frozen() && t.state() != Enemy::State::Gone && t.state() != Enemy::State::KnockedAway) {
            t.iceThawToward(t.x() >= player_.x(), true);
            releasedEnemy_ = heldEnemy_;
            carryCooldown_ = 16;
        }
        heldEnemy_ = -1;
        return;
    }
    if (!canCarry()) { releaseCarry(); return; }
    Enemy& s = enemies_[static_cast<size_t>(heldEnemy_)];
    if (s.frozen()) {
        const float holdY = player_.y() - (player_.big() && !player_.crouching() ? 6.0f : 2.0f);
        s.holdIce(player_.x() + player_.facing() * (player_.halfWidth() + s.solidHalfWidth() - 2.0f), holdY);
    } else {
        float holdX, holdY;
        carryAnchor(holdX, holdY);  // FUN_005e6600 every tick [C]
        s.hold(holdX, holdY);
    }
    for (Enemy& e : enemies_) {  // a held shell knocks out an enemy it touches and breaks too [guess: SMW rule]
        if (&e == &s || e.state() == Enemy::State::Gone || e.state() == Enemy::State::KnockedAway || e.state() == Enemy::State::Squashed) continue;
        if (std::fabs(e.x() - s.x()) < e.halfWidth() + s.solidHalfWidth() && e.y() > s.y() - s.solidHeight() && e.y() - e.height() < s.y()) {
            if (s.frozen()) iceBreaks(s.x(), s.y() - s.solidHeight() * 0.5f);
            e.knockAway(s.x());
            s.knockAway(e.x());
            heldEnemy_ = -1;
            awardKill(100);
            playSE("Kicked");
            break;
        }
    }
}

bool LevelViewer::abilitiesRestricted() const {
    std::optional<int> f = ability::read(mainStage_.raw);
    if (!f) f = ability::read(level_.raw);
    // A level saved by us now carries the key (documentForSave): its old default value is not a restriction either.
    return f && *f != ability::defaultFlags(styleWallJump_) && *f != ability::defaultFlags(!styleWallJump_) &&
           *f != ability::legacyDefaultFlags(styleWallJump_) && *f != ability::legacyDefaultFlags(!styleWallJump_);
}

// What a stage without the key plays with: 0 for an original level, the pre-Beta 6 default for ours (AbilityFlag.h).
int LevelViewer::stageDefaultFlags() const {
    const Level& main = stage_ != 0 ? mainStage_ : level_;
    return main.legacyAbilityDefault ? ability::legacyDefaultFlags(styleWallJump_) : ability::defaultFlags(styleWallJump_);
}

int LevelViewer::airSpinLimit() const {
    const auto& raw = stage_ != 0 && !level_.raw.contains("MVRAirSpins") ? mainStage_.raw : level_.raw;
    const auto it = raw.find("MVRAirSpins");
    return it != raw.end() && it->is_number_integer() && *it >= 1 && *it <= 3 ? it->get<int>() : 1;
}

void LevelViewer::applyAbilities() {
    std::optional<int> f = ability::read(level_.raw);
    if (!f && stage_ != 0) f = ability::read(mainStage_.raw);  // a sub-stage without the key: the main stage's (ours) [I]
    abilityFlags_ = f.value_or(stageDefaultFlags()) | bonusAbility_;  // + a Shop card (ours)
    // Wall slide / jump: the bit, and a Mario sheet newer than the first generation (v7.8 FUN_0068e9e0 / FUN_0068e8e0:
    // FUN_00505250(0x40) && vfunc+0x4d4 (= ThemeSettings MarioSpriteVersion) > 1). Confirmed. The GameConfig
    // "WallJump" option (ours) can still turn it off.
    player_.setWallJump(wallJumpOption_ && !hasAbility(ability::NoSlide) && hasAbility(ability::WallJump) && marioSpriteVersion_ > 1);
    player_.setHighWaterJump(hasAbility(ability::HighJumpOutOfWater));
    player_.setSlopeSlide(hasAbility(ability::SlopeSlide) && !hasAbility(ability::NoSlide));
    player_.setSwimExpert(hasAbility(ability::SwimExpert));
}

bool LevelViewer::alwaysRunActive() const { return alwaysRun_ && !hasAbility(ability::NoAccel); }

PlayerInput LevelViewer::abilityInput(PlayerInput in) const {
    // AutoWalk: the forward button reads pressed and the back one released (Player::vfunction5; forward = right, the
    // controller's mirrored flag +0x128 is not modelled [I]). The original skips it in states 0x2a / 0x2b / 0x32
    // (not decoded); here it only runs in normal play, never in the goal walk or a freeze.
    if (hasAbility(ability::AutoWalk)) { in.right = true; in.left = false; }
    if (hasAbility(ability::NoJump)) in.jump = false;  // buttons 4 and 8 read 0 [C]; that this includes swim strokes [I]
    if (hasAbility(ability::AutoAccel)) in.run = true;
    if (hasAbility(ability::NoAccel)) in.run = false;  // checked after AutoAccel, so it wins [C]
    return in;
}

}  // namespace mvr
