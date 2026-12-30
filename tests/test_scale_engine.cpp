// SPDX-License-Identifier: GPL-3.0-only
#include "../src/ScaleEngine.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace guitar_arp;
    assert(degreeToSemitones(Scale::Major, 0) == 0);
    assert(degreeToSemitones(Scale::Major, 1) == 2);
    assert(degreeToSemitones(Scale::Major, 7) == 12);
    assert(degreeToSemitones(Scale::Major, -1) == -1);
    assert(degreeToSemitones(Scale::NaturalMinor, 2) == 3);
    assert(degreeToSemitones(Scale::HarmonicMinor, 6) == 11);
    assert(degreeToSemitones(Scale::MajorPentatonic, 4) == 9);
    assert(degreeToSemitones(Scale::MinorPentatonic, 4) == 10);
    assert(degreeToSemitones(Scale::Blues, 3) == 6);

    for (int root = 0; root < 12; ++root) {
        for (int scale = 0; scale < static_cast<int>(Scale::Count); ++scale) {
            for (int degree = -21; degree <= 21; ++degree) {
                const int midi = rootAndDegreeToMidi(root, scale, degree, 4);
                assert(midi >= 0 && midi <= 127);
            }
        }
    }
    assert(rootAndDegreeToMidi(9, static_cast<int>(Scale::Major), 0, 4) == 69);
    std::cout << "ScaleEngine tests passed\n";
    return 0;
}
