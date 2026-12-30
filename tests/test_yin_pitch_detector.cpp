// SPDX-License-Identifier: GPL-3.0-only
#include "../src/YinPitchDetector.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

static std::vector<float> tone(float hz, float sr, int n, bool harmonics = false) {
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const float p = 6.28318530718f * hz * i / sr;
        x[static_cast<std::size_t>(i)] = 0.55f * std::sin(p);
        if (harmonics) {
            x[static_cast<std::size_t>(i)] += 0.25f * std::sin(2*p + 0.2f);
            x[static_cast<std::size_t>(i)] += 0.12f * std::sin(3*p + 0.4f);
        }
    }
    return x;
}

int main() {
    constexpr float sr = 48000.0f;
    guitar_arp::YinPitchDetector detector;
    for (float hz : {82.41f, 110.0f, 146.83f, 220.0f, 329.63f, 440.0f, 659.25f}) {
        auto x = tone(hz, sr, 4096, true);
        const auto p = detector.detect(x.data(), x.size(), sr);
        assert(p.valid);
        assert(std::fabs(p.frequencyHz - hz) / hz < 0.015f);
        assert(p.confidence >= 0.80f);
    }

    auto silence = std::vector<float>(4096, 0.0f);
    assert(!detector.detect(silence.data(), silence.size(), sr).valid);

    std::mt19937 rng(1234);
    std::uniform_real_distribution<float> noise(-0.2f, 0.2f);
    for (auto& v : silence) v = noise(rng);
    assert(!detector.detect(silence.data(), silence.size(), sr).valid);

    auto transient = std::vector<float>(4096, 0.0f);
    transient[100] = 1.0f;
    assert(!detector.detect(transient.data(), transient.size(), sr).valid);

    assert(!detector.detect(nullptr, 4096, sr).valid);
    assert(!detector.detect(silence.data(), silence.size(), 0.0f).valid);

    // Low E guitar string: exercise the lower end of the search range.
    auto lowE = tone(82.41f, sr, 4096);
    const auto low = detector.detect(lowE.data(), lowE.size(), sr, 70.0f, 500.0f);
    assert(low.valid && std::fabs(low.frequencyHz - 82.41f) < 1.5f);

    std::cout << "YinPitchDetector tests passed\n";
}
