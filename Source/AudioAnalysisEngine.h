#pragma once
#include "BeatDetectionEngine.h"
#include "ChordDetectionEngine.h"
#include "KeyDetectionEngine.h"
#include <complex>
namespace dsp {
using Complex = std::complex<double>;
constexpr double pi = 3.141592653589793;
inline void fft(std::vector<Complex> &x) {
    int n = int(x.size());
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n / 2;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(x[i], x[j]);
    }
    for (int size = 2; size <= n; size *= 2) {
        auto step = std::polar(1., -2 * pi / size);
        for (int j = 0; j < n; j += size) {
            Complex phase = 1;
            for (int k = j; k < j + size / 2; k++) {
                auto odd = x[k + size / 2] * phase;
                x[k + size / 2] = x[k] - odd;
                x[k] += odd;
                phase *= step;
            }
        }
    }
}
struct Frame {
    Profile chroma{};
    int bass = -1;
};
inline Frame spectrum(const Audio &a, double time, bool high) {
    int stride = std::max(1, int(a.rate / 11025));
    double rate = double(a.rate) / stride;
    int count = high ? 4096 : 2048, n = count * 2;
    std::vector<Complex> x(n);
    for (int i = 0; i < count; i++) {
        auto pos = int64_t(time * a.rate) + (i - count / 2) * stride;
        if (pos < 0 || 2 * (pos + stride) > int64_t(a.stereo.size()))
            continue;
        double sum = 0;
        for (int j = 0; j < stride; j++)
            sum += a.stereo[2 * (pos + j)] + a.stereo[2 * (pos + j) + 1];
        x[i] = sum * (.5 - .5 * cos(2 * pi * i / count)) / (2 * stride);
    }
    fft(x);
    Frame f;
    double peak = 0;
    std::array<double, 128> strength{};
    for (int i = 2; i < n / 2 - 1 && i * rate / n < 1650; i++) {
        double l = abs(x[i - 1]), v = abs(x[i]), r = abs(x[i + 1]);
        if (v <= l || v < r || v < count * .0003)
            continue;
        double hz = (i + .5 * (l - r) / (l + r - 2 * v)) * rate / n;
        double pitch = 69 + 12 * log2(hz / 440);
        int note = int(round(pitch));
        if (note < 28 || note > 96)
            continue;
        double weight = v * exp(-3 * (pitch - note) * (pitch - note));
        strength[note] = std::max(strength[note], weight);
        peak = std::max(peak, weight);
    }
    for (int m = 28; m <= 96; m++) {
        double w = strength[m];
        if (w <= peak * .105)
            continue;
        if (m <= 59 && f.bass < 0 && w > peak * .27)
            f.bass = m % 12;
        if (high)
            w = std::max(0., w - .32 * strength[m - 12] - .19 * strength[m - 19]);
        f.chroma[m % 12] += sqrt(w / (peak + 1e-12)) * (m > 78 ? .65 : 1);
    }
    return f;
}
inline Project analyse(const Audio &a, bool high, const std::atomic<bool> &cancel) {
    Project p;
    p.length = a.length();
    detectBeat(a, p);
    double hop = high ? .08 : .16;
    std::vector<Frame> frames;
    Profile total{};
    for (double t = hop / 2; t < p.length + hop / 2; t += hop) {
        if (cancel)
            return {};
        auto f = spectrum(a, t, high);
        for (int i = 0; i < 12; i++)
            total[i] += f.chroma[i];
        frames.push_back(f);
    }
    // Attenuate a near-continuous pitch (drone or sustained lead).
    if (high && p.length >= 12) {
        for (int pitch = 0; pitch < 12; pitch++) {
            std::vector<double> values;
            for (auto &f : frames)
                values.push_back(f.chroma[pitch]);
            auto q = values.begin() + values.size() / 8;
            std::nth_element(values.begin(), q, values.end());
            if (*q > .3)
                for (auto &f : frames) {
                    double remove = std::min(f.chroma[pitch], *q * .88);
                    f.chroma[pitch] -= remove;
                    total[pitch] -= remove;
                }
        }
    }
    p.key = detectKey(total);
    for (int j = 0; j < int(frames.size()); j++) {
        Profile smooth{}, votes{};
        int span = high ? 2 : 1;
        for (int k = std::max(0, j - span); k <= std::min(int(frames.size()) - 1, j + span); k++) {
            auto &f = frames[k];
            int w = span + 1 - abs(k - j);
            for (int i = 0; i < 12; i++)
                smooth[i] += w * f.chroma[i];
            if (f.bass >= 0)
                votes[f.bass] += w;
        }
        auto b = std::max_element(votes.begin(), votes.end());
        ChordBlock c = classify(smooth, *b > 0 ? int(b - votes.begin()) : -1);
        c.start = j * hop;
        c.end = std::min(p.length, (j + 1) * hop);
        if (c.end <= c.start)
            break;
        if (!p.chords.empty() && p.chords.back().label() == c.label())
            p.chords.back().end = c.end;
        else
            p.chords.push_back(c);
    }
    for (size_t i = 1; i + 1 < p.chords.size();) {
        auto &c = p.chords[i];
        if (c.end - c.start < .205) {
            p.chords[i - 1].end = c.end;
            p.chords.erase(p.chords.begin() + i);
            if (p.chords[i - 1].label() == p.chords[i].label()) {
                p.chords[i - 1].end = p.chords[i].end;
                p.chords.erase(p.chords.begin() + i);
            }
        } else
            i++;
    }
    // Recover a short attack before the full chord becomes identifiable.
    // Require immediate audio and at least two matching pitches in the first frame.
    if (p.chords.size() >= 2 && p.chords.front().root < 0 && p.chords[1].start <= .241) {
        auto &first = p.chords[1];
        const auto &x = frames.front().chroma;
        int matches = 0;
        for (int n : types[first.type].intervals)
            matches += x[(first.root + n) % 12] > .25;
        double energy = 0;
        auto count = std::min(a.stereo.size(), size_t(a.rate / 50)); // stereo, first 10 ms
        for (size_t i = 0; i < count; ++i)
            energy += a.stereo[i] * a.stereo[i];
        if (matches >= 2 && energy > count * 1e-6) {
            first.start = 0;
            p.chords.erase(p.chords.begin());
        }
    }
    return p;
}
} // namespace dsp
