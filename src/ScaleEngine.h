// ScaleEngine.h
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>
#include <cstddef>

namespace guitar_arp {

enum class Scale : int {
    Major = 0,
    NaturalMinor,
    HarmonicMinor,
    MelodicMinor,
    MajorPentatonic,
    MinorPentatonic,
    Blues,
    Ionian,
    Dorian,
    Phrygian,
    Lydian,
    Mixolydian,
    Aeolian,
    Locrian,
    Count
};

inline constexpr std::array<std::array<int, 7>, static_cast<std::size_t>(Scale::Count)> kScaleIntervals{{
    {{0, 2, 4, 5, 7, 9, 11}}, // Major
    {{0, 2, 3, 5, 7, 8, 10}}, // Natural minor
    {{0, 2, 3, 5, 7, 8, 11}}, // Harmonic minor
    {{0, 2, 3, 5, 7, 9, 11}}, // Melodic minor (ascending)
    {{0, 2, 4, 7, 9, 9, 9}}, // Major pentatonic; entries after degree 4 unused
    {{0, 3, 5, 7, 10, 10, 10}}, // Minor pentatonic
    {{0, 3, 5, 6, 7, 10, 10}}, // Blues
    {{0, 2, 4, 5, 7, 9, 11}}, // Ionian
    {{0, 2, 3, 5, 7, 9, 10}}, // Dorian
    {{0, 1, 3, 5, 7, 8, 10}}, // Phrygian
    {{0, 2, 4, 6, 7, 9, 11}}, // Lydian
    {{0, 2, 4, 5, 7, 9, 10}}, // Mixolydian
    {{0, 2, 3, 5, 7, 8, 10}}, // Aeolian
    {{0, 1, 3, 5, 6, 8, 10}}  // Locrian
}};

inline constexpr std::array<int, static_cast<std::size_t>(Scale::Count)> kScaleSizes{{
    7, 7, 7, 7, 5, 5, 6, 7, 7, 7, 7, 7, 7, 7
}};

// Returns a semitone offset from the tonic. Negative and extended degrees
// wrap through octaves; this function is deterministic and allocation-free.
inline int degreeToSemitones(Scale scale, int degree) noexcept
{
    const int scaleIndex = static_cast<int>(scale);
    if (scaleIndex < 0 || scaleIndex >= static_cast<int>(Scale::Count))
        return 0;

    const int count = kScaleSizes[static_cast<std::size_t>(scaleIndex)];
    int octave = degree / count;
    int index = degree % count;
    if (index < 0) {
        index += count;
        --octave;
    }
    return octave * 12 + kScaleIntervals[static_cast<std::size_t>(scaleIndex)][static_cast<std::size_t>(index)];
}

inline int rootAndDegreeToMidi(int rootPitchClass, int scaleIndex, int degree, int baseOctave) noexcept
{
    const int root = ((rootPitchClass % 12) + 12) % 12;
    const auto scale = (scaleIndex >= 0 && scaleIndex < static_cast<int>(Scale::Count))
                           ? static_cast<Scale>(scaleIndex) : Scale::Major;
    return 12 * (baseOctave + 1) + root + degreeToSemitones(scale, degree);
}

} // namespace guitar_arp
