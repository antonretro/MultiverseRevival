# Modals: inventory and kit status (1.0)

Anthony (2026-11-30): "the level pause menu and those other modals, can we update them all please".

Goal for every modal: the D1 menu kit (`engine/ui/Kit.h`, shared shell `game/ui/MenuPane.h` `pane::Chrome`), Phosphor
icons (`kit::Icon`), the panel / button / gliding focus rim of the Options, Confirm and editor dialogs, readable at UI
scale 3.25 / 3.5 / 4 and at 400x240 (the kit's pixel mode), pad + keyboard + mouse + touch, default focus on the safe
choice. Per-style skin: the layout stays kit; the accent follows the style (`kit::setStyle`, `ScreenFlags::kitAccent`)
and a style that ships its own `UIElement.sprite` / `FontPP.sprite` (`AppContext::playSkin()`, docs/style_packs.md)
paints the in-level modals with its own panel art and font.

Shared input for every `MenuScreenBase` screen (`game/screens/AppInput.cpp`): pad A = confirm, B / Back = cancel, Start =
cancel on Pause (`ScreenFlags::startCancels`) else confirm; keyboard Enter / Z / Space confirm, Esc / X / Backspace cancel;
the on-screen touch buttons map the same way; mouse and touch (SDL turns touches into mouse events) go through each
screen's `event()` -> `menuPointer()` -> `pointer(x, y, click)`.

Status words: **kit** = already the new look, **old** = UiSkin / UiMenu bitmap look, **done here** = moved in this branch.

## In a level

| Modal | Code | Look | Pad / keys / mouse / touch | Default focus | Style skin |
|---|---|---|---|---|---|
| Pause menu (Continue, Restart Stage, Give up 1 life, Sound settings, Edit level, Go to Title; "Edit level" = Open in Editor, a Pencil button dimmed in a Challenge run) | `PauseMenu` game/states/MenuScreens.cpp; glue game/screens/Pause.cpp; opened by `AppContext::openPause` | **done here** (batch 1): `pane::Chrome` window "Paused" + Pause icon, 5 full-width kit buttons with Play / Reset / Skull / Sound / Home icons, gliding rim, Demo 2.1 hints on an Info line. Was: `drawWindow` "PAUSE" plate + UiMenu | all four; hover focuses, click / tap activates; Esc / B / Start resume | Continue | accent per style (Pause added to `kitAccent`); pack `UIElement` paints the window (Brown panel + Block "PAUSE" plate in the pack font) |
| Restart confirm "ARE YOU SURE TO RESTART ?!?" | `ConfirmDialog` MenuScreens.cpp; glue game/screens/Confirm.cpp (draws the pause behind it) | kit (D13): warning badge, Close / Check buttons, rim | all four; Back = No | No (safe) | accent per style; `playSkin()` gives the pixel font at 400x240 |
| Test-play pause (editor F5) | none: Editor.cpp `Mode::Playtest`, F5 / Esc end the test; a kit pill "back to editor" (Editor.cpp ~3222) | kit pill | keys; pad via the pill's label | n/a | no |
| Message Block / NPC / princess text | game/ui/MessageBox.cpp `drawMessageBox`; queued by `LevelViewer::drawLevelMessage` (LevelViewerBatch3.cpp) | in-world speech box: cream (SMB era) or dark box per `messageBoxStyle(gameTheme)`, FontPP, blinking ">" | a fresh Jump closes it (keys, pad, touch Jump); no mouse | n/a | yes, already per style. No pager exists: one string, one box (NPC text types out). Stays game art (not a kit menu) |
| Time up / Game over | `ResultBanner` MenuScreens.cpp; glue game/screens/Result.cpp | **done here**: the original black screen + the style's `Hud::drawBanner` art and timings stay (parity); after 0.75 s a kit "Continue" pill (Play icon, accent) fades in under it. Was: banner only, no hint | confirm / pad A / touch Jump skip; **click / tap now skips too**; auto-advance (180 / 360 frames, confirmed) | n/a (nothing to choose) | the style's own HUD banners (B2) + accent |
| Course clear tally | in the world: `LevelViewer::tallyGoalNow` | HUD / in-world | n/a | n/a | style HUD |
| Run summary (pack / adventure / tutorial clear, challenge over) | `RunSummaryScreen` game/states/PlayModeScreens.cpp; glue Summary.cpp | kit | all four | Continue | accent per style |

## Yes / no questions outside a level

| Modal | Code | Look | Input | Default focus | Style skin |
|---|---|---|---|---|---|
| Delete a save, tutorial offer, castle save | `AppContext::askYesNo` -> `ConfirmDialog`; glue game/screens/Ask.cpp | kit | all four | No | accent (`kitAccent`) |
| Quit game / delete level / overwrite / unsaved changes | **none exist**: the editor auto-saves (Editor.cpp ~471), imports overwrite with `fs::copy_file`, Exit on the title closes at once | n/a | n/a | n/a | n/a |

## Settings popups and prompts

| Modal | Code | Look | Input | Style skin |
|---|---|---|---|---|
| Options (tabs, rows) | game/states/OptionsScreen.cpp | kit (the reference) | all four, L / R tabs | accent |
| Key / pad rebind "Press a key..." | `ControlsScreen` MenuScreens.cpp | kit | all four; Esc / Back cancel | accent |
| Avatar painter | game/screens/Avatar.cpp -> the shared PixelArtEditor | **done here** (the kit painter above) | keys, mouse, touch, pad B / touch Back cancel | no |
| Name prompt (on-screen keyboard) | `NamePromptScreen` game/states/AvatarScreens.cpp; glue Name.cpp | old (`drawWindow`, plates) | keys type, pad + mouse on the keyboard | no |
| Icon picker | `AvatarPickScreen` AvatarScreens.cpp; glue PickIcon.cpp | old | pad, mouse | no |
| Profile (inline name edit) | `ProfileScreen` MenuScreens.cpp | old | keys, pad | no |
| Update, Server, Credits, Stage select, What's new | UpdateScreen.cpp, ServerScreen.cpp, MenuScreens.cpp, AdventureScreens.cpp | kit | all four | accent |

## Editor pop-ups

| Modal | Code | Look | Input |
|---|---|---|---|
| Text prompt (every `Editor::prompt` caller: Save as, level code, property / stage-setting fields incl. Title, F2 text, BGM name, song import path, clear-condition numbers, ribbon number fields) | `game/ui/TextPromptDialog` drawn by `Editor::drawPrompt`, input in `Mode::Prompt` | **done** (b6-kitdlg): kit window + header, text field with caret, Cancel / OK pills (OK = area-coloured primary) with Esc / Enter (or pad B / A) badges, the shared Back. Was: `edlook::window` + "Enter = OK  Esc = cancel" text | keys, **click / tap OK / Cancel** (on release), pad via the on-screen keyboard |
| Editor menu | Editor.cpp `Mode::Menu` ~3278 | old | mouse, keys; no pad |
| Stage settings | Editor.cpp ~3290 | old `drawPanel` | mouse, keys |
| Open list | Editor.cpp ~3294 (StageSelect inside the old dim) | kit list | keys only |
| Object list | Editor.cpp ~1761 | old | mouse, keys |
| Manage (enemy templates, pixel art, style) | Editor.cpp `drawManage` / `handleManageEvent` | **done here**: kit window + header, icon per row kind, focus ring, hover, scroll bar, footer keys kept inside. Was: old window, any click closed it | keys; **click / tap a row opens it**, wheel moves; outside click closes | first row |
| New pixel art (size chooser) | PixelArtEditor.cpp `drawSizing` / `sizingLayout` | **done here**: kit window, Width / Height rows with Minus / Plus, Cancel / Create. Was: title plate overlapping the panel, hint running out of the window | keys, mouse, touch, wheel steps the size | Width |
| Pixel-art painter (editor Pixel art, enemy template "Draw picture", avatar painter: one class) | PixelArtEditor.cpp `draw` | **done here**: one kit painter everywhere: header, canvas well + accent cursor, Phosphor tool buttons (Pencil / Eraser / Bucket / Eyedropper), rounded swatches with focus ring, R G B A sliders, Undo / Redo / Flip / Clear / Save / Cancel with icons (Undo / Redo dim when empty). Same rects, so clicks did not change. The avatar painter passes its menu offset (`setOrigin`) | keys, mouse, touch | canvas |
| Music / enemy-template pickers | MusicPicker.cpp, EditorEnemyTemplate.cpp | old | mixed |
| Costume picker, theme menu, inventory, property popover, context menu, F1 key sheet | EditorCostumes.cpp, EditorTheme.cpp, EditorInventory.cpp, EditorShell.cpp, EditorContext.cpp, EditorDock.cpp | kit (modern mode) | mouse, keys |

## Toasts

| Toast | Code | Look |
|---|---|---|
| Editor toasts with Undo | `kit::Toasts` (`Editor::toasts_`) | kit |
| Classic-mode / Theme-mode toast | `Editor::toast_` (Editor.cpp ~216, drawn ~3256 / ~3321) | old |
| Outside the editor | title icons answer with a kit toast | kit |

## Order of work

1. Pause menu (this branch, batch 1).
2. Time up / Game over: click / tap skip + kit hint pill (this branch, batch 1 too).
3. Name prompt, icon picker, profile.
4. Editor prompt, menu, stage settings, object list / manage, old toast.

Not done, for Anthony to decide (not invented here): quit / delete / unsaved-changes confirms and a multi-page Message
Block pager do not exist in the game today.
