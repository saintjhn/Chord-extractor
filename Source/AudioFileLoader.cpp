#include "AudioFileLoader.h"
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
std::shared_ptr<Audio> loadAudio(const std::filesystem::path &path, const std::atomic<bool> &cancel) {
    drwav wav{};
    drmp3 mp3{};
#ifdef _WIN32
    bool wave = drwav_init_file_w(&wav, path.c_str(), nullptr);
    if (!wave && !drmp3_init_file_w(&mp3, path.c_str(), nullptr))
#else
    bool wave = drwav_init_file(&wav, path.c_str(), nullptr);
    if (!wave && !drmp3_init_file(&mp3, path.c_str(), nullptr))
#endif
        throw std::runtime_error("Cannot decode WAV or MP3");
    struct Close {
        drwav *w;
        drmp3 *m;
        ~Close() {
            if (w)
                drwav_uninit(w);
            else
                drmp3_uninit(m);
        }
    } close{wave ? &wav : nullptr, &mp3};
    auto a = std::make_shared<Audio>();
    a->rate = wave ? wav.sampleRate : mp3.sampleRate;
    unsigned ch = wave ? wav.channels : mp3.channels;
    if (!ch || ch > 64 || a->rate < 8000 || a->rate > 384000)
        throw std::runtime_error("Unsupported format");
    // Avoid geometric reallocation for long inputs with a known duration.
    const auto frames = wave ? wav.totalPCMFrameCount : mp3.totalPCMFrameCount;
    if (frames && frames <= 200000000) {
        a->stereo.reserve(size_t(frames)*2);
        a->peaks.reserve(size_t(frames+255)/256);
    }
    std::vector<float> buf(4096 * ch);
    while (!cancel) {
        auto count = wave ? drwav_read_pcm_frames_f32(&wav, 4096, buf.data())
                          : drmp3_read_pcm_frames_f32(&mp3, 4096, buf.data());
        if (!count)
            break;
        if (a->stereo.size()/2 + count > 200000000)
            throw std::runtime_error("File exceeds memory limit");
        float peak = 0;
        for (size_t i = 0; i < count; i++) {
            for (unsigned c = 0; c < 2; c++) {
                auto v = buf[i * ch + std::min(c, ch - 1)];
                v = std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0;
                a->stereo.push_back(v);
                peak = std::max(peak, std::abs(v));
            }
            if (i % 256 == 255 || i + 1 == count) {
                a->peaks.push_back(peak);
                peak = 0;
            }
        }
    }
    if (a->stereo.empty() || cancel)
        throw std::runtime_error("Empty or cancelled");
    return a;
}
