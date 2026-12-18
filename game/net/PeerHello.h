#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <algorithm>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace mvr {

enum class PeerPlatform : uint8_t { Unknown, Windows, Linux, Mac, Android, IOS, ThreeDS, WiiU, Wii, Switch };
constexpr PeerPlatform localPlatform() {
#if defined(__3DS__)
    return PeerPlatform::ThreeDS;
#elif defined(__WIIU__)
    return PeerPlatform::WiiU;
#elif defined(__WII__)
    return PeerPlatform::Wii;
#elif defined(__SWITCH__)
    return PeerPlatform::Switch;
#elif defined(__ANDROID__)
    return PeerPlatform::Android;
#elif defined(_WIN32)
    return PeerPlatform::Windows;
#elif defined(__APPLE__) && TARGET_OS_IPHONE
    return PeerPlatform::IOS;
#elif defined(__APPLE__)
    return PeerPlatform::Mac;
#elif defined(__linux__)
    return PeerPlatform::Linux;
#else
    return PeerPlatform::Unknown;
#endif
}
constexpr const char* platformLabel(PeerPlatform p) {
    constexpr const char* labels[]={"Other","Windows","Linux","macOS","Android","iOS","Nintendo 3DS","Wii U","Wii","Switch"};
    return labels[p<=PeerPlatform::Switch ? static_cast<unsigned>(p) : 0];
}

// Exchange over an authenticated transport before starting PeerInputs. Fingerprints
// cover the resolved level tree, physics/build settings and required pack versions.
// Platforms are display metadata and never confer permissions.
struct PeerHello {
    using Digest = std::array<uint8_t,32>;
    using Packet = std::array<uint8_t,107>;
    enum Status { Ready, BadProtocol, WrongSession, WrongLevel, WrongRules, WrongPacks };
    uint8_t slot;
    uint32_t session, seed;
    Digest level, rules, packs;
    PeerPlatform device = localPlatform();

    Packet packet() const {
        Packet out{1,slot,static_cast<uint8_t>(device)};
        for (unsigned i=0;i<4;++i) {
            out[3+i]=static_cast<uint8_t>(session>>(8*i));
            out[7+i]=static_cast<uint8_t>(seed>>(8*i));
        }
        std::copy(level.begin(),level.end(),out.begin()+11);
        std::copy(rules.begin(),rules.end(),out.begin()+43);
        std::copy(packs.begin(),packs.end(),out.begin()+75);
        return out;
    }

    Status check(const uint8_t* bytes, std::size_t n, PeerPlatform& remote) const {
        remote=PeerPlatform::Unknown;
        if (!bytes || n!=Packet{}.size() || bytes[0]!=1 || bytes[1]!=1-slot ||
            bytes[2]>static_cast<uint8_t>(PeerPlatform::Switch)) return BadProtocol;
        const auto expected=packet();
        if (!std::equal(expected.begin()+3,expected.begin()+11,bytes+3)) return WrongSession;
        if (!std::equal(level.begin(),level.end(),bytes+11)) return WrongLevel;
        if (!std::equal(rules.begin(),rules.end(),bytes+43)) return WrongRules;
        if (!std::equal(packs.begin(),packs.end(),bytes+75)) return WrongPacks;
        remote=static_cast<PeerPlatform>(bytes[2]);
        return Ready;
    }
};
} // namespace mvr
