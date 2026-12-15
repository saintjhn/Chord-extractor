#pragma once
#include "AudioAnalysisEngine.h"
#include "MidiGenerationEngine.h"
#include "ProjectStateManager.h"
#include "Neural.h"
#include <mutex>
#include <thread>
struct Playback {
    std::shared_ptr<Audio> audio;
    std::vector<Block> blocks;
    double length, scale;
    int velocity;
    bool neural;
};
struct Session {
    std::recursive_mutex lock;
    Project p;
    std::filesystem::path path;
    std::shared_ptr<Audio> audio;
    bool useAI = false, hybrid = false;
    std::atomic<int> progress{0};
    bool high = false, busy = false;
    std::string status = "Drop a WAV or MP3 here";
    std::atomic<int> volume{65}, mode{0};
    std::atomic<double> host{0}, position{0}, seek{-1};
    std::atomic<bool> cancel{false};
    std::thread worker;
    int revision = 0;
    std::atomic<Playback *> current{nullptr};
    std::atomic<int> readers{0};
    std::vector<std::unique_ptr<Playback>> snapshots;
    ~Session() {
        cancel = true;
        if (worker.joinable())
            worker.join();
    }
    void publish() {
        auto next = std::make_unique<Playback>(
            Playback{audio, render(p), p.length, p.sync ? tempo(p) : 0, p.velocity, p.neural});
        snapshots.push_back(std::move(next));
        current.store(snapshots.back().get());
        if (!readers.load())
            snapshots.erase(snapshots.begin(), snapshots.end() - 1);
    }
    void launch(std::filesystem::path file, bool analyse, bool recover = false) {
        if (busy)
            return;
        if (worker.joinable())
            worker.join();
        status = analyse ? "Analysing..." : "Loading...";
        auto source = audio;
        cancel = false;
        progress = 0;
        bool accurate = high, ai = useAI, fuseAI = hybrid;
        busy = true;
        try {
            worker = std::thread([this, file, source, accurate, ai, fuseAI, analyse, recover] {
                try {
                    auto a = analyse ? source : loadAudio(file, cancel);
                    if (!a)
                        throw std::runtime_error("Load audio first");
                    Project result;
                    std::string message = "Analysis complete";
                    if (analyse && ai) {
                        try {
                            result = neural::analyse(*a, neural::installed(), cancel, progress, nullptr, fuseAI ? 80 : 99);
                            message = result.chords.empty() ? "AI: no notes detected" : "AI notes ready";
                        } catch (const std::exception &e) {
                            message = std::string("DSP fallback: ") + e.what();
                            progress = 0;
                        }
                    }
                    if (analyse && result.neural && fuseAI && !cancel) {
                        result = dsp::analyse(*a, true, cancel, &progress, &result);
                        message = "Hybrid chords ready";
                    } else if (analyse && !result.neural && !cancel)
                        result = dsp::analyse(*a, accurate, cancel, &progress);
                    std::lock_guard guard(lock);
                    if (!cancel) {
                        if (!recover) {
                            if (analyse) {
                                p.neural = result.neural;
                                p.hybrid = result.hybrid;
                                p.from = p.to = 0;
                                p.bpm = result.bpm;
                                p.offset = result.offset;
                                p.key = result.key;
                                p.meter = result.meter;
                                p.chords = std::move(result.chords);
                            } else {
                                p = {};
                                path = file;
                            }
                            p.length = a->length();
                        }
                        audio = a;
                        mode = 0;
                        seek = 0;
                        publish();
                        revision++;
                        progress = 100;
                        status = analyse ? message : recover ? "Restored" : "Ready to analyse";
                    } else
                        status = "Cancelled";
                    busy = false;
                } catch (...) {
                    std::lock_guard guard(lock);
                    busy = false;
                    status = cancel    ? "Cancelled"
                             : recover ? "Source missing - MIDI available"
                                       : "Load or analysis failed";
                }
            });
        } catch (...) {
            busy = false;
            status = "Worker unavailable";
        }
    }
    double cursor = 0;
    void process(float **output, int channels, int frames, double rate) {
        readers++;
        auto *s = current.load();
        int play = mode.load();
        double request = seek.exchange(-1);
        if (request >= 0)
            cursor = request;
        double bpm = host.load();
        double step = (s && play == 2 && s->scale > 0 && bpm > 0 ? bpm / s->scale : 1) / rate;
        auto gain = volume.load() * .01;
        for (int j = 0; j < frames; j++) {
            double left = 0, right = 0;
            if (s && play && cursor < s->length) {
                if (play == 1 && s->audio) {
                    left = s->audio->sample(cursor, 0);
                    right = s->audio->sample(cursor, 1);
                }
                if (play == 2) {
                    auto it = std::lower_bound(s->blocks.begin(), s->blocks.end(), cursor,
                                               [](const Block &b, double t) { return b.end <= t; });
                    if (it != s->blocks.end() && cursor >= it->start) {
                        double t = cursor - it->start;
                        auto tone = [&](int n) {
                            return sin(2 * dsp::pi * 440 * exp2((n - 69) / 12.) * (s->neural ? cursor : t) /
                                       (step * rate));
                        };
                        if (s->neural) {
                            // A change in one voice must not restart sustained neighbours.
                            for (int n : it->notes) {
                                auto contains = [n](const Block &b) {
                                    return std::binary_search(b.notes.begin(), b.notes.end(), n);
                                };
                                bool held = it != s->blocks.begin() && (it - 1)->end == it->start &&
                                            contains(*(it - 1));
                                bool continues = it + 1 != s->blocks.end() && (it + 1)->start == it->end &&
                                                 contains(*(it + 1));
                                left += tone(n) * std::min({1., held ? 1. : t * 250,
                                                            continues ? 1. : (it->end - cursor) * 250});
                            }
                            right = left *= s->velocity / 127. / std::max<size_t>(5, it->notes.size());
                        } else {
                            for (int n : it->notes)
                                left += tone(n);
                            if (it->low >= 0)
                                left += tone(it->low);
                            right = left *= std::min({1., t * 100, (it->end - cursor) * 40}) * s->velocity /
                                            127. / (it->notes.size() + 1);
                        }
                    }
                }
                cursor += step;
            }
            for (int c = 0; c < channels; c++)
                output[c][j] = float(gain * (c ? right : left));
        }
        if (s && play && cursor >= s->length) {
            mode.compare_exchange_strong(play, 0);
            cursor = 0;
        }
        position = cursor;
        readers--;
    }
};
