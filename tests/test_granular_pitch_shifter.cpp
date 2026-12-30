// SPDX-License-Identifier: GPL-3.0-only
#include "../src/GranularPitchShifter.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

static float estimateHz(const std::vector<float>& x, int start, float sr) {
    int crossings = 0;
    for (int i = start + 1; i < static_cast<int>(x.size()); ++i)
        if (x[static_cast<std::size_t>(i-1)] <= 0.0f &&
            x[static_cast<std::size_t>(i)] > 0.0f) ++crossings;
    return crossings * sr / static_cast<float>(x.size() - start);
}

int main() {
    constexpr float sr = 48000.0f;
    constexpr int n = 48000;
    guitar_arp::GranularPitchShifter shifter;
    assert(shifter.prepare(sr, 40.0f));

    auto run = [&](float semitones, float inputHz) {
        shifter.reset();
        shifter.setSemitones(semitones);
        std::vector<float> output;
        output.reserve(n);
        for (int i = 0; i < n; ++i) {
            const float sample = 0.5f * std::sin(6.28318530718f * inputHz * i / sr);
            float l = 0.0f, r = 0.0f;
            shifter.process(sample, sample, l, r);
            assert(std::isfinite(l) && std::isfinite(r));
            assert(std::fabs(l-r) < 1.0e-6f);
            output.push_back(l);
        }
        // Ignore startup and estimate over the stable tail. Output duration
        // remains exactly n samples irrespective of pitch ratio.
        const float measured = estimateHz(output, n / 2, sr);
        const float expected = inputHz * std::pow(2.0f, semitones / 12.0f);
        assert(std::fabs(measured - expected) / expected < 0.04f);
    };

    run(12.0f, 220.0f);
    run(-12.0f, 440.0f);
    run(7.0f, 196.0f);

    shifter.setSemitones(99.0f);
    assert(shifter.semitones() == 12.0f);
    shifter.setSemitones(-99.0f);
    assert(shifter.semitones() == -12.0f);
    assert(!shifter.prepare(1000.0f));
    std::cout << "GranularPitchShifter tests passed\n";
}
