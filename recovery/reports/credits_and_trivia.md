# Credits, versions and trivia (from strings and version resources)

## Versions (confirmed, from VS_VERSION_INFO)

| Build | FileVersion | Product | Notes |
|---|---|---|---|
| 2019 exe (in every "0.1.x / 5.22 / 7.8" package) | **5.22.0.4422** | SFMB / SFMB MapEditor | Unpatched exe *is* v5.22. The patcher turns it into 7.8. |
| Demo 2.1 | **8.3.2.101** ("SFMB v8.3 (r101) by neoarc") | SFMB | Newest engine we have |

Version-resource language is **0x0412, Korean**. The updater host `rhasya.iptime.org` uses ipTIME, a Korean router brand's dynamic DNS.
Taken together, the developer is very likely based in Korea (educated guess).

## People (from the Demo 2.1 credits strings; in-game layout order unknown)

- **neoarc**: developer ("Hi, I'm neoarc. Developer of this game.", "Presented by neoarc", "(c) neoarc").
- Project started **2016.06.17** ("since 2016.06.17"). Code name **Super fanmade Mario Bros.** (SFMB).
- Credit headings: Development · Engine & Game · Project Management · Supporters · DEMO2 Testers.
- Names: Mad Nyle, hyron, Johanna, GlitchyPSI, ProneSlone, Idiwit, BatteryShark, Toonn, Cloudz :3, Abacta, Hooked, DeepInside,
  SharkyTheGamingShark aka. JDFRG, Paperou, Pikachu Gamer, OrangeBucketGamer_, C_cat, Arkium, "Gaco=MarioStormZ=Cake=Toadlie=Ali".
- **"Someone who made 5.22/7.8 patcher"** appears in the official credits. The developer knew about the patcher and acknowledged it.
- 2019 package readme credits Minecraft Gamer 44 and Neoarcturus. `mine44` appears as a level creator.
- Inspired by: Super Mario Bros. 1/2/3, Super Mario World, Super Mario Maker 1/2.

## Hidden / developer-only content

| Finding | Build | Status |
|---|---|---|
| `--- TEST MENU ---`, `GameStateTest`, "0: Test stage" | both | Exists in code. How to open it is unknown. |
| "Horz God" / "Vert God" | both | Likely debug options (horizontal/vertical god/free-move). Unverified. |
| `GameStateUIDesign`, `GameStateShowcase`, `ThemeSettingForTestMode` | 2019 / demo | Developer tooling states |
| Anti-cheat: "[HACK] Hacking detected!", "User(%ls,%ls) tried hack memory", `NaProgramProtector` | 2019 | Memory-tamper detection reported to the server |
| `NyleLuigi` character (Luigi variant, with Raccoon form) | both | Probably a tribute to supporter **Mad Nyle** (guess) |
| `MarioSpriteEditor` | demo (referenced) | A 4th dev tool that is **not shipped** |
| Editor options marked "(Don't use)": "Special", "Top of screen", "Bottom of stage" | demo | Internal-only settings left visible in data |
| "Shaun the Sheep" | demo | Unexplained string. Context not checked yet. |
| Humour: "Crashed :P (But our developer is safe)", "Maybe successful! :P" | both | |
| Encrypted formats: "Neoarc's Json Encrypted", "Neoarc's Json LM Encrypted" | both / demo | Likely profile/cache files. Not decoded yet. |
| File format versions: Map v1.4 → **v2.4**, Sprite v1.3/2.0, UI v1.0, LocalCache v1.0 | 2019 → demo | |

## Character × power-up table (confirmed strings)

2019: Mario forms plus Luigi and Toad forms (Shell, Raccoon, Weird, Propeller, Frog, Hammer, Tanooki, Penguin, Ice, Cloud), and NyleLuigi:Raccoon.
Demo adds **Boomerang** and **Bubble** for everyone, and **Peach** (Shell, Raccoon, Hammer, Ice, Boomerang, Bubble).
