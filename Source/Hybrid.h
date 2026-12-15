#pragma once
#include "ChordDetectionEngine.h"

// Use time occupancy instead of counting retriggers. A brief upper voice
// should not outweigh sustained inner voices or the actual low register.
inline ChordBlock fuse(const Project &notes, double t, Profile spectral, ChordBlock dsp) {
    double radius = .16, from = std::max(0., t - radius), to = std::min(notes.length, t + radius);
    if (to <= from)
        return dsp;
    auto it = std::lower_bound(notes.chords.begin(), notes.chords.end(), from,
                               [](const ChordBlock &c, double x) { return c.end <= x; });
    Profile held{}, low{};
    for (; it != notes.chords.end() && it->start < to; ++it) {
        const auto &v = it->custom;
        if (v.empty())
            continue;
        double w = (std::min(to, it->end) - std::max(from, it->start)) / (to - from);
        if (v.front() <= 57)
            low[v.front() % 12] += w;
        Profile frame{};
        for (int m : v)
            frame[m % 12] = std::max(frame[m % 12], m >= 78 ? .55 : 1.);
        for (int i = 0; i < 12; i++)
            held[i] += frame[i] * w;
    }
    auto b = std::max_element(low.begin(), low.end());
    int bass = *b >= .58 ? int(b - low.begin()) : dsp.bass;
    double peak = *std::max_element(spectral.begin(), spectral.end());
    if (peak <= 0)
        return {};
    int strong = 0;
    for (int i = 0; i < 12; i++) {
        spectral[i] /= peak;
        if (held[i] >= .45)
            ++strong;
    }
    if (strong < 2) {
        if (dsp.root < 0 && *b >= .72)
            dsp.bass = bass;
        return dsp;
    }
    Profile evidence{};
    for (int i = 0; i < 12; i++)
        evidence[i] = .74 * held[i] * held[i] + .26 * spectral[i];
    if (bass >= 0 && *b >= .58)
        evidence[bass] = std::max(evidence[bass], .65);
    auto c = classify(evidence, bass);
    if (c.root < 0) {
        if (*b >= .72)
            dsp.bass = bass;
        return dsp;
    }
    if (strong == 2 && dsp.root >= 0 && dsp.confidence > .65)
        return dsp;
    c.confidence = std::min(c.confidence, strong >= 3 ? .97 : .60);
    return c;
}
