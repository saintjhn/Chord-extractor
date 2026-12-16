#undef NDEBUG
#include "AudioAnalysisEngine.h"
#include "BeatDetectionEngine.h"
#include "ChordEditor.h"
#include "KeyDetectionEngine.h"
#include "MidiGenerationEngine.h"
#include "Session.h"
#include <cassert>
#include <iostream>
#include "Intervals.h"
#include "Timing.h"
#include "MidiFiles.h"
int main() {
    testMidiFiles();
    testIntervals();
    testTiming();
    {
        Project notes;
        notes.neural = true;
        notes.length = 2;
        notes.chords = {{0,1,-1,0,-1,1,{60,64}}, {1,2,-1,0,-1,1,{67,71}}};
        ChordEditor editor;
        editor.selected = {0,1};
        editor.merge(notes);
        const auto blocks = render(notes);
        assert(!blocks.empty() && blocks.front().start == 0 && blocks.back().end == 2);
        std::set<int> pitches;
        for (const auto &block : blocks)
            pitches.insert(block.notes.begin(), block.notes.end());
        assert(pitches == std::set<int>({60,64,67,71}));
        assert(blocks.size() == 1 && blocks.front().notes == Notes({60,64,67,71}));
        notes.length = 3;
        notes.chords.push_back({2,3,-1,0,-1,1,{55,60}});
        editor.selected = {0,1};
        editor.merge(notes);
        assert(notes.chords.size() == 1 && notes.chords.front().end == 3);
        assert(notes.chords.front().custom == Notes({55,60,64,67,71}));
    }
    Audio a;
    a.rate = 8000;
    a.stereo.resize(160000);
    for (int i = 0; i < 20; i++)
        a.stereo[i * 8000] = 1;
    Project p;
    detectBeat(a, p);
    assert(p.bpm == 120);
    assert(detectKey({6, 0, 3, 0, 4, 4, 0, 5, 0, 3, 0, 2}) == 0);
    std::atomic<bool> cancel{false};
    a.rate = 44100;
    a.stereo.assign(2 * 10 * a.rate, 0);
    std::vector<Notes> song = {
        {48, 60, 64, 67}, {45, 57, 60, 64}, {41, 53, 57, 60}, {43, 55, 59, 62, 65}, {}};
    for (int i = 0; i < a.rate * 10; i++)
        for (int m : song[i / (2 * a.rate)]) {
            float v = .12 * sin(2 * dsp::pi * 440 * exp2((m - 69) / 12.) * i / a.rate);
            a.stereo[i * 2] += v;
            a.stereo[i * 2 + 1] += v;
        }
    for (bool high : {false, true}) {
        auto result = dsp::analyse(a, high, cancel);
        int correct = 0;
        result.bass = true;
        auto blocks = render(result);
        assert(blocks[0].notes == Notes({60, 64, 67}));
        assert(saveMidi(high ? "high.mid" : "fast.mid", result, 120));
        for (auto &c : result.chords) {
            std::cout << c.start << " " << c.label() << " ";
            for (int i = 0; i < 5; i++)
                if (c.start <= 2 * i + 1 && c.end > 2 * i + 1 &&
                    c.label() == std::vector<std::string>{"C", "Am", "F", "G7", "N"}[i])
                    correct++;
        }
        std::cout << "correct " << correct << "/5" << std::endl;
        assert(correct >= 4);
    }
    for (int i = 0; i < int(types.size()); i++) {
        Profile x{};
        for (int n : types[i].intervals)
            x[n % 12] = 1;
        auto c = classify(x, 0);
        assert(c.root == 0 && c.type == i);
    }
    Profile shell{};
    shell[10] = shell[1] = shell[8] = 1;
    assert(classify(shell, 10).label() == "A#m7(no5)");
    assert(classify(shell, -1).root < 0);
    shell[5] = 1;
    assert(classify(shell, 10).label() == "A#m7");

    // Stagger the third pitch, then compare with a genuinely silent intro.
    Audio attack;
    attack.rate = 24000;
    for (int i = 0; i < attack.rate; ++i) {
        double t = double(i) / attack.rate;
        float v = float(.1 * (sin(2 * dsp::pi * 185 * t) + sin(2 * dsp::pi * 277 * t)
                            + (t >= .21 ? sin(2 * dsp::pi * 415 * t) : 0.)));
        attack.stereo.insert(attack.stereo.end(), {v, v});
    }
    for (bool high : {false, true}) {
        auto result = dsp::analyse(attack, high, cancel);
        auto blocks = render(result);
        assert(!blocks.empty() && blocks.front().start == 0 && blocks.front().notes.size() == 3);
        auto bytes = midi(result, 120);
        assert(bytes.size() > 30 && bytes[29] == 0 && bytes[30] == 0x90);
        auto delayed = attack;
        delayed.stereo.insert(delayed.stereo.begin(), attack.rate / 2, 0.f);
        blocks = render(dsp::analyse(delayed, high, cancel));
        assert(!blocks.empty() && blocks.front().start > 0);
    }
    Profile single{};
    single[4] = 1;
    assert(classify(single, 4).root < 0);
    assert(classify({1, 0, 0, 0, 1, 0, 0, 1}, 4).label() == "C/E");
    Project test;
    test.length = 10;
    ChordEditor edit;
    edit.add(test, 0);
    edit.split(test, 1);
    assert(test.chords.size() == 2);
    edit.selected = {0, 1};
    edit.merge(test);
    assert(test.chords.size() == 1);
    edit.move(test, 0, 0, 2);
    edit.checkpoint(test);
    edit.toggle(test, 0, 65);
    assert(test.chords[0].custom.size() == 4);
    edit.history(test, false);
    assert(test.chords[0].custom.empty());
    edit.history(test, true);
    test.sync = true;
    test.bass = true;
    test.from = 2;
    test.to = 3;
    test.bpm = 120;
    Project stored;
    std::filesystem::path path;
    bool high;
    int value;
    assert(restore(serialize(test, "song.wav", true, 33), stored, path, high, value));
    assert(stored.chords[0].custom.size() == 4 && stored.sync && value == 33 && high &&
           path == "song.wav");
    assert(!restore("broken", stored, path, high, value));
    assert(saveMidi("range.mid", test, 90));
    auto multi = midi(test, 90);
    assert(multi.size() > 22 && multi[9] == 1 && multi[11] == 3);
    Project singleTrack = test;
    singleTrack.bass = false;
    auto smf = midi(singleTrack, 90);
    assert(smf.size() >= 33 && smf[9] == 0 && smf[11] == 1);
    assert(smf[29] == 0 && smf[30] == 0x90 && smf[32] == test.velocity);
    assert(smf[smf.size() - 2] == 0x2f && smf.back() == 0);
    assert(saveMidi("single.mid", singleTrack, 90));
    singleTrack.from = 0;
    singleTrack.to = 1;
    assert(midi(singleTrack, 90).empty());
    assert(midi(Project{}, 120).empty());
    // 3:09 at project tempo, including an uncertain chord and a silent tail.
    Project timeline;
    timeline.bpm = 122;
    timeline.length = 189;
    timeline.chords = {{0, 1, 0, 0, 0}, {1, 2, -1, 0, 8}, {180, 185, 7, 0, 7}};
    assert(render(timeline).size() == 2);
    timeline.bass = true;
    auto aligned = render(timeline);
    assert(aligned.size() == 3 && aligned[1].notes.empty() && aligned[1].low == 44);
    assert(saveMidi("timeline.mid", timeline, 130));
    auto ticks = [](const Bytes &bytes, size_t i) {
        unsigned n = 0;
        while (i < bytes.size()) {
            auto v = bytes[i++];
            n = n * 128 + (v & 127);
            if (!(v & 128)) break;
        }
        return n;
    };
    assert(ticks(midi(timeline, 130), 29) == 189 * 130 * 8);
    assert(ticks(midi(timeline, 0), 29) == 189 * 122 * 8);
    timeline.from = 1;
    timeline.to = 2;
    assert(!midi(timeline, 130).empty());
    timeline.bass = false;
    assert(midi(timeline, 130).empty());
    Project restored;
    timeline.offset = 7.375;
    auto state = serialize(timeline, "clip.wav", true, 65);
    assert(restore(state, restored, path, high, value) && restored.lockSeconds && restored.offset==timeline.offset);
    restored = {};
    assert(restore(state.substr(0, state.find("Seconds")), restored, path, high, value));
    assert(!restored.lockSeconds);
    Project emptyNotes;
    emptyNotes.length = a.length();
    auto gated = dsp::analyse(a,true,cancel,nullptr,&emptyNotes);
    assert(gated.hybrid && gated.chords.back().root < 0 && gated.chords.back().start == 8.);
    Project evidence;
    evidence.length=1;
    evidence.chords={{0,.48,0,0,-1,.8,{52,55,60}}, {.48,.52,0,0,-1,.8,{52,55,60,74}}, {.52,1,0,0,-1,.8,{52,55,60}}};
    Profile spec{}; spec[0]=spec[4]=spec[7]=1; spec[2]=.35;
    assert(fuse(evidence,.5,spec,{}).label()=="C/E");
    assert(fuse(evidence,.5,{},{}).root<0);
    evidence.chords={{0,1,0,0,-1,.8,{43}}};
    auto onlyBass=fuse(evidence,.5,spec,{});
    assert(onlyBass.root<0 && onlyBass.bass==7);
    Project ai;
    ai.neural = true;
    ai.length = 4;
    ai.bass = true;
    ai.chords = {{0, 1, 0, 0, -1, .8, {60}}, {1, 3, 0, 0, -1, .8, {60,64}},
                 {3, 4, 0, 0, -1, .8, {60}}};
    assert(saveMidi("voices.mid", ai, 120));
    Project aiCopy;
    assert(restore(serialize(ai, "sample.wav", true, 65),aiCopy,path,high,value));
    assert(aiCopy.neural && midi(ai,120)==midi(aiCopy,120));
    Session job;
    job.audio = std::make_shared<Audio>(a);
    job.p = ai;
    {
        std::lock_guard guard(job.lock);
        job.useAI = true;
        job.launch({}, true);
        job.cancel = true;
    }
    job.worker.join();
    assert(job.status=="Cancelled" && job.p.neural && job.p.chords.size()==3);
    job.useAI = false;
    job.launch({},true);
    job.worker.join();
    assert(!job.p.neural && !job.busy && job.progress == 100);
    Session s;
    s.audio = std::make_shared<Audio>(a);
    s.p = test;
    s.publish();
    float left[512], right[512];
    float *outputs[] = {left, right};
    for (double rate : {44100., 48000., 96000.})
        for (int mode : {1, 2}) {
            s.seek = 2;
            s.mode = mode;
            s.process(outputs, 2, 512, rate);
            assert(*std::max_element(left, left + 512) > .01);
            assert(std::abs(s.position.load() - 2 - 512 / rate) < 1e-8);
        }
    Session mix;
    mix.audio=std::make_shared<Audio>(a);
    mix.p.length=10;
    mix.p.bpm=120;
    mix.host=150;
    mix.p.sync=true;
    mix.p.bass=true;
    mix.p.chords={{0,10,0,0,0}};
    auto &m=mix.p.monitor;
    auto read=[&](int mode,double at,double rate) {
        mix.publish();
        mix.seek=at;
        mix.mode=mode;
        mix.process(outputs,2,512,rate);
        assert(std::abs(mix.position.load()-at-512/rate)<1e-8);
        return std::vector<float>(left,left+512);
    };
    for(double rate:{44100.,48000.,96000.}) {
        for(double at:{0.,4.5,9.95}) {
            m={};
            auto source=read(4,at,rate), synth=read(5,at,rate), both=read(3,at,rate);
            m.solo=2;
            auto upper=read(5,at,rate);
            m.solo=4;
            auto low=read(5,at,rate);
            m.mute=4;
            auto muted=read(3,at,rate);
            for(int j=0;j<512;j++) {
                assert(std::abs(both[j]-.5*(source[j]+synth[j]))<1e-6);
                assert(std::abs(synth[j]-upper[j]-low[j])<1e-6);
                assert(muted[j]==0);
            }
            m={};
            m.blend=0;
            assert(read(3,at,rate)==source);
            m.blend=100;
            assert(read(3,at,rate)==synth);
            m.level[1]=0;
            assert(read(5,at,rate)==low);
        }
        m={};
        m.loop=true;
        m.begin=1.;
        m.end=1.1;
        mix.publish();
        mix.mode=3;
        mix.seek=1.;
        for(int i=0;i<1000;i++) mix.process(outputs,2,512,rate);
        double expected=1.+(512000%int(rate/10))/rate;
        assert(std::abs(mix.position.load()-expected)<1e-7);
        mix.mode=2;
        mix.seek=1.;
        for(int i=0;i<1000;i++) mix.process(outputs,2,512,rate);
        expected=1.+(640000%int(rate/10))/rate;
        assert(std::abs(mix.position.load()-expected)<1e-7);
    }
    m.shift=100;
    m.level[2]=67;
    m.solo=4;
    assert(render(mix.p).front().start==.1);
    assert(saveMidi("shift.mid",mix.p,150));
    Project savedMix;
    assert(restore(serialize(mix.p,"a.wav",true,65),savedMix,path,high,value));
    assert(savedMix.monitor.shift==100 && savedMix.monitor.loop && savedMix.monitor.end==1.1 &&
           savedMix.monitor.solo==4 && savedMix.monitor.level[2]==67);
    m.shift=-100;
    assert(render(mix.p).front().end==9.9);
    Project raw;
    raw.chords={{0,.3,0,0,-1,.8,{48,60,72}},{.3,.5,0,0,-1,.8,{60,72}},
                {.5,.54,0,0,-1,.8,{84}},{.54,1,0,0,-1,.8,{76}}};
    Project tracks;
    tracks.length=1;
    tracks.chords={{0,1,0,0,0}};
    tracks.melody=upperVoice(raw);
    assert(tracks.melody.size()==2 && tracks.melody.front().end==.5);
    tracks.bass=tracks.includeMelody=true;
    tracks.monitor.level[3]=56;
    tracks.monitor.solo=8;
    assert(saveMidi("tracks.mid",tracks,120));
    Project restoredTracks;
    assert(restore(serialize(tracks,"demo.wav",true,65),restoredTracks,path,high,value));
    assert(restoredTracks.monitor.level[3]==56 && restoredTracks.monitor.solo==8);
    assert(midi(restoredTracks,120)==midi(tracks,120));
    Project split = tracks;
    split.hybrid = split.separateBass = true;
    split.includeHarmony = split.includeMelody = false;
    assert(midi(split,120).empty()); // No root during a bass rest
    raw.chords={{0,.2,0,0,-1,.8,{30,60}}, {.2,.4,0,0,-1,.8,{30,64}},
                {.4,.5,0,0,-1,.8,{37}}, {.6,.8,0,0,-1,.8,{30}}, {.8,1,0,0,-1,.8,{42}}};
    split.bassLine=dsp::lowerVoice(raw,{},.08);
    assert(split.bassLine.size()==3 && split.bassLine[0].end==.4 && split.bassLine[1].start==.6);
    auto bassBytes=midi(split,120);
    assert(std::count(bassBytes.begin(),bassBytes.end(),0x91)==3);
    assert(restore(serialize(split,"demo.wav",true,65),restoredTracks,path,high,value));
    assert(restoredTracks.separateBass && midi(restoredTracks,120)==bassBytes);
    int requested = -1;
    auto oldState = serialize(split,"demo.wav",true,65);
    assert(restore(oldState,restoredTracks,path,high,value,&requested) && requested==3);
    for (int mode=0;mode<4;++mode) {
        auto changed = serialize(split,"demo.wav",mode!=0,65,mode);
        assert(restore(changed,restoredTracks,path,high,value,&requested));
        assert(requested==mode && restoredTracks.hybrid && midi(restoredTracks,120)==bassBytes);
    }
    assert(!restore(oldState+"Mode 9",restoredTracks,path,high,value));
    assert(!restore(oldState+"Mode ",restoredTracks,path,high,value));
    auto fallbackState = serialize(tracks,"demo.wav",true,65,3);
    assert(restore(fallbackState,restoredTracks,path,high,value,&requested));
    assert(requested==3 && !restoredTracks.hybrid);
    assert(!ChordEditor::canEditTemplate({0,1,-1,0,-1,0,{56,61}}));
    assert(ChordEditor::canEditTemplate({0,1,0,0,-1,1,{60,64,67}}));
    split.transpose=2;
    assert(renderLead(split,true).back().pitch==44);
    tracks.includeHarmony=tracks.bass=false;
    assert(saveMidi("lead.mid",tracks,120));
    tracks.includeMelody=false;
    assert(midi(tracks,120).empty());
    mix.p=tracks;
    mix.p.monitor.solo=8;
    auto melodyOnly=read(5,.1,48000);
    assert(*std::max_element(melodyOnly.begin(),melodyOnly.end())>.01);
    mix.p.monitor.mute=8;
    auto quiet=read(5,.1,48000);
    assert(*std::max_element(quiet.begin(),quiet.end())==0);
}
