#pragma once
#include "MidiGenerationEngine.h"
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
    assert(fs::remove(target));
    assert(fs::is_empty(folder));
    assert(fs::remove(folder));
}
