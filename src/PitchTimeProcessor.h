// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "../third_party/signalsmith-stretch/signalsmith-stretch.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace guitar_arp {

// Adapter around Signalsmith Stretch. Configure/reset outside the audio
// callback. Its split-computation mode spreads spectral work over callbacks.
class PitchTimeProcessor {
public:
    bool prepare(float sampleRate, int /*maxBlockSize*/) {
        if (!std::isfinite(sampleRate) || sampleRate < 8000.0f)
            return false;
        sampleRate_ = sampleRate;
        stretch_.presetCheaper(2, sampleRate, true);
        prepared_ = stretch_.blockSamples() > 0 &&
                    stretch_.intervalSamples() > 0;
        return prepared_;
    }

    void reset() {
        if (prepared_) stretch_.reset();
    }

    void setSemitones(float semitones) {
        if (!std::isfinite(semitones)) semitones = 0.0f;
        semitones_ = std::max(-12.0f, std::min(12.0f, semitones));
        if (prepared_) stretch_.setTransposeSemitones(semitones_);
    }

    float semitones() const noexcept { return semitones_; }
    int inputLatency() const noexcept {
        return prepared_ ? stretch_.inputLatency() : 0;
    }
    int outputLatency() const noexcept {
        return prepared_ ? stretch_.outputLatency() : 0;
    }
    bool ready() const noexcept { return prepared_; }

    // Input and output must not alias. No project-owned buffers are allocated
    // here; Signalsmith's working storage is configured by prepare().
    bool process(const float* inputLeft, const float* inputRight, int samples,
                 float* outputLeft, float* outputRight) {
        if (!prepared_ || !inputLeft || !inputRight || !outputLeft ||
            !outputRight || samples <= 0)
            return false;
        std::array<const float*, 2> inputs{{inputLeft, inputRight}};
        std::array<float*, 2> outputs{{outputLeft, outputRight}};
        stretch_.process(inputs, samples, outputs, samples);
        return true;
    }

private:
    signalsmith::stretch::SignalsmithStretch<float> stretch_;
    float sampleRate_ = 0.0f;
    float semitones_ = 0.0f;
    bool prepared_ = false;
};

} // namespace guitar_arp
