# What PC/user data the 2019 build (v5.22) reads, and why

Traced from the Ghidra decompile (`tools/api_users.py export/Mario2019/decomp <API>`). Addresses are v5.22 VAs.

| API | Function | Called from | What it's for | Verdict |
|---|---|---|---|---|
| `CreateToolhelp32Snapshot` + `Process32*` + `OpenProcess` | `0x00447b30` | `0x00452290`, which passes `"Mario.exe"` | Walks running processes for another `Mario.exe` that isn't itself → **single-instance check** (prevent running two copies) | Normal |
| `EnumWindows` | `0x00447af0` | `0x00452290` (same) | Finds the existing game window (likely to bring it to front) | Normal |
| `CreateToolhelp32Snapshot` (others) | `0x006ed6c0`, `0x007078b0`, `0x00707aa0` | OpenSSL (`dso_win32.c`, random seeding) | Library internals: OpenSSL gathers randomness and loads modules | Normal (library) |
| `GetComputerNameW`, `GetUserNameW` | `0x00447d60` | logging (`"Computer name: %ls"`), PC registration, `VerifyCode`, crash dumps | Identifies the PC for **PC registration** (ticket ↔ PC) and log headers | Privacy-relevant |
| `GetAdaptersInfo` | `0x004483a0` | same callers as above | Reads the **network card MAC address** (`%02X:…`), skipping virtual/Bluetooth/VPN adapters (VMware, VirtualBox, Bluetooth, RNDIS) so it picks the real hardware | Privacy-relevant (hardware ID) |
| `GetClipboardData` | `0x00447820` | `0x005cc4c0` (UI menu code) | Paste into text fields | Normal |

## Where the PC data went

- **Firebase `users/<id>/PCInfo/<n>`**: `Name` (computer name), `MAC`, `Active`, `Used`, `LastActiveDate`. One ticket could only be used on registered PCs.
- **Local log files** (`UserData/Log/*.log`) print computer name and MAC address. **Note:** shared copies of the game that include `UserData/Log` leak the previous owner's PC details. Several packages here do.
- **Crash dumps** (`Mario_FullMem_*.dmp`, written by `0x0042a130`) contain full process memory. One ships in the 0.1.0 package.

## Not found

No browser, password, cookie, Discord-token-file or crypto-wallet access. No keylogging. The keyboard APIs are standard input/MFC.
No reading of other programs' memory (the process scan only opens a handle with `PROCESS_TERMINATE`-level access `1` to check it exists, then closes it).

## Trivia

- The crash-dump function contains the string `HYEYOUNG`, probably a developer-specific special case (a Korean given name). Purpose unknown.
- The updater's delete list names unreleased internal tools: `Tools\Make24BitBmp`, `Tools\MakeMask`, `Tools\MarioSpriteEditor`, `Tools\TestSoundLoop`.
