#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "game/levels/ClearReplay.h"

namespace mvr {

// Two-player input stream for an already authenticated channel. Each peer sends
// the oldest unacknowledged frames until the other side confirms receipt.
class PeerInputs {
public:
    static constexpr unsigned window = 16;
    // version, sender, session, level fingerprint, first frame, next expected, count, masks
    using Packet = std::array<uint8_t, 19 + window + 2>; // 16 bubble bits follow the input masks
    PeerInputs(bool second, uint32_t session, uint32_t level)
        : slot_(second), session_(session), level_(level) {}

    bool queue(const PlayerInput& input, bool bubble = false) {
        if (sent_ == UINT32_MAX || sent_ - acknowledged_ >= window || sent_ - played_ >= window) return false;
        localBubble_[sent_ % window] = bubble;
        local_[sent_++ % window] = inputMask(input) | (input.spin ? 128 : 0);
        return true;
    }

    Packet packet() const {
        Packet p{};
        p[0] = 2;
        p[1] = slot_;
        put(p, 2, session_);
        put(p, 6, level_);
        put(p, 10, acknowledged_);
        put(p, 14, received_);
        p[18] = static_cast<uint8_t>(sent_ - acknowledged_);
        for (unsigned i = 0; i < p[18]; ++i) {
            const auto index = (acknowledged_+i) % window;
            p[19+i] = local_[index];
            if (localBubble_[index]) p[19+window+i/8] |= 1u << (i%8);
        }
        return p;
    }

    bool receive(const uint8_t* p, std::size_t size) {
        if (!p || size != Packet{}.size() || p[0] != 2 || p[1] != 1-slot_ ||
            get(p, 2) != session_ || get(p, 6) != level_) return false;
        const uint32_t first = get(p, 10), ack = get(p, 14), count = p[18];
        if (count > window || first > received_ || count > UINT32_MAX-first || ack > sent_) return false;
        const uint32_t end = first + count;
        if (end > played_ && end - played_ > window) return false;
        if (ack > acknowledged_) acknowledged_ = ack;
        // Never overwrite an accepted input, even if an older packet arrives late.
        while (received_ < end) {
            const auto i = received_ - first;
            remote_[received_ % window] = p[19+i];
            remoteBubble_[received_ % window] = (p[19+window+i/8] & (1u << (i%8))) != 0;
            ++received_;
        }
        return true;
    }

    bool next(std::array<PlayerInput, 2>& inputs, std::array<bool,2>& bubbles) {
        if (played_ >= sent_ || played_ >= received_) return false;
        inputs[slot_] = decode(local_[played_ % window]);
        inputs[1-slot_] = decode(remote_[played_ % window]);
        bubbles[slot_] = localBubble_[played_ % window];
        bubbles[1-slot_] = remoteBubble_[played_ % window];
        ++played_;
        return true;
    }

private:
    static PlayerInput decode(uint8_t m) {
        PlayerInput in = inputFromMask(m);
        in.spin = (m & 128) != 0;
        return in;
    }
    static void put(Packet& p, unsigned offset, uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) p[offset+i] = static_cast<uint8_t>(value >> (8*i));
    }
    static uint32_t get(const uint8_t* p, unsigned offset) {
        uint32_t value = 0;
        for (unsigned i = 0; i < 4; ++i) value |= uint32_t(p[offset+i]) << (8*i);
        return value;
    }
    uint8_t slot_;
    uint32_t session_, level_, sent_ = 0, acknowledged_ = 0, received_ = 0, played_ = 0;
    std::array<uint8_t, window> local_{}, remote_{};
    std::array<bool, window> localBubble_{}, remoteBubble_{};
};
}  // namespace mvr
