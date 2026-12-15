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

// Recover only literal, simultaneous pitches throughout an unclassified span.
// Keep this after smoothing so it cannot change adjacent chord decisions.
inline void recoverInterval(ChordBlock &gap, const Project &notes, const Audio &audio) {
    if (gap.root >= 0 || !gap.custom.empty() || gap.end - gap.start < .15)
        return;
    auto it = std::lower_bound(notes.chords.begin(), notes.chords.end(), gap.start,
        [](const ChordBlock &c, double t) { return c.end <= t; });
    // The bass lane owns the low register. Avoid isolated high overtones.
    constexpr int first = 48, limit = 78;
    std::array<double, limit - first> duration{};
    for (; it != notes.chords.end() && it->start < gap.end; ++it) {
        const double overlap = std::min(it->end, gap.end) - std::max(it->start, gap.start);
        for (int n : it->custom)
            if (n >= first && n < limit) duration[n-first] += overlap;
    }
    Notes pair;
    std::array<bool, 12> seen{};
    for (int n = first; n < limit; ++n) {
        if (duration[n-first] + 1e-7 < gap.end - gap.start) continue;
        if (seen[n % 12]) continue;
        seen[n % 12] = true;
        if (pair.size() == 2) return;
        pair.push_back(n);
    }
    if (pair.size() != 2) return;
    // A held neural estimate can bridge a silent hop. Preserve those rests.
    const auto end = std::min(audio.stereo.size(), size_t(std::llround(gap.end * audio.rate))*2);
    const auto stride = size_t(std::max(1, audio.rate / 25))*2;
    auto pos = size_t(std::llround(gap.start * audio.rate))*2;
    if (pos >= end) return;
    for (; pos < end; pos += stride)
        if (std::none_of(audio.stereo.begin()+pos, audio.stereo.begin()+std::min(pos+stride,end),
                         [](float sample) { return std::abs(sample) > .00001f; }))
            return;
    gap.custom = std::move(pair);
}
