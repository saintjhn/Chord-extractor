#undef NDEBUG
#include "AudioAnalysisEngine.h"
#include "Neural.h"
#include "MidiGenerationEngine.h"
#include <cassert>
#include <iostream>

static std::atomic<bool> stop{false};
static std::atomic<int> progress{0};
static int windows = 0;
static void capture(const float *y) {
    if (++windows == 1)
        std::ofstream("activation.bin", std::ios::binary).write((const char *)y, 172 * 88 * sizeof(float));
}
int main(int argc, char **argv) {
    assert(argc >= 3);
    neural::Paths paths{std::filesystem::absolute(argv[1]), std::filesystem::absolute(argv[2])};
    Audio a;
    a.rate = 22050;
    for (int i = 0; i < 4 * a.rate + 117; ++i) {
        float v = float(.25 * sin(2 * 3.141592653589793 * 440 * i / a.rate));
        a.stereo.insert(a.stereo.end(), {v, v});
    }
    try {
        auto p = neural::analyse(a, paths, stop, progress, capture);
        assert(windows == 3 && p.neural && progress == 99);
        double total = 0;
        for (auto &c : p.chords) {
            assert(c.start >= 0 && c.start < c.end && c.end <= p.length);
            if (std::find(c.custom.begin(), c.custom.end(), 69) != c.custom.end())
                total += c.end - c.start;
        }
        std::cout << "A4 seconds " << total << std::endl;
        assert(total > 3.8 && saveMidi("neural.mid", p, 120));
        stop = false;
        auto cancelled = neural::analyse(a, paths, stop, progress, [](const float *) { stop = true; });
        assert(cancelled.chords.empty());
        if (argc > 3) {
            stop = false;
            auto song = loadAudio(argv[3], stop);
            const int previous = windows;
            auto full = neural::analyse(*song, paths, stop, progress, capture);
            assert(full.length == song->length() &&
                   windows - previous == int(ceil(full.length * 22050 / 32768)));
            assert(saveMidi("song.mid", full, 130));
            auto hybrid = dsp::analyse(*song, true, stop, nullptr, &full);
            hybrid.bass = true;
            hybrid.melody = upperVoice(full);
            hybrid.includeMelody = true;
            assert(saveMidi("hybrid-check.mid", hybrid, 130));
            std::cout << full.length << " s, " << windows - previous << " windows, " << full.chords.size()
                      << " blocks, last " << full.chords.back().end << std::endl;
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 2;
    }
}
