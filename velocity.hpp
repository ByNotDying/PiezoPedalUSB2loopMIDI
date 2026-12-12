#pragma once
#include "trigger.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

struct Hit {
    unsigned velocity = 0; // zero means no event
    float peak = 0;
};

struct VelocityConfig {
    unsigned window_ms = 3; // zero preserves the original immediate fixed mode
    unsigned fixed = 110;
    unsigned minimum = 15;
    float full_db = -12;
};

inline float amplitude_db(float amplitude) {
    return 20.f * std::log10(std::max(amplitude, 0.000001f));
}

inline float effective_full_db(float threshold_db, float full_db) {
    return std::max(threshold_db + 3.f, full_db);
}

inline unsigned peak_velocity(float peak, float threshold, const VelocityConfig& c) {
    const float lo = amplitude_db(threshold);
    const float hi = effective_full_db(lo, c.full_db);
    const float fraction = std::clamp((amplitude_db(peak) - lo) / (hi - lo), 0.f, 1.f);
    const unsigned minimum = std::clamp(c.minimum, 1u, 127u);
    return std::clamp(static_cast<unsigned>(std::lround(minimum + (127u - minimum) * fraction)), 1u, 127u);
}

// Preserve original detector and cooldown timing. Track a bounded peak only
// after an accepted onset, even if the window spans multiple audio packets.
class VelocityTrigger {
    Trigger trigger_;
    unsigned rate_;
    uint64_t remaining_ = 0;
    float peak_ = 0, threshold_ = 0;
    VelocityConfig config_{};
public:
    explicit VelocityTrigger(unsigned rate) : trigger_(rate), rate_(rate) {}
    Hit sample(float magnitude, float threshold, unsigned cooldown_ms, const VelocityConfig& config) {
        bool onset = trigger_.sample(magnitude, threshold, cooldown_ms);
        if (remaining_) {
            peak_ = std::max(peak_, magnitude);
            if (--remaining_ == 0) return {peak_velocity(peak_, threshold_, config_), peak_};
            return {};
        }
        if (!onset) return {};
        if (!config.window_ms) return {std::clamp(config.fixed, 1u, 127u), magnitude};
        // Window cannot overlap the next accepted onset. The original detector
        // uses sample-count cooldown; collect at most that many samples total.
        const uint64_t window = std::max<uint64_t>(1, uint64_t(rate_) * std::min(config.window_ms, cooldown_ms) / 1000);
        peak_ = magnitude;
        threshold_ = threshold;
        config_ = config;
        remaining_ = window - 1;
        if (!remaining_) return {peak_velocity(peak_, threshold_, config_), peak_};
        return {};
    }
    void discontinuity() {
        remaining_ = 0; // never send a partially measured hit across lost audio
        trigger_.discontinuity();
    }
};
