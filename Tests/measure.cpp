#include "Neural.h"
#include "MidiGenerationEngine.h"
#include "AudioAnalysisEngine.h"
#include <chrono>
#include <fstream>
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 3 && argc != 5)
        return 1;
    std::atomic<bool> stop{false};
    auto audio = loadAudio(argv[1], stop);
    for (int mode = 0; mode < (argc == 5 ? 3 : 2); ++mode) {
        bool high = mode > 0;
        auto begin = std::chrono::steady_clock::now();
        Project notes;
        std::atomic<int> progress{0};
        if (mode == 2)
            notes = neural::analyse(*audio, {std::filesystem::absolute(argv[3]), argv[4]}, stop, progress);
        auto p = dsp::analyse(*audio, high, stop, nullptr, mode == 2 ? &notes : nullptr);
        if (mode == 2) {
            p.bass = true;
            saveMidi("hybrid.mid", p, 130);
            if (std::string(argv[2]) == "-")
                for (auto &c : p.chords)
                    std::cout << c.start << " " << c.label() << " ";
        }
        std::ifstream ref(argv[2]);
        double t;
        int root, type, bass;
        int count = 0, exact = 0, inversion = 0, unknown = 0;
        while (ref >> t >> root >> type >> bass) {
            count++;
            for (auto &c : p.chords)
                if (c.start <= t && t < c.end) {
                    if (c.root == root && c.type == type) {
                        exact++;
                        if (c.bass == bass)
                            inversion++;
                    }
                    if (c.root < 0)
                        unknown++;
                    break;
                }
        }
        if (std::string(argv[2]) == "-")
            continue;
        std::cout << (mode == 2 ? "Hybrid"
                      : high    ? "High"
                                : "Fast")
                  << " frames=" << count << " correct=" << exact << " with bass=" << inversion
                  << " N=" << unknown << " bpm=" << p.bpm << " key=" << p.key << " time="
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count()
                  << std::endl;
        if (count == 0 && std::string(argv[2]) != "-")
            return 2;
    }
}
