#pragma once
#include "MidiDrag.h"
#include <cassert>
#include <chrono>
#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#endif

inline void testMidiFiles() {
    namespace fs = std::filesystem;
    const auto folder = fs::temp_directory_path() /
        ("ce-export-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(fs::create_directory(folder));
    const auto target = folder / "existing.mid";
    const Bytes original = {1, 2, 3};
    const Bytes replacement(8192, 42);
    auto readBack = [&] {
        std::ifstream input(target, std::ios::binary);
        return Bytes(std::istreambuf_iterator<char>(input), {});
    };
    assert(saveMidi(target, original));
#ifndef _WIN32
    // Force a partial write in the same filesystem as the original.
    rlimit previous{};
    assert(getrlimit(RLIMIT_FSIZE, &previous) == 0);
    auto limit = previous;
    limit.rlim_cur = 64;
    auto handler = std::signal(SIGXFSZ, SIG_IGN);
    assert(setrlimit(RLIMIT_FSIZE, &limit) == 0);
    bool saved = saveMidi(target, replacement);
    assert(setrlimit(RLIMIT_FSIZE, &previous) == 0);
    std::signal(SIGXFSZ, handler);
    assert(!saved);
    assert(readBack() == original);
#endif
    assert(saveMidi(target, replacement));
    assert(readBack() == replacement);
    assert(!saveMidi(folder, replacement));
    fs::path cancelled, accepted;
    auto cancel = [&](const fs::path &path) {
        cancelled = path;
        assert(fs::exists(path));
        return false;
    };
    assert(!dragMidi(folder, original, cancel));
    assert(!fs::exists(cancelled));
    assert(dragMidi(folder, original, [&](const fs::path &path) {
        accepted = path;
        return true;
    }));
    const auto now = fs::file_time_type::clock::now();
    fs::last_write_time(target, now - std::chrono::hours(48));
    fs::last_write_time(accepted, now - std::chrono::hours(23));
    assert(!dragMidi(folder, replacement, cancel));
    assert(fs::file_size(accepted) == original.size());
    fs::last_write_time(accepted, now - std::chrono::hours(25));
    assert(!dragMidi(folder, replacement, cancel));
    assert(!fs::exists(accepted) && !fs::exists(cancelled));
    assert(fs::remove(accepted.parent_path()));
    assert(readBack() == replacement);
    assert(fs::remove(target));
    assert(fs::is_empty(folder));
    assert(fs::remove(folder));
}
