// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace guitar_arp {

// Allocation-free monophonic YIN-style fundamental estimator.
// Call on a recent, windowed mono frame (typically 2048-4096 samples).
struct PitchEstimate {
    float frequencyHz = 0.0f;
    float confidence = 0.0f;
    bool valid = false;
};

class YinPitchDetector {
public:
    explicit YinPitchDetector(float threshold = 0.15f,
                              float minimumRms = 0.003f,
                              float minimumConfidence = 0.80f)
        : threshold_(clamp(threshold, 0.05f, 0.5f)),
          minimumRms_(std::max(0.0f, minimumRms)),
          minimumConfidence_(clamp(minimumConfidence, 0.0f, 1.0f)) {}

    PitchEstimate detect(const float* samples, std::size_t count,
                         float sampleRate, float minHz = 55.0f,
                         float maxHz = 1100.0f) const {
        PitchEstimate result;
        if (!samples || count < 32 || !std::isfinite(sampleRate) ||
            sampleRate <= 0.0f || minHz <= 0.0f || maxHz <= minHz)
            return result;

        double energy = 0.0;
        for (std::size_t i = 0; i < count; ++i) {
            if (!std::isfinite(samples[i])) return result;
            energy += static_cast<double>(samples[i]) * samples[i];
        }
        const float rms = static_cast<float>(std::sqrt(energy / count));
        if (rms < minimumRms_) return result;

        const int minLag = std::max(2, static_cast<int>(sampleRate / maxHz));
        const int maxLag = std::min(static_cast<int>(count / 2),
                                    static_cast<int>(sampleRate / minHz));
        if (maxLag <= minLag + 2) return result;

        // Difference function and cumulative mean normalized difference.
        // Fixed-size stack storage avoids heap activity in the audio thread.
        constexpr int kMaxLag = 4096;
        if (maxLag >= kMaxLag) return result;
        float cmnd[kMaxLag] = {};
        cmnd[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau <= maxLag; ++tau) {
            double diff = 0.0;
            const std::size_t limit = count - static_cast<std::size_t>(tau);
            for (std::size_t i = 0; i < limit; ++i) {
                const double delta = static_cast<double>(samples[i]) - samples[i + tau];
                diff += delta * delta;
            }
            running += diff;
            cmnd[tau] = running > 0.0
                ? static_cast<float>(diff * tau / running) : 1.0f;
        }

        int candidate = -1;
        for (int tau = minLag; tau <= maxLag; ++tau) {
            if (cmnd[tau] < threshold_) {
                while (tau + 1 <= maxLag && cmnd[tau + 1] < cmnd[tau])
                    ++tau;
                candidate = tau;
                break;
            }
        }
        if (candidate < 0) {
            float best = std::numeric_limits<float>::max();
            for (int tau = minLag; tau <= maxLag; ++tau) {
                if (cmnd[tau] < best) { best = cmnd[tau]; candidate = tau; }
            }
            if (candidate < 0 || best > 0.35f) return result;
        }

        float refined = static_cast<float>(candidate);
        if (candidate > minLag && candidate < maxLag) {
            const float a = cmnd[candidate - 1];
            const float b = cmnd[candidate];
            const float c = cmnd[candidate + 1];
            const float denom = a - 2.0f * b + c;
            if (std::fabs(denom) > 1.0e-9f)
                refined += 0.5f * (a - c) / denom;
        }
        if (refined <= 0.0f) return result;

        result.frequencyHz = sampleRate / refined;
        result.confidence = clamp(1.0f - cmnd[candidate], 0.0f, 1.0f);
        result.valid = result.frequencyHz >= minHz &&
                       result.frequencyHz <= maxHz &&
                       result.confidence >= minimumConfidence_;
        if (!result.valid) result.frequencyHz = 0.0f;
        return result;
    }

private:
    static float clamp(float x, float lo, float hi) {
        return std::max(lo, std::min(hi, x));
    }
    float threshold_;
    float minimumRms_;
    float minimumConfidence_;
};

} // namespace guitar_arp
