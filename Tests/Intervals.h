#pragma once
#include "Hybrid.h"
#include "ProjectStateManager.h"
#include "MidiGenerationEngine.h"
#include <cassert>

inline void testIntervals() {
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
