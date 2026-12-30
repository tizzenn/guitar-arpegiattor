// SPDX-License-Identifier: GPL-3.0-only
#include "../src/PitchTimeProcessor.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

static float estimateHz(const std::vector<float>& x, int start, float sr) {
    int crossings = 0;
    for (int i = start + 1; i < static_cast<int>(x.size()); ++i)
        if (x[static_cast<std::size_t>(i - 1)] <= 0.0f &&
            x[static_cast<std::size_t>(i)] > 0.0f) ++crossings;
    return crossings * sr / static_cast<float>(x.size() - start);
}

static void testShift(float semitones, float inputHz) {
    constexpr float sr = 48000.0f;
    constexpr int total = 96000;
    constexpr int block = 256;
    guitar_arp::PitchTimeProcessor processor;
    assert(processor.prepare(sr, block));
    processor.setSemitones(semitones);

    std::vector<float> output, outputRight;
    output.reserve(total);
    outputRight.reserve(total);
    std::array<float, block> inL{}, inR{}, outL{}, outR{};
    int absolute = 0;
    while (absolute < total) {
        const int count = std::min(block, total - absolute);
        for (int i = 0; i < count; ++i) {
            const float sample = 0.5f * std::sin(
                6.28318530718f * inputHz * static_cast<float>(absolute + i) / sr);
            inL[static_cast<std::size_t>(i)] = sample;
            inR[static_cast<std::size_t>(i)] = sample;
        }
        assert(processor.process(inL.data(), inR.data(), count,
                                 outL.data(), outR.data()));
        for (int i = 0; i < count; ++i) {
            assert(std::isfinite(outL[static_cast<std::size_t>(i)]));
            assert(std::isfinite(outR[static_cast<std::size_t>(i)]));
            output.push_back(outL[static_cast<std::size_t>(i)]);
            outputRight.push_back(outR[static_cast<std::size_t>(i)]);
        }
        absolute += count;
    }

    const int discard = std::min(total / 2,
        processor.inputLatency() + processor.outputLatency() + 1024);
    const float measured = estimateHz(output, discard, sr);
    const float measuredRight = estimateHz(outputRight, discard, sr);
    const float expected = inputHz * std::pow(2.0f, semitones / 12.0f);
    assert(std::fabs(measured - expected) / expected < 0.015f);
    assert(std::fabs(measuredRight - expected) / expected < 0.015f);
    assert(static_cast<int>(output.size()) == total &&
           static_cast<int>(outputRight.size()) == total);
}

int main() {
    testShift(12.0f, 220.0f);
    testShift(-12.0f, 440.0f);
    testShift(7.0f, 196.0f);

    guitar_arp::PitchTimeProcessor processor;
    assert(!processor.prepare(1000.0f, 128));
    processor.setSemitones(99.0f);
    assert(processor.semitones() == 12.0f);
    processor.setSemitones(-99.0f);
    assert(processor.semitones() == -12.0f);

    std::cout << "PitchTimeProcessor tests passed\n";
}
