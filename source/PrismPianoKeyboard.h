#pragma once
#include "PrismEQ.h"
namespace prismEq::keyboard
{
// Equal temperament with A4=440 Hz. Include partial keys at graph boundaries.
inline double noteNumber(double hz) noexcept { return 69.0 + 12.0 * std::log2(hz / 440.0); }
inline double frequency(double note) noexcept { return 440.0 * std::exp2((note - 69.0) / 12.0); }
inline int nearest(double hz) noexcept { return static_cast<int>(std::lround(noteNumber(std::clamp(hz, static_cast<double>(minHz), static_cast<double>(maxHz))))); }
// Snap only manual graph edits, not automation or the modulation signal.
inline float snapFrequency(float hz,double rate) noexcept
{
    const double limit=frequencyLimit(rate);
    if (limit<=minHz) return static_cast<float>(limit);
    const int low=static_cast<int>(std::ceil(noteNumber(minHz)));
    const int high=static_cast<int>(std::floor(noteNumber(limit)));
    if (high<low) return std::clamp(hz,minHz,static_cast<float>(limit));
    return static_cast<float>(frequency(std::clamp(nearest(hz),low,high)));
}
inline bool black(int note) noexcept { const int pc = (note % 12 + 12) % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
inline int first() noexcept { return nearest(minHz); }
inline int last() noexcept { return nearest(maxHz); }
inline float edge(double note) noexcept
{
    static const double low = noteNumber(minHz), span = noteNumber(maxHz) - low;
    return static_cast<float>(std::clamp((note - low) / span, 0.0, 1.0));
}
}
