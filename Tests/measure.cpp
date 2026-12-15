#include "AudioAnalysisEngine.h"
#include <chrono>
#include <fstream>
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 3)
        return 1;
    std::atomic<bool> stop{false};
    auto audio = loadAudio(argv[1], stop);
    for (bool high : {false, true}) {
        auto begin = std::chrono::steady_clock::now();
        auto p = dsp::analyse(*audio, high, stop);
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
        std::cout << (high ? "High" : "Fast") << " frames=" << count << " correct=" << exact
                  << " with bass=" << inversion << " N=" << unknown << " bpm=" << p.bpm
                  << " key=" << p.key << " time="
                  << std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count()
                  << std::endl;
        if (count == 0)
            return 2;
    }
}
