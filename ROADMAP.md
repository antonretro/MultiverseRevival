# Multiverse Revival roadmap

[Play Beta 9](https://github.com/antonretro/MultiverseRevival/releases/tag/v1.0-beta9) · [Milestones](https://github.com/antonretro/MultiverseRevival/milestones) · [Help wanted](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aopen+label%3A%22help+wanted%22) · [Report a bug](https://github.com/antonretro/MultiverseRevival/issues/new)

**Beta 9 — The Polish Pass is available.** The priority is making a complete play session reliable, from opening the game and finding a style to finishing a level with friends. These are targets. Release dates depend on testing.

## Issue board

Each column opens a live list. Choose a task below or use the column links to see what has changed.

| [Backlog](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aopen+label%3Abacklog) | [Planned](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aopen+label%3Aplanned) | [In Progress](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aopen+label%3A%22in+progress%22) | [Testing](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aopen+label%3Atesting) | [Completed](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aclosed+reason%3Acompleted) |
| --- | --- | --- | --- | --- |
| Ideas to evaluate | Accepted work waiting to start | Work underway | Changes that need checking | Verified fixes and features |

Maintainers can move an open issue by replacing its status label. Close verified work as completed. Keep proposals marked **under consideration** until there is a decision to build them.

## Proposed next improvements

- **Check and repair** from Options. Show missing or damaged files, download only the affected game files and leave personal levels, editable packs and saves alone. Keep recovery instructions available outside the game.
- **Theme coverage report** for creators. Show which sprites, audio and backgrounds are native, inherited or missing, with a way to preview a fallback before export.
- **Controller access to Workshop tools.** Bring ghost runs, world paths and track editing out of keyboard shortcuts. Prioritize undo and a clear save prompt.

These proposals build on the [SFMB roadmap](https://neoarc.github.io/wiki/sfmb_roadmap/) and [guides](https://neoarc.github.io/wiki/sfmb_betatest/). They are not release commitments.

## [Finishing Touches](https://github.com/antonretro/MultiverseRevival/milestone/1)

- Test [Windows and Android rooms on separate networks](https://github.com/antonretro/MultiverseRevival/issues/59) and [recover after a disconnect](https://github.com/antonretro/MultiverseRevival/issues/60).
- Measure [startup time](https://github.com/antonretro/MultiverseRevival/issues/61), [style picker lag](https://github.com/antonretro/MultiverseRevival/issues/18) and [frame pacing on Android TV and New 3DS](https://github.com/antonretro/MultiverseRevival/issues/62).
- Fix [panel docking](https://github.com/antonretro/MultiverseRevival/issues/20). Recheck [missing styles in online levels](https://github.com/antonretro/MultiverseRevival/issues/24) and [remaining Android reports](https://github.com/antonretro/MultiverseRevival/issues/53).

## [The Complete Experience](https://github.com/antonretro/MultiverseRevival/milestone/2)

- Verify [LAN discovery and spectators](https://github.com/antonretro/MultiverseRevival/issues/63) on separate devices. The [prototype](https://github.com/antonretro/MultiverseRevival/tree/e24a1198) is separate from the Beta 9 downloads.
- Check [older files](https://github.com/antonretro/MultiverseRevival/issues/64), [stage layers and collision](https://github.com/antonretro/MultiverseRevival/issues/65), [unfinished objects](https://github.com/antonretro/MultiverseRevival/issues/66) and [movement accuracy](https://github.com/antonretro/MultiverseRevival/issues/47).
- Review [style differences](https://github.com/antonretro/MultiverseRevival/issues/56), [HD object art](https://github.com/antonretro/MultiverseRevival/issues/15) and [first-run pack and costume prompts](https://github.com/antonretro/MultiverseRevival/issues/67).

## [1.0 — A New Beginning](https://github.com/antonretro/MultiverseRevival/milestone/3)

Use the [platform and upgrade checklist](https://github.com/antonretro/MultiverseRevival/issues/68) and [level and editor test matrix](https://github.com/antonretro/MultiverseRevival/issues/69) to make the release decision. Record which devices were tested, which stages were cleared and which cases remain unverified. Resolve crashes and save loss before shipping.

## [1.1 — Discover More](https://github.com/antonretro/MultiverseRevival/milestone/4)

Build a [Library for levels, enemies, styles and costumes](https://github.com/antonretro/MultiverseRevival/issues/49), connect it to the [Adventure Shop](https://github.com/antonretro/MultiverseRevival/issues/70) and improve the [enemy settings screen](https://github.com/antonretro/MultiverseRevival/issues/41). Keep community content free and credit its creators.

## [Future Updates](https://github.com/antonretro/MultiverseRevival/milestone/5)

These ideas are under consideration. None has a release commitment.

- [Play a level in a browser](https://github.com/antonretro/MultiverseRevival/issues/71), [evaluate HDR](https://github.com/antonretro/MultiverseRevival/issues/72) and [edit world map paths](https://github.com/antonretro/MultiverseRevival/issues/73).
- Explore [replay voting](https://github.com/antonretro/MultiverseRevival/issues/74), [playable characters](https://github.com/antonretro/MultiverseRevival/issues/75), [new mechanics](https://github.com/antonretro/MultiverseRevival/issues/76), [Bombshell Koopa](https://github.com/antonretro/MultiverseRevival/issues/51) and [per-style liquids](https://github.com/antonretro/MultiverseRevival/issues/50).
- Evaluate [offline style bundles](https://github.com/antonretro/MultiverseRevival/issues/57) and [menu transitions](https://github.com/antonretro/MultiverseRevival/issues/42).

## How to help

Start with a [good first issue](https://github.com/antonretro/MultiverseRevival/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22) or read [CONTRIBUTING.md](CONTRIBUTING.md). For Beta 9 reports, compare against the [released source](https://github.com/antonretro/MultiverseRevival/tree/v1.0-beta9). Include the build and platform, exact steps, expected result and actual result. Keep private room codes, network addresses and original game assets out of reports.

| Task | What to check |
| --- | --- |
| [First-run navigation #67](https://github.com/antonretro/MultiverseRevival/issues/67) | Use a controller to install a required style, skip a costume and return to the same stage. |
| [Sprite direction #3](https://github.com/antonretro/MultiverseRevival/issues/3) and [star orientation #4](https://github.com/antonretro/MultiverseRevival/issues/4) | Compare the visible art in motion. A passing movement test alone cannot confirm orientation. |
| [Hardware performance #62](https://github.com/antonretro/MultiverseRevival/issues/62) | Report the device, stage and frame times for a repeatable route. |
| [Legacy files #64](https://github.com/antonretro/MultiverseRevival/issues/64) | Work on a copy and compare the level before and after saving. |

## [Beta 9 — The Polish Pass](https://github.com/antonretro/MultiverseRevival/releases/tag/v1.0-beta9)

The welcome tour opens the style catalog. Both menu layouts keep all modes. Desktop players can import levels by dropping files. Private rooms support rematch voting and recovery after a disconnect. The next checks include physical devices and Windows–Android play across networks.

## [Beta 8 — Play Together](https://github.com/antonretro/MultiverseRevival/milestone/6)

The following checks support the completed issues. Please reopen a report with reproduction steps if the behavior returns.

| Report | Evidence |
| --- | --- |
| [Android editor crash #58](https://github.com/antonretro/MultiverseRevival/issues/58) | The reporter confirmed that opening styles no longer crashed after upgrading to Beta 8. |
| [Ice and Clock #9](https://github.com/antonretro/MultiverseRevival/issues/9) | [Contact tests](https://github.com/antonretro/MultiverseRevival/blob/v1.0-beta8/tests/contact_test.cpp#L516-L550) distinguish a floating ice block from an enemy stopped in place. |
| [Fish collision #30](https://github.com/antonretro/MultiverseRevival/issues/30) | [Swimming and leaping cases](https://github.com/antonretro/MultiverseRevival/blob/v1.0-beta8/tests/batch1_objects_test.cpp#L350-L394) cover corners, pockets and launch direction. |
| [One-way walls #34](https://github.com/antonretro/MultiverseRevival/issues/34) | [Impact and landing fix](https://github.com/antonretro/MultiverseRevival/commit/d4cbc699) checks a single bump and stable floor contact. |
| [Stacked walkers #37](https://github.com/antonretro/MultiverseRevival/issues/37) | [Mixed walker tests](https://github.com/antonretro/MultiverseRevival/blob/v1.0-beta8/tests/contact_test.cpp#L1358-L1389) check that walkers separate at walls without crossing. |
| [Play menu headers #43](https://github.com/antonretro/MultiverseRevival/issues/43) | [Stage Pack and Challenge headers](https://github.com/antonretro/MultiverseRevival/commit/3d403f82) were compared with Adventure. |
| [Style groups #44](https://github.com/antonretro/MultiverseRevival/issues/44) | [The picker](https://github.com/antonretro/MultiverseRevival/commit/af132756) separates built-in, fan-made and experimental styles while preserving saved IDs. |
| [Ability guide #45](https://github.com/antonretro/MultiverseRevival/issues/45) | [The pause guide](https://github.com/antonretro/MultiverseRevival/commit/5b291c9f) covers 18 cards on three pages and highlights active cards. |
| [Button hints #46](https://github.com/antonretro/MultiverseRevival/issues/46) | [The Controls setting](https://github.com/antonretro/MultiverseRevival/commit/b1d3acc9) was exercised through all four options with a virtual controller. |
