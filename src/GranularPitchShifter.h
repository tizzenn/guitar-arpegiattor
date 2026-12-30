// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace guitar_arp {

// Two-head, Hann-windowed delay-line pitch shifter.
// Configure outside the audio callback; process() performs no allocation.
// It changes pitch while preserving the number of output samples. This is a
// lightweight real-time building block, not a phase-vocoder quality claim.
class GranularPitchShifter {
public:
    bool prepare(float sampleRate, float grainMs = 40.0f) {
        if (!std::isfinite(sampleRate) || sampleRate < 8000.0f ||
            !std::isfinite(grainMs) || grainMs < 10.0f || grainMs > 100.0f)
            return false;
        sampleRate_ = sampleRate;
        grainSamples_ = std::max(64, static_cast<int>(sampleRate * grainMs * 0.001f));
        minDelay_ = std::max(8, static_cast<int>(sampleRate * 0.008f));
        ringSize_ = minDelay_ + grainSamples_ + 8;
        left_.assign(static_cast<std::size_t>(ringSize_), 0.0f);
        right_.assign(static_cast<std::size_t>(ringSize_), 0.0f);
        write_ = 0;
        phase_[0] = 0.0f;
        phase_[1] = 0.5f;
        return true;
    }

    void reset() noexcept {
        std::fill(left_.begin(), left_.end(), 0.0f);
        std::fill(right_.begin(), right_.end(), 0.0f);
        write_ = 0;
        phase_[0] = 0.0f;
        phase_[1] = 0.5f;
    }

    void setSemitones(float semitones) noexcept {
        if (!std::isfinite(semitones)) semitones = 0.0f;
        semitones_ = std::max(-12.0f, std::min(12.0f, semitones));
        ratio_ = std::pow(2.0f, semitones_ / 12.0f);
        phaseStep_ = std::fabs(1.0f - ratio_) /
                     static_cast<float>(std::max(1, grainSamples_));
    }

    float semitones() const noexcept { return semitones_; }

    void process(float inL, float inR, float& outL, float& outR) noexcept {
        if (ringSize_ <= 0) { outL = inL; outR = inR; return; }
        left_[static_cast<std::size_t>(write_)] = inL;
        right_[static_cast<std::size_t>(write_)] = inR;

        if (std::fabs(semitones_) < 0.001f) {
            outL = inL;
            outR = inR;
        } else {
            float sumL = 0.0f, sumR = 0.0f, weightSum = 0.0f;
            for (int head = 0; head < 2; ++head) {
                const float p = phase_[head];
                const float window = 0.5f - 0.5f * std::cos(6.28318530718f * p);
                const float delay = ratio_ > 1.0f
                    ? static_cast<float>(minDelay_) + (1.0f - p) * grainSamples_
                    : static_cast<float>(minDelay_) + p * grainSamples_;
                const float position = static_cast<float>(write_) - delay;
                const float l = readInterpolated(left_, position);
                const float r = readInterpolated(right_, position);
                sumL += l * window;
                sumR += r * window;
                weightSum += window;

                phase_[head] += phaseStep_;
                if (phase_[head] >= 1.0f) phase_[head] -= 1.0f;
            }
            const float norm = weightSum > 1.0e-6f ? 1.0f / weightSum : 0.0f;
            outL = sumL * norm;
            outR = sumR * norm;
        }

        if (++write_ >= ringSize_) write_ = 0;
    }

private:
    float readInterpolated(const std::vector<float>& buffer, float position) const noexcept {
        while (position < 0.0f) position += static_cast<float>(ringSize_);
        while (position >= ringSize_) position -= static_cast<float>(ringSize_);
        const int i0 = static_cast<int>(position);
        const int i1 = (i0 + 1) % ringSize_;
        const float frac = position - static_cast<float>(i0);
        return buffer[static_cast<std::size_t>(i0)] * (1.0f - frac) +
               buffer[static_cast<std::size_t>(i1)] * frac;
    }

    float sampleRate_ = 0.0f;
    float semitones_ = 0.0f;
    float ratio_ = 1.0f;
    float phaseStep_ = 0.0f;
    int grainSamples_ = 0;
    int minDelay_ = 0;
    int ringSize_ = 0;
    int write_ = 0;
    float phase_[2] = {0.0f, 0.5f};
    std::vector<float> left_, right_;
};

} // namespace guitar_arp
