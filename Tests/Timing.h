#pragma once
#include "MidiGenerationEngine.h"
#include <cassert>

// Parse exported SMF deltas independently of the production tick conversion.
inline void testTiming() {
    Project shortNotes;
    shortNotes.length = 2; shortNotes.bpm = 120; shortNotes.grid = 4;
    shortNotes.bassLine = shortNotes.melody = {{0,.44,42},{.44,.55,44},{.55,1.04,46}};
    for (bool bass : {false,true}) {
        auto line = renderLead(shortNotes,bass);
        assert(line.size() == 3 && line[1].pitch == 44);
        assert(line[0].end == .44 && line[1].start == .44);
        assert(line[1].end == .55 && line[2].start == .55 && line[2].end == 1);
    }
    shortNotes.chords = {{0,.44,0,0},{.44,.55,5,0},{.55,1.04,7,0}};
    auto harmony = render(shortNotes);
    assert(harmony.size() == 3 && harmony[1].start == .44 && harmony[1].end == .55);
    Project p;
    p.bpm = 120;
    p.length = 3600;
    p.hybrid = p.separateBass = p.bass = p.includeMelody = true;
    for (double t : {.5, 2., 3599.25}) {
        p.chords.push_back({t,t+.5,0,0,0,1,{60}});
        p.bassLine.push_back({t,t+.5,36});
        p.melody.push_back({t,t+.5,72});
    }
    auto check = [&](unsigned tempoUs, unsigned finish, std::vector<unsigned> edges) {
        const auto bytes = midi(p,150);
        assert(bytes.at(11)==4 && bytes.at(12)==1 && bytes.at(13)==224);
        size_t pos = 14;
        auto read = [&](unsigned n) {
            unsigned v = 0;
            while (n--) v = (v<<8) | bytes.at(pos++);
            return v;
        };
        auto vlq = [&] {
            unsigned v = 0, byte;
            do {
                byte = read(1);
                v = (v<<7) | (byte&127);
            } while (byte&128);
            return v;
        };
        bool foundTempo = false;
        for (unsigned track=0; track<4; ++track) {
            auto tag = read(4);
            assert(tag==0x4d54726b);
            auto length = read(4);
            auto end = pos+length;
            unsigned tick = 0;
            bool ended = false;
            std::vector<unsigned> times;
            while (pos<end) {
                tick += vlq();
                auto status = read(1);
                if (status==255) {
                    auto type = read(1);
                    auto size = vlq();
                    if (type==81) {
                        auto us = read(size);
                        assert(track==0 && !tick && size==3 && us==tempoUs);
                        foundTempo = true;
                    } else {
                        pos += size;
                        if (type==47) {
                            assert(!size && tick==finish && pos==end);
                            ended = true;
                        }
                    }
                } else {
                    assert(track && status==(times.size()%2 ? 128u : 144u)+track-1);
                    times.push_back(tick);
                    pos += 2;
                }
            }
            assert(ended && (track ? times==edges : times.empty()));
        }
        assert(foundTempo && pos==bytes.size());
    };
    // Source seconds locked at 150 BPM, including initial and final rests.
    check(400000,4320000,{600,1200,2400,3000,4319100,4319700});
    p.lockSeconds=false;
    const std::vector<unsigned> source{480,960,1920,2400,3455280,3455760};
    check(500000,3456000,source); // Original
    p.sync=true;
    check(400000,3456000,source); // Host
    p.from=.75;
    p.to=2.25;
    check(400000,1440,{0,240,1200,1440});
    p.from=.9999; // first note clips to less than half a tick
    check(400000,1200,{960,1200});
    p.from=0; p.to=0; p.sync=false;
    p.bpm=123.45;
    const unsigned us=486027;
    auto edge=[&](double t){return unsigned(std::round(t*480000000./us));};
    check(us,edge(3600),{edge(.5),edge(1),edge(2),edge(2.5),edge(3599.25),edge(3599.75)});
    p.bpm=120; p.grid=4; p.offset=.125; p.to=3;
    check(500000,2880,{600,1080,2040,2520});
}
