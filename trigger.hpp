#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Sample-based timing; no allocation, locks or OS calls in the detector.
class Trigger {
    unsigned rate_;
    uint64_t position_ = 0, last_ = 0, quiet_ = 0;
    bool fired_ = false, armed_ = true;
public:
    explicit Trigger(unsigned rate) : rate_(rate) {}
    bool sample(float magnitude, float threshold, unsigned cooldown_ms) {
        ++position_;
        const uint64_t cooldown = uint64_t(rate_) * cooldown_ms / 1000;
        const uint64_t quiet_needed = std::max<uint64_t>(1, rate_ * 2ULL / 1000);
        if (magnitude < threshold * 0.5f) {
            quiet_ = std::min(quiet_ + 1, quiet_needed);
            if (quiet_ >= quiet_needed) armed_ = true;
        } else {
            quiet_ = 0;
        }
        if (magnitude >= threshold && armed_ &&
            (!fired_ || position_ - last_ >= cooldown)) {
            last_ = position_;
            fired_ = true;
            armed_ = false;
            return true;
        }
        // A pulse arriving during the cooldown must not trigger later merely
        // because it lasts longer than the cooldown.
        if (magnitude >= threshold) armed_ = false;
        return false;
    }
    void discontinuity() { quiet_ = 0; armed_ = false; }
};
