// PatternSequencer.h
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>
#include <cstdint>

namespace guitar_arp {

constexpr int kMaxPatternSteps = 32;

enum class PatternDirection : int {
    Forward = 0,
    Reverse,
    PingPong,
    Random
};

struct PatternStep {
    bool enabled = true;
    std::int8_t degree = 0;       // Scale degree offset from the detected/root note.
    std::int8_t octave = 0;       // Additional octave displacement.
    std::uint8_t probability = 100; // 0..100 percent.
    std::uint8_t ratchets = 1;    // 1..4 evenly spaced repeats per step.
    std::uint8_t gate = 90;       // 1..100 percent of each ratchet interval.
};

struct StepEvent {
    int patternIndex = 0;
    int degree = 0;
    int octave = 0;
    int ratchets = 1;
    int gate = 90;
    bool fires = false;
};

class PatternSequencer {
public:
    PatternSequencer() noexcept
    {
        for (auto& step : steps_)
            step = PatternStep{};
    }

    bool setLength(int length) noexcept
    {
        if (length < 1 || length > kMaxPatternSteps)
            return false;
        length_ = length;
        return true;
    }

    int length() const noexcept { return length_; }

    bool setStep(int index, const PatternStep& step) noexcept
    {
        if (index < 0 || index >= kMaxPatternSteps)
            return false;
        PatternStep safe = step;
        if (safe.probability > 100) safe.probability = 100;
        if (safe.ratchets < 1) safe.ratchets = 1;
        if (safe.ratchets > 4) safe.ratchets = 4;
        if (safe.gate < 1) safe.gate = 1;
        if (safe.gate > 100) safe.gate = 100;
        steps_[static_cast<std::size_t>(index)] = safe;
        return true;
    }

    const PatternStep& step(int index) const noexcept
    {
        static const PatternStep disabled{};
        if (index < 0 || index >= kMaxPatternSteps)
            return disabled;
        return steps_[static_cast<std::size_t>(index)];
    }

    // Maps an absolute, monotonically increasing transport step to a pattern
    // cell. Random direction and probability are reproducible for a given seed.
    StepEvent eventAt(std::uint64_t absoluteStep, PatternDirection direction,
                      std::uint32_t seed = 0x47524150u) const noexcept
    {
        const std::uint64_t cycle = absoluteStep / static_cast<std::uint64_t>(length_);
        const int position = static_cast<int>(absoluteStep % static_cast<std::uint64_t>(length_));
        int index = position;

        switch (direction) {
            case PatternDirection::Reverse:
                index = length_ - 1 - position;
                break;
            case PatternDirection::PingPong:
                if (length_ > 1) {
                    const int period = 2 * length_ - 2;
                    const int phase = static_cast<int>(absoluteStep % static_cast<std::uint64_t>(period));
                    index = phase < length_ ? phase : period - phase;
                }
                break;
            case PatternDirection::Random:
                index = static_cast<int>(mix32(seed ^ static_cast<std::uint32_t>(cycle)) %
                                         static_cast<std::uint32_t>(length_));
                break;
            case PatternDirection::Forward:
            default:
                break;
        }

        const PatternStep& selected = steps_[static_cast<std::size_t>(index)];
        const std::uint32_t roll = mix32(seed ^ static_cast<std::uint32_t>(absoluteStep) ^ 0x9e3779b9u) % 100u;
        StepEvent event;
        event.patternIndex = index;
        event.degree = selected.degree;
        event.octave = selected.octave;
        event.ratchets = selected.ratchets;
        event.gate = selected.gate;
        event.fires = selected.enabled && roll < selected.probability;
        return event;
    }

private:
    static std::uint32_t mix32(std::uint32_t x) noexcept
    {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    std::array<PatternStep, kMaxPatternSteps> steps_{};
    int length_ = 16;
};

} // namespace guitar_arp
