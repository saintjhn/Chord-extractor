#pragma once
#include "BeatDetectionEngine.h"
#include "ChordDetectionEngine.h"
#include "KeyDetectionEngine.h"
#include <complex>
#include "Hybrid.h"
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
    bool low = false;
    int lowMidi = -1;
    double subPeak = 0;
    int subMidi = -1;
    bool silent = false;
};
inline Frame spectrum(const Audio &a, double time, bool high, double tuning = 0, Complex *votes = nullptr) {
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
    // Inspect both channels independently. A mono sum can cancel in antiphase.
    if (high) {
        const auto center = int64_t(std::llround(time * a.rate));
        const int half = a.rate / 25;
        if (half && center >= half && 2*(center+half) <= int64_t(a.stereo.size()))
            f.silent = std::all_of(a.stereo.begin()+2*(center-half), a.stereo.begin()+2*(center+half),
                                   [](float v) { return std::abs(v) < 1e-6f; });
    }
    double peak = 0;
    double strongest = 0;
    if (votes)
        for (int i = int(180*n/rate); i < n/2 && i*rate/n < 1200; ++i)
            strongest = std::max(strongest, abs(x[i]));
    std::array<double, 128> strength{};
    for (int i = 2; i < n / 2 - 1 && i * rate / n < 1650; i++) {
        double l = abs(x[i - 1]), v = abs(x[i]), r = abs(x[i + 1]);
        if (v <= l || v < r || v < count * .0003)
            continue;
        double hz = (i + .5 * (l - r) / (l + r - 2 * v)) * rate / n;
        double pitch = 69 + 12 * log2(hz / 440);
        if (votes && strongest > 0 && hz >= 180 && hz < 1200 && v >= strongest*.25)
            *votes += std::polar(v / strongest, 2*pi*pitch);
        pitch -= tuning;
        int note = int(round(pitch));
        if (note < 28 || note > 96)
            continue;
        double weight = v * exp(-3 * (pitch - note) * (pitch - note));
        strength[note] = std::max(strength[note], weight);
        peak = std::max(peak, weight);
    }
    for (int m = 28; m <= 96; m++) {
        double w = strength[m];
        if (m < 48 && w > peak * .055 && w > f.subPeak) {
            f.subMidi = m;
            f.subPeak = w;
        }
        if (w <= peak * .105)
            continue;
        if (m <= 59 && f.bass < 0 && w > peak * .27) {
            f.lowMidi = m;
            f.bass = m % 12;
            f.low = m <= 50;
        }
        if (high)
            w = std::max(0., w - .32 * strength[m - 12] - .19 * strength[m - 19]);
        f.chroma[m % 12] += sqrt(w / (peak + 1e-12)) * (m > 78 ? .65 : 1);
    }
    return f;
}
// Keep neural note boundaries in source seconds. Require spectral support
// for brief attacks and the register where guitar and bass commonly overlap.
inline std::vector<LeadNote> lowerVoice(const Project &notes, const std::vector<Frame> &frames, double hop) {
    std::vector<LeadNote> line;
    for (const auto &f : notes.chords) {
        if (f.custom.empty()) continue;
        int n = f.custom.front();
        if (n < 21 || n > 52) continue;
        if (!line.empty() && line.back().pitch == n && f.start <= line.back().end + .000001)
            line.back().end = f.end;
        else
            line.push_back({f.start, f.end, n});
    }
    // A sub-55 ms lower transient must not retrigger a note held underneath.
    std::vector<LeadNote> continuous;
    for (const auto &n : line) {
        if (n.end-n.start < .055) continue;
        if (!continuous.empty() && continuous.back().pitch == n.pitch &&
            n.start-continuous.back().end < .055) {
            double covered = continuous.back().end;
            auto it = std::lower_bound(notes.chords.begin(), notes.chords.end(), covered,
                [](const ChordBlock &c,double t){ return c.end <= t; });
            for (; it != notes.chords.end() && covered < n.start; ++it) {
                if (it->start > covered || !std::binary_search(it->custom.begin(),it->custom.end(),n.pitch))
                    break;
                covered = it->end;
            }
            if (covered >= n.start) {
                continuous.back().end = n.end;
                continue;
            }
        }
        continuous.push_back(n);
    }
    // Never let a held prediction bridge a confirmed silent hop.
    line.clear();
    for (auto n : continuous) {
        for (size_t j = size_t(n.start/hop); j < frames.size() && j*hop < n.end; ++j) {
            if (!frames[j].silent) continue;
            if (j*hop > n.start) line.push_back({n.start,j*hop,n.pitch});
            n.start = (j+1)*hop;
        }
        if (n.start < n.end) line.push_back(n);
    }
    line.erase(std::remove_if(line.begin(), line.end(), [&](const LeadNote &n) {
        const double duration = n.end - n.start;
        if (duration < .055) return true;
        if (duration >= .145 && n.pitch < 48) return false;
        int seen = 0, matches = 0;
        for (size_t j = size_t(n.start/hop); j < frames.size() && (j+.5)*hop < n.end; ++j) {
            if ((j+.5)*hop < n.start) continue;
            ++seen;
            if (frames[j].lowMidi == n.pitch) ++matches;
        }
        return !matches || matches * 2 < seen;
    }), line.end());
    // A weak fundamental can be masked by its octave. Only restore short
    // attacks inside existing rests, never overwrite a transcribed note.
    std::vector<LeadNote> result;
    size_t j = 0;
    auto recoverBefore = [&](const LeadNote &next) {
        const double left = result.empty() ? 0 : result.back().end;
        while (j < frames.size() && j*hop < left) ++j;
        while (j < frames.size() && (j+.5)*hop < next.start) {
            const size_t start = j;
            const int pitch = frames[j].silent ? -1 : frames[j].subMidi;
            ++j;
            if (pitch < 0) continue;
            while (j < frames.size() && (j+.5)*hop < next.start && !frames[j].silent && frames[j].subMidi == pitch) ++j;
            const double a = start*hop, b = std::min(next.start,j*hop);
            if (j-start < 2 || b-a < .11 || b-a > .32 || pitch == next.pitch ||
                (start && frames[start-1].subMidi == pitch)) continue;
            auto it = std::lower_bound(notes.chords.begin(),notes.chords.end(),a,
                [](const ChordBlock &c,double t){return c.end<=t;});
            double support = 0;
            for (; it != notes.chords.end() && it->start < b; ++it)
                if (std::binary_search(it->custom.begin(),it->custom.end(),pitch+12))
                    support += std::min(b,it->end)-std::max(a,it->start);
            if (support >= .065) result.push_back({a,b,pitch});
        }
    };
    for (const auto &next : line) {
        recoverBefore(next);
        result.push_back(next);
    }
    recoverBefore({notes.length, notes.length, -1});
    return result;
}
// Estimate a single offset in semitones from a bounded sample of the recording.
inline double estimateTuning(const Audio &a, const std::atomic<bool> &cancel) {
    constexpr int probes = 12;
    Complex direction{};
    int supported = 0;
    for (int i = 0; i < probes && !cancel; ++i) {
        Complex votes{};
        spectrum(a, a.length()*(i+.5)/probes, true, 0, &votes);
        const double magnitude = abs(votes);
        if (magnitude < 1.4) continue;
        direction += votes / magnitude;
        ++supported;
    }
    if (supported < 6 || abs(direction) < .85*supported) return 0;
    const double offset = arg(direction)/(2*pi);
    return std::abs(offset) >= .08 && std::abs(offset) <= .40 ? offset : 0;
}
inline Project analyse(const Audio &a, bool high, const std::atomic<bool> &cancel, std::atomic<int> *progress = nullptr, const Project *notes = nullptr) {
    Project p;
    p.length = a.length();
    p.hybrid = notes != nullptr;
    detectBeat(a, p);
    const double tuning = high ? estimateTuning(a,cancel) : 0;
    double hop = high ? .08 : .16;
    std::vector<Frame> frames;
    Profile total{};
    for (double t = hop / 2; t < p.length + hop / 2; t += hop) {
        if (cancel)
            return {};
        if (progress) *progress = notes ? 80 + int(15*t/p.length) : int(80*t/p.length);
        auto f = spectrum(a, t, high, tuning);
        for (int i = 0; i < 12; i++)
            total[i] += f.chroma[i];
        frames.push_back(f);
    }
    if (notes) {
        p.separateBass = true;
        p.bassLine = lowerVoice(*notes, frames, hop);
    }
    const auto raw = frames;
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
    auto silentInterval = [&](const ChordBlock &c) {
        const auto begin = size_t(std::llround(c.start * a.rate)) * 2;
        const auto end = std::min(a.stereo.size(), size_t(std::llround(c.end * a.rate)) * 2);
        return begin < end && std::none_of(a.stereo.begin()+begin, a.stereo.begin()+end,
                                           [](float x){ return std::abs(x) > .00001f; });
    };
    for (int j = 0; j < int(frames.size()); j++) {
        if (cancel) return {};
        if (progress) *progress = notes ? 95 + 4*j/int(frames.size()) : 80 + 19*j/int(frames.size());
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
        // A sustained pedal may be chord evidence. Try the unfiltered local
        // spectrum before treating a rejected frame as a harmonic rest.
        if (c.root < 0 && *b > 0) {
            const int bass = int(b - votes.begin());
            Profile context{};
            int support = 0;
            auto collect = [&](int k) {
                ++support;
                for (int n = 0; n < 12; ++n)
                    context[n] += raw[k].chroma[n];
            };
            collect(j);
            for (int dir : {-1, 1}) {
                for (int k = j + dir; k >= 0 && k < int(raw.size()) && abs(k - j) * hop <= .64; k += dir) {
                    if (raw[k].bass != bass)
                        break;
                    collect(k);
                }
            }
            auto proposal = classify(context, bass);
            if (proposal.root == bass && support * hop >= .4) {
                int present = 0;
                for (int n : types[proposal.type].intervals)
                    present += raw[j].chroma[(proposal.root + n) % 12] > .2;
                if (present >= 2 && raw[j].bass == bass) {
                    c = proposal;
                    c.confidence = std::min(c.confidence, .6);
                }
            }
        }
        // Keep a stable low pitch even when the harmony remains ambiguous.
        if (c.root < 0 && raw[j].low && raw[j].bass == b - votes.begin() && *b >= span + 2)
            c.bass = raw[j].bass;
        if (notes)
            c = fuse(*notes,(j+.5)*hop,smooth,c);
        c.start = j * hop;
        c.end = std::min(p.length, (j + 1) * hop);
        if (c.end <= c.start)
            break;
        // FFT context spans neighbouring hops. Never sound through a silent hop.
        if (silentInterval(c)) {
            c.root = c.bass = -1;
            c.confidence = 0;
        }
        if (!p.chords.empty() && p.chords.back().label() == c.label())
            p.chords.back().end = c.end;
        else
            p.chords.push_back(c);
    }
    for (size_t i = 1; i + 1 < p.chords.size();) {
        auto &c = p.chords[i];
        if (c.end - c.start < (notes ? .15 : .205) && !(c.root < 0 && c.bass < 0 && (notes || silentInterval(c)))) {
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
    if (p.chords.size() >= 2 && p.chords.front().root < 0 && p.chords[1].root >= 0 && p.chords[1].start <= .241) {
        auto &first = p.chords[1];
        const auto &x = raw.front().chroma;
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
    if (notes)
        for (auto &gap : p.chords) {
            if (cancel) return {};
            recoverInterval(gap, *notes, a);
        }
    if (notes) preserveArpeggios(p,*notes);
    return p;
}
} // namespace dsp
