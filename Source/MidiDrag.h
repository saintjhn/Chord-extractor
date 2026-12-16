#pragma once
#include "MidiGenerationEngine.h"

template<class Drop>
bool dragMidi(const std::filesystem::path &folder, const Bytes &bytes, Drop drop) {
    namespace fs = std::filesystem;
    std::error_code error;
    const auto cache = folder / "ChordExtractor-MidiDrag";
    fs::create_directory(cache, error);
    if (error || !fs::is_directory(fs::symlink_status(cache, error))) return false;

    const auto cutoff = fs::file_time_type::clock::now() - std::chrono::hours(24);
    for (fs::directory_iterator it(cache, error), end; !error && it != end; it.increment(error)) {
        const auto &path = it->path();
        const auto name = path.filename().u8string();
        if (name.size() <= 11 || name.compare(0, 7, "Chords-") != 0 ||
            name.compare(name.size()-4, 4, ".mid") != 0 ||
            name.find_first_not_of("0123456789", 7) != name.size()-4)
            continue;
        std::error_code skipped;
        if (fs::is_regular_file(it->symlink_status(skipped)) &&
            it->last_write_time(skipped) <= cutoff && !skipped)
            fs::remove(path, skipped);
    }

    const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = cache / ("Chords-" + std::to_string(id) + ".mid");
    if (fs::exists(path, error) || error || !saveMidi(path, bytes)) return false;
    if (drop(path)) return true;
    fs::remove(path, error);
    return false;
}
