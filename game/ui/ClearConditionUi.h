#pragma once
// How the clear conditions look (ours, 1.0; rules in game/levels/ClearCondition.h), in the kit look: the HUD pills (icon +
// "37/50", or a check that turns into an X the moment a keep-up goal breaks), the stage intro card ("Collect 50 coins!"),
// the "not met" banner at a goal, and the STAGE CLEAR rows ("50 / 50 coins").
#include <string>
#include <vector>
#include "engine/ui/Kit.h"
#include "game/levels/ClearCondition.h"

struct SDL_Renderer;

namespace mvr::clearui {

enum class State { Going, Met, Failed };

kit::Icon iconFor(clearcond::Type t);
State state(const clearcond::Condition& c, const clearcond::Progress& p, const clearcond::Live& live);
// The pill's text: "37/50" for counted kinds, "120s" for time, "" for the rest (their check / X says it).
std::string counterText(const clearcond::Condition& c, const clearcond::Progress& p, const clearcond::Live& live);

// HUD: one pill per condition, centred on cx, top at y (kit units, inside kit::begin / end).
void drawHud(SDL_Renderer* r, const std::vector<clearcond::Condition>& list, const clearcond::Progress& p,
             const clearcond::Live& live, float cx, float y);
// Stage intro: a card listing the conditions in words with their icons, bottom edge at `bottom`; alpha 0..1.
void drawIntroCard(SDL_Renderer* r, const std::vector<clearcond::Condition>& list, float cx, float bottom, float alpha);
// That card's size in kit units (the intro lays it out beside or above the ability cartridges).
float introCardWidth(const std::vector<clearcond::Condition>& list);
float introCardHeight(const std::vector<clearcond::Condition>& list);
// The "not met" banner (MM2): a danger-coloured pill with the words, centred at (cx, cy); alpha 0..1.
void drawNotMet(SDL_Renderer* r, const std::string& text, float cx, float cy, float alpha);

// One STAGE CLEAR row: the goal in words and its result.
struct ResultRow {
    std::string label;  // "Collect 50 coins"
    std::string value;  // "50 / 50", "Yes"
    bool met = true;
};
ResultRow resultRow(const clearcond::Condition& c, const clearcond::Progress& p, const clearcond::Live& live);

}  // namespace mvr::clearui
