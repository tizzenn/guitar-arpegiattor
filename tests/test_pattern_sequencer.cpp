// SPDX-License-Identifier: GPL-3.0-only
#include "../src/PatternSequencer.h"
#include <cassert>
#include <cstdint>
#include <iostream>

int main()
{
    using namespace guitar_arp;
    PatternSequencer seq;
    assert(seq.length() == 16);
    assert(!seq.setLength(0));
    assert(!seq.setLength(33));
    assert(seq.setLength(4));

    PatternStep a;
    a.degree = 2; a.octave = 1; a.probability = 100; a.ratchets = 3; a.gate = 75;
    PatternStep b;
    b.degree = -1; b.probability = 0;
    PatternStep c;
    c.degree = 4; c.probability = 100;
    PatternStep d;
    d.degree = 7; d.probability = 100;
    assert(seq.setStep(0, a));
    assert(seq.setStep(1, b));
    assert(seq.setStep(2, c));
    assert(seq.setStep(3, d));
    assert(!seq.setStep(32, a));

    const auto f0 = seq.eventAt(0, PatternDirection::Forward);
    const auto f1 = seq.eventAt(1, PatternDirection::Forward);
    assert(f0.patternIndex == 0 && f0.fires);
    assert(f0.degree == 2 && f0.octave == 1 && f0.ratchets == 3 && f0.gate == 75);
    assert(f1.patternIndex == 1 && !f1.fires);

    assert(seq.eventAt(0, PatternDirection::Reverse).patternIndex == 3);
    assert(seq.eventAt(1, PatternDirection::Reverse).patternIndex == 2);
    assert(seq.eventAt(0, PatternDirection::PingPong).patternIndex == 0);
    assert(seq.eventAt(1, PatternDirection::PingPong).patternIndex == 1);
    assert(seq.eventAt(2, PatternDirection::PingPong).patternIndex == 2);
    assert(seq.eventAt(3, PatternDirection::PingPong).patternIndex == 3);
    assert(seq.eventAt(4, PatternDirection::PingPong).patternIndex == 2);
    assert(seq.eventAt(5, PatternDirection::PingPong).patternIndex == 1);

    // Random traversal and probability rolls must be deterministic.
    bool randomVisited[4] = {false, false, false, false};
    for (std::uint64_t i = 0; i < 128; ++i) {
        const auto x = seq.eventAt(i, PatternDirection::Random, 12345);
        const auto y = seq.eventAt(i, PatternDirection::Random, 12345);
        assert(x.patternIndex == y.patternIndex);
        assert(x.fires == y.fires);
        assert(x.patternIndex >= 0 && x.patternIndex < seq.length());
        randomVisited[x.patternIndex] = true;
    }
    assert(randomVisited[0] || randomVisited[1] || randomVisited[2] || randomVisited[3]);

    // Probability and ratchet/gate values are clamped at the API boundary.
    PatternStep clamped;
    clamped.probability = 255; clamped.ratchets = 255; clamped.gate = 0;
    assert(seq.setStep(0, clamped));
    const auto safe = seq.step(0);
    assert(safe.probability == 100 && safe.ratchets == 4 && safe.gate == 1);

    std::cout << "PatternSequencer tests passed\n";
    return 0;
}
