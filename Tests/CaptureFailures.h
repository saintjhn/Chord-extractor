#pragma once
#include <atomic>
#include "dr_wav.h"

namespace capture_test {
inline std::filesystem::path written;
inline bool failWrite = false;
inline drwav_bool32 open(drwav *wav, const wchar_t *path, const drwav_data_format *format,
                         const drwav_allocation_callbacks *callbacks) {
    written = path;
    return drwav_init_file_write_w(wav, path, format, callbacks);
}
inline drwav_uint64 write(drwav *wav, drwav_uint64 frames, const void *data) {
    return drwav_write_pcm_frames(wav, failWrite ? 0 : frames, data);
}
}
#define CE_CAPTURE
#define drwav_init_file_write_w capture_test::open
#define drwav_write_pcm_frames capture_test::write
#include "../Source/Capture.h"
#undef drwav_write_pcm_frames
#undef drwav_init_file_write_w
#undef CE_CAPTURE

inline void testCaptureFailures() {
    Recorder recorder;
    std::atomic<bool> cancel{false};
    float samples[480]{.25f};
    float *channels[] = {samples, samples};
    recorder.arm();
    recorder.push(channels, 480, 48000);
    recorder.stop();
    capture_test::failWrite = true;
    bool failed = false;
    try {
        recorder.save(cancel);
    } catch (const std::runtime_error &) {
        failed = true;
    }
    const bool leaked = std::filesystem::exists(capture_test::written);
    if (leaked) std::filesystem::remove(capture_test::written);
    assert(failed && !leaked);

    capture_test::failWrite = false;
    recorder.arm();
    recorder.push(channels, 480, 48000);
    recorder.push(channels, 480, 44100);
    const auto path = recorder.save(cancel);
    auto audio = loadAudio(path, cancel);
    std::filesystem::remove(path);
    assert(recorder.interrupted && path.filename().wstring().find(L".partial.wav") != std::wstring::npos);
    assert(audio && audio->rate == 48000 && audio->stereo.size() == 960 && audio->stereo.front() == .25f);
}
