#pragma once
#include "WaveformViewer.h"
#include <set>
struct PianoRollViewer : WaveformViewer {
    int low = 36, high = 84;
    int y(int m) const { return 274 + (high - m) * (height - 470) / (high - low + 1); }
    int note(int py) const { return high - ((py - 273) * (high - low + 1)-1) / (height - 470); }
    void paint(Canvas g, const Project &p, const std::vector<Block> &blocks,
               const std::set<int> &selected) {
        low = std::max(0, (p.octave + 1) * 12 + p.transpose - 18);
        high = std::min(127, low + 43);
        for (auto &b : blocks) {
            if (b.low >= 0)
                low = std::min(low, b.low);
            for (int m : b.notes) {
                low = std::min(low, m);
                high = std::max(high, m);
            }
        }
        auto bass = p.bass && p.separateBass ? renderLead(p,true) : std::vector<LeadNote>{};
        for(auto n:bass){low=std::min(low,n.pitch); high=std::max(high,n.pitch);}
        auto lead=renderLead(p);
        for(auto n:lead){low=std::min(low,n.pitch); high=std::max(high,n.pitch);}
        for (int m = low; m <= high; m++) {
            bool black = std::string(names[m % 12]).size() > 1;
            g.box(238, y(m), width - 258, y(m - 1) - y(m) - 1, black ? RGB(22, 26, 37) : panel);
            if (m % 12 == 0)
                g.text(192, y(m) - 6, 46, 16, "C" + std::to_string(m / 12 - 1), muted);
        }
        auto clip = [&](double t) { return std::clamp(x(t), 238, width - 20); };
        for (int i = 0; i < int(p.chords.size()); i++) {
            auto &c = p.chords[i];
            int px = clip(c.start), w = clip(c.end) - px;
            if (w < 1)
                continue;
            Color col = c.root < 0 ? muted : colour(c.type);
            g.box(px, 210, w - 1, 56, selected.count(i) ? col : panel);
            g.box(px, 210, w - 1, 3, col);
            g.text(px, 215, w - 1, 25, p.neural ? std::to_string(c.custom.size()) + " notes" : c.label(), selected.count(i) ? bg : col);
            g.text(px, 240, w - 1, 21, std::to_string(int(c.confidence * 100)) + "%",
                   selected.count(i) ? bg : muted);
        }
        for (auto &b : blocks) {
            int px = clip(b.start), w = clip(b.end) - px;
            auto key = [&](int m, Color col) {
                g.box(px, y(m), std::max(0, w - 1), std::max(1, y(m - 1) - y(m) - 1), col);
            };
            for (int m : b.notes)
                key(m, p.neural?RGB(100,190,255):mint);
            if (b.low >= 0)
                key(b.low, RGB(255, 190, 100));
        }
        for(auto n:bass){
            int a=clip(n.start), b=clip(n.end);
            if(b>a)g.box(a,y(n.pitch),std::max(1,b-a-1),std::max(2,y(n.pitch-1)-y(n.pitch)-1),RGB(255,190,100));
        }
        for(auto n:lead){
            int a=clip(n.start), b=clip(n.end);
            if(b>a)g.box(a,y(n.pitch),std::max(1,b-a-1),std::max(2,y(n.pitch-1)-y(n.pitch)-1),RGB(205,148,255));
        }
    }
};
