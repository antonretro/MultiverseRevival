// Discord thread of each fan theme pack (from docs/THEMES_TO_DOWNLOAD.md; #110): the "needs this theme" modal offers the link.
#pragma once
#include <cctype>
#include <string>

namespace mvr {

inline std::string themeThreadLink(const std::string& theme) {
    struct Row { const char* name; const char* url; };
    static const Row kRows[] = {
        {"Construct SMB1", "https://discord.com/channels/927874561171677194/1428574043904282656"},
        {"Canvas", "https://discord.com/channels/927874561171677194/1435441630382526474"},
        {"SMBE", "https://discord.com/channels/927874561171677194/1416458580302893157"},
        {"DELTARUNE", "https://discord.com/channels/927874561171677194/1420765351750271036"},
        {"SMB2 (GG's Take)", "https://discord.com/channels/927874561171677194/1482857130624286930"},
        {"super mario bros. 3", "https://discord.com/channels/927874561171677194/1413294928171368548"},
        {"SMB_E32014", "https://discord.com/channels/927874561171677194/1426964287770853376"},
        {"SMW NES", "https://discord.com/channels/927874561171677194/1418711911238996018"},
        {"Deltarune (2nd one)", "https://discord.com/channels/927874561171677194/1435751740770353313"},
        {"LEVELUP", "https://discord.com/channels/927874561171677194/1503913378895101992"},
        {"SMB1 Classic", "https://discord.com/channels/927874561171677194/1507519220764774532"},
        {"Level UP Theme", "https://discord.com/channels/927874561171677194/1549939719817666651"},
        {"Space Better", "https://discord.com/channels/927874561171677194/1416239877405675540"},
        {"SRP", "https://discord.com/channels/927874561171677194/1416337140966756363"},
        {"EnemyReplacement", "https://discord.com/channels/927874561171677194/1417499841885372427"},
        {"AtR", "https://discord.com/channels/927874561171677194/1417878595493171200"},
        {"MARIO WONDER", "https://discord.com/channels/927874561171677194/1425182368439730326"},
        {"SMAS SMB1", "https://discord.com/channels/927874561171677194/1426890430787751936"},
        {"SMAS Construct", "https://discord.com/channels/927874561171677194/1428430087862091856"},
        {"SMA4R", "https://discord.com/channels/927874561171677194/1434106808271896717"},
        {"MLG", "https://discord.com/channels/927874561171677194/1447168375624171612"},
        {"Bixbycore SMB", "https://discord.com/channels/927874561171677194/1449418943696732302"},
        {"SMBWithShading", "https://discord.com/channels/927874561171677194/1457666880796889098"},
        {"SKULL", "https://discord.com/channels/927874561171677194/1467476342302969930"},
        {"NSMBR(2.1 v2)", "https://discord.com/channels/927874561171677194/1472302522734481661"},
        {"SMU", "https://discord.com/channels/927874561171677194/1472979629601198080"},
        {"CSMW BACKROOMS VER", "https://discord.com/channels/927874561171677194/1474491692060250162"},
        {"SMB Lost Levels", "https://discord.com/channels/927874561171677194/1474906191258980595"},
        {"SMB3(2.1)", "https://discord.com/channels/927874561171677194/1477092729220628520"},
        {"Edited Construct SMW", "https://discord.com/channels/927874561171677194/1498492091704017047"},
        {"Syobon No Action", "https://discord.com/channels/927874561171677194/1499253777495228621"},
        {"FSA (+ FSA Early Demo)", "https://discord.com/channels/927874561171677194/1499779006353117265"},
        {"NSMBWIII", "https://discord.com/channels/927874561171677194/1503948815013515417"},
        {"Forest r", "https://discord.com/channels/927874561171677194/1514362329142263869"},
        {"SMB2025", "https://discord.com/channels/927874561171677194/1518305699522809876"},
        {"So retro", "https://discord.com/channels/927874561171677194/1519236687366983801"},
        {"SMB3 REMAKE", "https://discord.com/channels/927874561171677194/1519422024412561508"},
        {"New Super Mario Bros. Wii", "https://discord.com/channels/927874561171677194/1520601150980620329"},
        {"SACT", "https://discord.com/channels/927874561171677194/1529530364958347436"},
        {"Mario '85", "https://discord.com/channels/927874561171677194/1538229417548193896"},
    };
    auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    const std::string want = lower(theme);
    for (const Row& r : kRows)
        if (lower(r.name) == want) return r.url;
    return {};
}

}  // namespace mvr
