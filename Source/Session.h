#pragma once
#include "AudioAnalysisEngine.h"
#include "MidiGenerationEngine.h"
#include "ProjectStateManager.h"
#include <mutex>
#include <thread>
struct Playback {
    std::shared_ptr<Audio> audio;
    std::vector<Block> blocks;
    double length, scale;
    int velocity;
};
struct Session {
    std::recursive_mutex lock;
    Project p;
    std::filesystem::path path;
    std::shared_ptr<Audio> audio;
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
            Playback{audio, render(p), p.length, p.sync ? tempo(p) : 0, p.velocity});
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
        bool accurate = high;
        worker = std::thread([this, file, source, accurate, analyse, recover] {
            try {
                auto a = analyse ? source : loadAudio(file, cancel);
                if (!a)
                    throw std::runtime_error("Load audio first");
                Project result;
                if (analyse)
                    result = dsp::analyse(*a, accurate, cancel);
                std::lock_guard guard(lock);
                if (!cancel) {
                    if (!recover) {
                        if (analyse) {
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
                    status = analyse ? "Analysis complete" : recover ? "Restored" : "Ready to analyse";
                }
                busy = false;
            } catch (...) {
                std::lock_guard guard(lock);
                busy = false;
                status = recover ? "Source missing - MIDI available" : "Load or analysis failed";
            }
        });
        busy = true;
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
                            return sin(2 * dsp::pi * 440 * exp2((n - 69) / 12.) * t / (step * rate));
                        };
                        for (int n : it->notes)
                            left += tone(n);
                        if (it->low >= 0)
                            left += tone(it->low);
                        right = left *= std::min({1., t * 100, (it->end - cursor) * 40}) * s->velocity /
                                        127. / (it->notes.size() + 1);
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
