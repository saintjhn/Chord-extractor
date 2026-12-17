#pragma once
#include "AudioAnalysisEngine.h"
#include "MidiGenerationEngine.h"
#include "ProjectStateManager.h"
#include "Neural.h"
#include <mutex>
#include <thread>
#include "Capture.h"
struct Playback {
    std::shared_ptr<Audio> audio;
    std::vector<Block> blocks;
    double length, scale;
    int velocity;
    bool neural;
    Monitor monitor;
    std::vector<LeadNote> melody, bassLine;
};
struct Session {
#ifdef CE_CAPTURE
    Recorder recorder;
#endif
    std::recursive_mutex lock;
    Project p;
    std::filesystem::path path;
    std::shared_ptr<Audio> audio;
    bool useAI = false, hybrid = false;
    std::atomic<int> progress{0};
    bool high = false, busy = false;
    // Last completed analysis, independent of the next mode and transient export messages.
    enum class Backend { Untested, DSP, AI, Fallback };
    Backend backend = Backend::Untested;
    std::string engineReport;
    std::string status = "Drop a WAV or MP3 here";
    std::atomic<int> volume{65}, mode{0};
    std::atomic<double> host{0}, position{0}, seek{-1};
    std::atomic<bool> cancel{false};
    std::thread worker;
    bool reloadPending = false; // protected by lock
    int revision = 0;
    std::atomic<Playback *> current{nullptr};
    std::atomic<int> readers{0};
    std::vector<std::unique_ptr<Playback>> snapshots;
    ~Session() {
        {
            std::lock_guard guard(lock);
            reloadPending = false;
            cancel = true;
        }
        if (worker.joinable())
            worker.join();
    }
    void publish() {
        auto next = std::make_unique<Playback>(
            Playback{audio, render(p), p.length, p.sync ? tempo(p) : 0, p.velocity, p.neural, p.monitor, renderLead(p),
                     p.bass && p.separateBass ? renderLead(p,true) : std::vector<LeadNote>{}});
        snapshots.push_back(std::move(next));
        current.store(snapshots.back().get());
        if (!readers.load())
            snapshots.erase(snapshots.begin(), snapshots.end() - 1);
    }
    void launch(std::filesystem::path file, bool analyse, bool recover = false, bool record = false) {
        if (busy)
            return;
        if (worker.joinable())
            worker.join();
        status = analyse ? "Analysing..." : "Loading...";
        auto source = audio;
        cancel = false;
        progress = 0;
        bool accurate = high, ai = useAI, fuseAI = hybrid;
#ifdef CE_CAPTURE
        if(record){mode=0; recorder.arm(); status="Recording input";}
#endif
        busy = true;
        try {
            worker = std::thread([this, file, source, accurate, ai, fuseAI, analyse, recover, record]() mutable {
                auto run = [&] {
                try {
#ifdef CE_CAPTURE
                    if(record)file=recorder.save(cancel);
#endif
                    auto a = analyse ? source : loadAudio(file, cancel);
                    if (!a)
                        throw std::runtime_error("Load audio first");
                    Project result;
                    std::string message = "Analysis complete";
                    std::string failure;
                    if (analyse && ai) {
                        try {
                            result = neural::analyse(*a, neural::installed(), cancel, progress, nullptr, fuseAI ? 80 : 99);
                            message = result.chords.empty() ? "AI: no notes detected" : "AI notes ready";
                        } catch (const std::exception &e) {
                            failure = e.what();
                            message = "AI failed. Click AI error for details";
                            progress = 0;
                        }
                    }
                    if (analyse && result.neural && fuseAI && !cancel) {
                        auto top=upperVoice(result);
                        result = dsp::analyse(*a, true, cancel, &progress, &result);
                        result.melody=std::move(top);
                        message = "Hybrid chords ready";
                    } else if (analyse && !result.neural && !cancel)
                        result = dsp::analyse(*a, accurate, cancel, &progress);
                    std::lock_guard guard(lock);
                    if (!cancel) {
                        if (!recover) {
                            if (analyse) {
                                p.melody=std::move(result.melody);
                                p.separateBass=result.separateBass;
                                p.bassLine=std::move(result.bassLine);
                                p.includeHarmony=true;
                                p.includeMelody=!p.melody.empty();
                                p.monitor.solo=0;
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
                        backend = !analyse ? Backend::Untested : !ai ? Backend::DSP :
                                  failure.empty() ? Backend::AI : Backend::Fallback;
                        engineReport = !analyse ? "" : !ai ? "DSP analysis selected." :
                            std::string(fuseAI ? "Hybrid" : "AI Notes") +
                            (failure.empty() ? " completed with ONNX Runtime." :
                             " failed. DSP fallback used.\r\n" + failure);
                        status = analyse ? message : recover ? "Restored" : "Ready to analyse";
                    } else
                        status = "Cancelled";
#ifdef CE_CAPTURE
                    if(record){
                        recorder.pending=false;
                        if(recorder.interrupted)status="Capture interrupted - partial WAV";
                    }
#endif
                } catch (...) {
                    std::lock_guard guard(lock);
#ifdef CE_CAPTURE
                    if(record){
                        recorder.stop();recorder.pending=false;
                        status=recorder.head?"Capture failed - check disk":"No input recorded";
                        return;
                    }
#endif
                    status = cancel    ? "Cancelled"
                             : recover ? "Source missing - MIDI available"
                                       : "Load or analysis failed";
                }
                };
                for (;;) {
                    run();
                    std::lock_guard guard(lock);
                    if (!reloadPending) {
                        busy = false;
                        break;
                    }
                    reloadPending = false;
                    file = path;
                    analyse = record = false;
                    recover = true;
                    cancel = false;
                    status = "Loading...";
                }
            });
        } catch (...) {
            busy = false;
#ifdef CE_CAPTURE
            if(record){recorder.stop();recorder.pending=false;}
#endif
            status = "Worker unavailable";
        }
    }
    const std::array<double,128> angular = []{
        std::array<double,128> values{};
        for(int i=0;i<128;++i) values[i]=2*dsp::pi*440*exp2((i-69)/12.);
        return values;
    }();
    double cursor = 0;
    void process(float **output, int channels, int frames, double rate, bool add=false) {
        readers++;
        auto *s = current.load();
        int play = mode.load();
        double request = seek.exchange(-1);
        if (request >= 0)
            cursor = request;
        double bpm = host.load();
        const double ratio = s && play == 2 && s->scale > 0 ? bpm / s->scale : 1.;
        const double speed = std::isfinite(ratio) && ratio > 0 ? ratio : 1.;
        const double step = speed / rate;
        const Monitor m=s?s->monitor:Monitor{};
        double lo=m.begin, hi=m.end>0?m.end:(s?s->length:0.);
        bool loop=m.loop && hi-lo>=.00999;
        if(play && loop && (cursor<lo || cursor>=hi)) cursor=lo;
        // Anchor each run to the buffer or loop start. Repeated additions
        // of a tiny step to a long source position can drift over time.
        double origin = cursor;
        int first = 0;
        // Modes 3/4/5 share source seconds, independent of host tempo.
        double audioGain=m.gain(0)*(play==3?1.-m.blend*.01:1.);
        double midiGain=(play==3?m.blend*.01:1.);
        auto gain = volume.load() * .01;
        // Find the initial intervals once per buffer. Re-seek only on loop wrap.
        std::vector<Block>::const_iterator it;
        std::vector<LeadNote>::const_iterator top, bottom;
        bool seekEvents=true;
        for (int j = 0; j < frames; j++) {
            double left = 0, right = 0;
            if (s && play && cursor < s->length) {
                if ((play==1 || play==3 || play==4) && s->audio) {
                    left = s->audio->sample(cursor, 0);
                    right = s->audio->sample(cursor, 1);
                }
                left*=audioGain;
                right*=audioGain;
                if (play == 2 || play==3 || play==5) {
                    double notes=0, bass=0;
                    if(seekEvents){
                        auto past=[](const auto &event,double t){return event.end<=t;};
                        it=std::lower_bound(s->blocks.cbegin(),s->blocks.cend(),cursor,past);
                        top=std::lower_bound(s->melody.cbegin(),s->melody.cend(),cursor,past);
                        bottom=std::lower_bound(s->bassLine.cbegin(),s->bassLine.cend(),cursor,past);
                        seekEvents=false;
                    }else{
                        while(it!=s->blocks.cend() && it->end<=cursor)++it;
                        while(bottom!=s->bassLine.cend() && bottom->end<=cursor)++bottom;
                        while(top!=s->melody.cend() && top->end<=cursor)++top;
                    }
                    if (it != s->blocks.end() && cursor >= it->start) {
                        double t = cursor - it->start;
                        auto tone = [&](int n) {
                            return sin(angular[n] * (s->neural ? cursor : t) /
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
                                notes += tone(n) * std::min({1., held ? 1. : t * 250,
                                                            continues ? 1. : (it->end - cursor) * 250});
                            }
                            notes *= s->velocity / 127. / std::max<size_t>(5, it->notes.size());
                        } else {
                            for (int n : it->notes)
                                notes += tone(n);
                            if (it->low >= 0)
                                bass = tone(it->low);
                            double envelope = std::min({1., t * 100, (it->end - cursor) * 40}) * s->velocity /
                                            127.;
                            notes *= envelope / (it->notes.size()+1);
                            bass *= envelope * .5;
                        }
                        double signal=midiGain*(notes*m.gain(1)+bass*m.gain(2));
                        left+=signal;
                        right+=signal;
                    }
                    if(bottom!=s->bassLine.end() && cursor>=bottom->start) {
                        double t=cursor-bottom->start;
                        double v=.5*midiGain*m.gain(2)*s->velocity/127.*
                            std::min({1.,t*100,(bottom->end-cursor)*40})*
                            sin(angular[bottom->pitch]*t/(step*rate));
                        left+=v; right+=v;
                    }
                    if(top!=s->melody.end() && cursor>=top->start) {
                        double t=cursor-top->start;
                        double v=.32*midiGain*m.gain(3)*s->velocity/127.*
                            std::min({1.,t*150,(top->end-cursor)*100})*
                            sin(angular[top->pitch]*t/(step*rate));
                        left+=v; right+=v;
                    }
                }
                cursor = origin + (j + 1 - first) * step;
                if (loop && cursor >= hi - 1e-10) {
                    cursor = lo + std::fmod(std::max(0., cursor - hi), hi - lo);
                    origin = cursor;
                    first = j + 1;
                    seekEvents = true;
                }
            }
            for (int c = 0; c < channels; c++)
                output[c][j] = (add?output[c][j]:0.f) + float(std::clamp(gain * (c ? right : left),-1.,1.));
        }
        if (s && play && cursor >= s->length) {
            mode.compare_exchange_strong(play, 0);
            cursor = 0;
        }
        position = cursor;
        readers--;
    }
};
