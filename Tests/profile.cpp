#include "ChordDetectionEngine.h"
#include <iostream>

// Read C-first chroma and optional bass pitch class, emit Harte labels.
int main() {
    const char *degree[] = {"1","b2","2","b3","3","4","b5","5","b6","6","b7","7"};
    int bass;
    while (std::cin >> bass) {
        Profile profile;
        for (auto &value : profile)
            if (!(std::cin >> value) || !std::isfinite(value) || value < 0) return 1;
        if (bass < -1 || bass > 11) return 1;
        const auto chord = classify(profile, bass);
        if (chord.root < 0) {
            std::cout << "N\n";
            continue;
        }
        std::cout << names[chord.root] << ":(";
        bool first = true;
        for (int interval : types[chord.type].intervals) {
            if (interval == 0) continue;
            if (!first) std::cout << ',';
            std::cout << degree[interval % 12];
            first = false;
        }
        std::cout << ")";
        if (chord.bass >= 0 && chord.bass != chord.root)
            std::cout << "/" << degree[(chord.bass-chord.root+12)%12];
        std::cout << '\n';
    }
    return std::cin.eof() ? 0 : 1;
}
