#pragma once
#include "AudioAnalysisEngine.h"
#include "ProjectStateManager.h"
#include "MidiGenerationEngine.h"
#include <cassert>

inline void testIntervals() {
    Project tail;
    tail.length = .31;
    tail.chords = {{.16,.31,-1,0,-1,1,{54}}};
    std::vector<dsp::Frame> lastFrames(4);
    lastFrames[2].subMidi = lastFrames[3].subMidi = 42;
    const auto recovered = dsp::lowerVoice(tail,lastFrames,.08);
    assert(recovered.size() == 1 && recovered.front().pitch == 42);
    assert(recovered.front().start == .16 && recovered.front().end == tail.length);
    tail.chords.front().custom = {55};
    assert(dsp::lowerVoice(tail,lastFrames,.08).empty());
    Audio separated;
    separated.rate = 16000;
    for (int i = 0; i < 32000; ++i) {
        float sample = 0;
        if (i < 12800 || i >= 15360)
            for (double hz : {261.63, 329.63, 392.})
                sample += float(.15 * std::sin(2 * dsp::pi * hz * i / separated.rate));
        separated.stereo.insert(separated.stereo.end(), {sample, sample});
    }
    const std::atomic<bool> running{false};
    for (bool high : {false, true}) {
        auto song = dsp::analyse(separated, high, running);
        auto blocks = render(song);
        assert(song.length == 2 && blocks.size() == 2);
        assert(blocks.front().start == 0 && blocks.back().end == song.length);
        assert(std::abs(blocks.front().end - .8) < 1e-8);
        assert(std::abs(blocks.back().start - .96) < 1e-8);
        assert(blocks.front().notes == Notes({60,64,67}) && blocks.back().notes == blocks.front().notes);
    }
    Audio tuningAudio;
    tuningAudio.rate = 16000;
    tuningAudio.stereo.resize(2*tuningAudio.rate);
    std::atomic<bool> cancelTuning{false};
    assert(dsp::estimateTuning(tuningAudio,cancelTuning) == 0);
    for (double offset : {0., -.30, .30}) {
        for (int i = 0; i < tuningAudio.rate; ++i) {
            double sample = 0;
            for (int midi : {60,64,67})
                sample += .1*std::sin(2*dsp::pi*440*std::exp2((midi+offset-69)/12)*i/tuningAudio.rate);
            tuningAudio.stereo[2*i] = tuningAudio.stereo[2*i+1] = float(sample);
        }
        assert(std::abs(dsp::estimateTuning(tuningAudio,cancelTuning)-offset) < .025);
    }
    Project arp, sequence;
    arp.length=.75;
    arp.hybrid=arp.separateBass=true;
    arp.chords={{0,.75,0,0,0,.8,{}}};
    sequence.chords={{0,.2,0,0,-1,.8,{36,60}}, {.25,.45,0,0,-1,.8,{36,64}},
                     {.5,.75,0,0,-1,.8,{36,67}}};
    auto overlapping=sequence;
    overlapping.chords[1].custom={36,60,64};
    preserveArpeggios(arp,overlapping);
    assert(arp.chords.size()==1);
    preserveArpeggios(arp,sequence);
    auto played=render(arp);
    assert(played.size()==3 && played[0].end==.2 && played[1].start==.25 &&
           played[1].notes==Notes{64} && played[2].notes==Notes{67});
    std::vector<dsp::Frame> frames(8);
    Project held;
    held.chords={{0,.2,-1,0,-1,1,{42}}, {.2,.24,-1,0,-1,1,{30,42}},
                 {.24,.64,-1,0,-1,1,{42}}};
    auto sustained=dsp::lowerVoice(held,frames,.08);
    assert(sustained.size()==1 && sustained.front().pitch==42 && sustained.front().end==.64);
    held.chords[1].custom={30};
    assert(dsp::lowerVoice(held,frames,.08).size()==2);
    held.chords={{0,.64,-1,0,-1,1,{42}}};
    frames[3].silent=true;
    auto cut=dsp::lowerVoice(held,frames,.08);
    assert(cut.size()==2 && cut.front().end==.24 && cut.back().start==.32);
    frames[3].silent=false;
    Audio quiet;
    quiet.rate=16000;
    quiet.stereo.resize(16000);
    assert(dsp::spectrum(quiet,.25,true).silent);
    quiet.stereo[8000]=.1f;
    quiet.stereo[8001]=-.1f;
    assert(!dsp::spectrum(quiet,.25,true).silent);
    frames[2].subMidi=frames[3].subMidi=42;
    Project attacks;
    attacks.chords={{.2,.32,0,0,-1,.8,{54}}, {.32,.6,0,0,-1,.8,{44}}};
    auto line=dsp::lowerVoice(attacks,frames,.08);
    assert(line.size()==2 && line[0].pitch==42 && line[0].start==.16 && line[0].end==.32);
    attacks.chords[0].custom={55};
    assert(dsp::lowerVoice(attacks,frames,.08).size()==1);
    Audio a;
    a.rate = 1000;
    a.stereo.assign(2000, .1f);
    auto check = [&](Notes left, Notes right, int root = -1) {
        Project input;
        input.chords = {{0,.5,0,0,-1,.8,left},{.5,1,0,0,-1,.8,right}};
        ChordBlock gap{0,1,root};
        recoverInterval(gap,input,a);
        return gap;
    };
    assert(check({56},{61}).custom.empty());
    assert(check({56,68},{56,68}).custom.empty());
    assert(check({56,61,65},{56,61,65}).custom.empty());
    assert(check({56,61},{56,61},1).custom.empty());
    auto pair = check({44,56,61,73},{44,56,61});
    assert(pair.label()=="G#+C#" && pair.root<0);
    Project p;
    p.hybrid=p.separateBass=p.bass=true;
    p.length=1;
    p.chords={pair};
    auto blocks=render(p);
    assert(blocks.size()==1 && blocks.front().notes==Notes({56,61}) && blocks.front().low==-1);
    p.transpose=1;
    assert(render(p).front().notes==Notes({57,62}));
    Project saved;
    std::filesystem::path path;
    bool high;
    int volume;
    assert(restore(serialize(p,"sample.wav",true,65),saved,path,high,volume));
    assert(!midi(p,120).empty() && midi(p,120)==midi(saved,120));
    std::fill(a.stereo.begin()+800,a.stereo.begin()+1120,0.f);
    assert(check({56,61},{56,61}).custom.empty());
}
