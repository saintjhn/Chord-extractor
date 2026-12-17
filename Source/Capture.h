#pragma once
#ifdef CE_CAPTURE
#include "dr_wav.h"
#include <shlobj.h>
#include <thread>
#include <chrono>

// One producer on the audio thread, one consumer on the file worker.
struct Recorder {
    static constexpr unsigned capacity = 1u << 20, limit = 200000000;
    std::vector<float> ring = std::vector<float>(capacity * 2);
    std::atomic<unsigned> head{0}, tail{0}, writers{0}, rate{0};
    std::atomic<bool> running{false}, interrupted{false};
    std::array<std::atomic<int>, 1024> peaks{};
    float peak = 0;
    bool pending = false; // editor lock
    void arm() {
        head = tail = rate = 0;
        interrupted = false;
        for (auto &p : peaks)
            p = 0;
        peak = 0;
        pending = true;
        running = true;
    }
    void push(float **out, unsigned frames, unsigned hz) {
        writers++;
        if (running && frames) {
            unsigned pos = head.load();
            if (!pos)
                rate = hz;
            if (hz < 8000 || hz > 384000 || rate != hz || frames > capacity - (pos - tail.load()) ||
                frames > limit - pos) {
                interrupted = true;
                running = false;
            } else {
                unsigned stride = hz / 50;
                for (unsigned j = 0; j < frames; ++j) {
                    unsigned k = 2 * ((pos + j) % capacity);
                    float l = out[0][j], r = out[1][j];
                    ring[k] = l;
                    ring[k + 1] = r;
                    peak = std::max({peak, std::abs(l), std::abs(r)});
                    if ((pos + j + 1) % stride == 0) {
                        peaks[((pos + j) / stride) % 1024] = int(100 * std::min(1.f, peak));
                        peak = 0;
                    }
                }
                head = pos + frames;
            }
        }
        writers--;
    }
    void stop() {
        running = false;
        while (writers.load())
            std::this_thread::yield();
    }
    std::filesystem::path save(const std::atomic<bool> &cancel) {
        using namespace std::chrono_literals;
        while (running && !head && !cancel)
            std::this_thread::sleep_for(3ms);
        if (!head)
            throw std::runtime_error("No input");
        wchar_t base[MAX_PATH]{}, id[48]{};
        GUID guid{};
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, base)) ||
            FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, id, 48))
            throw std::runtime_error("Capture path");
        auto folder = std::filesystem::path(base) / "ChordExtractor" / "Captures";
        std::filesystem::create_directories(folder);
        auto file = folder / (std::wstring(id) + L".wav");
        struct PendingFile {
            const std::filesystem::path &path;
            bool committed = false;
            ~PendingFile() {
                std::error_code error;
                if (!committed) std::filesystem::remove(path, error);
            }
        } pendingFile{file};
        drwav wav{};
        drwav_data_format fmt{drwav_container_riff, DR_WAVE_FORMAT_IEEE_FLOAT, 2, rate.load(), 32};
        if (!drwav_init_file_write_w(&wav, file.c_str(), &fmt, nullptr))
            throw std::runtime_error("Capture open");
        bool ok = true;
        for (;;) {
            if (cancel && running.exchange(false))
                interrupted = true;
            bool finished = !running && !writers;
            unsigned pos = tail.load(), n = std::min(head.load() - pos, capacity - pos % capacity);
            if (n) {
                if (drwav_write_pcm_frames(&wav, n, ring.data() + 2 * (pos % capacity)) != n) {
                    ok = false;
                    break;
                }
                tail = pos + n;
            } else if (finished)
                break;
            else
                std::this_thread::sleep_for(3ms);
        }
        if (drwav_uninit(&wav) != DRWAV_SUCCESS || !ok)
            throw std::runtime_error("Capture write");
        // Buffered writes can fail at close. Check both the header and the payload.
        drwav check{};
        if (!drwav_init_file_w(&check, file.c_str(), nullptr))
            throw std::runtime_error("Capture unreadable");
        const auto frames = tail.load();
        const auto required = check.dataChunkDataPos + 8ull * frames;
        const bool valid = frames && check.totalPCMFrameCount == frames &&
                           check.sampleRate == rate.load() && check.channels == 2;
        drwav_uninit(&check);
        if (!valid || std::filesystem::file_size(file) < required)
            throw std::runtime_error("Capture incomplete");
        if (interrupted) {
            auto partial = file;
            partial.replace_extension(L".partial.wav");
            std::filesystem::rename(file, partial);
            pendingFile.committed = true;
            return partial;
        }
        pendingFile.committed = true;
        return file;
    }
};
#endif
