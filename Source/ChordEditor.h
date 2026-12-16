#pragma once
#include "MidiGenerationEngine.h"
#include <set>
struct ChordEditor {
    std::set<int> selected;
    std::vector<Project> undo, redo;
    void reset() {
        undo.clear();
        redo.clear();
        selected.clear();
    }
    void checkpoint(const Project &p) {
        if (undo.size() >= 48)
            undo.erase(undo.begin());
        undo.push_back(p);
        redo.clear();
    }
    void history(Project &p, bool forward) {
        auto &src = forward ? redo : undo;
        if (src.empty())
            return;
        (forward ? undo : redo).push_back(p);
        p = std::move(src.back());
        src.pop_back();
        selected.clear();
    }
    int hit(const Project &p, double t) {
        for (int i = 0; i < int(p.chords.size()); i++)
            if (t >= p.chords[i].start && t < p.chords[i].end)
                return i;
        return -1;
    }
    void add(Project &p, double t) {
        auto &v = p.chords;
        if (t < 0 || t >= p.length || hit(p, t) >= 0)
            return;
        auto it = std::lower_bound(v.begin(), v.end(), t,
                                   [](const ChordBlock &c, double t) { return c.start < t; });
        auto end = std::min(t + 240 / tempo(p), it == v.end() ? p.length : it->start);
        int i = int(it - v.begin());
        v.insert(it, {t, end, 0, 0, 0, 1});
        selected = {i};
    }
    void split(Project &p, double t) {
        int i = hit(p, t);
        if (i < 0)
            return;
        auto &v = p.chords;
        ChordBlock next = v[i];
        if (t - next.start < .01 || next.end - t < .01)
            return;
        next.start = t;
        v[i].end = t;
        v.insert(v.begin() + i + 1, next);
        selected = {i + 1};
    }
    void merge(Project &p) {
        if (selected.empty())
            return;
        int i = *selected.begin(), j = *selected.rbegin();
        if (j - i + 1 != int(selected.size()))
            return;
        auto &v = p.chords;
        if (p.neural) {
            std::set<int> pitches;
            for (int index : selected)
                pitches.insert(v[index].custom.begin(), v[index].custom.end());
            v[i].custom.assign(pitches.begin(), pitches.end());
        }
        v[i].end = v[j].end;
        v.erase(v.begin() + i + 1, v.begin() + j + 1);
        selected = {i};
    }
    void move(Project &p, int i, int edge, double amount) {
        auto &v = p.chords;
        if (i < 0 || i >= int(v.size()))
            return;
        auto &c = v[i];
        if (c.end - c.start < .02)
            return;
        double lo = i ? v[i - 1].end : 0, hi = i + 1 < int(v.size()) ? v[i + 1].start : p.length;
        if (edge < 0)
            c.start = std::clamp(c.start + amount, lo, c.end - .01);
        else if (edge > 0)
            c.end = std::clamp(c.end + amount, c.start + .01, hi);
        else {
            double d = std::clamp(amount, lo - c.start, hi - c.end);
            c.start += d;
            c.end += d;
        }
    }
    // An interval without a chord template has no default voicing to reset.
    static bool canEditTemplate(const ChordBlock &c) {
        return c.root >= 0 || c.custom.empty();
    }
    void toggle(Project &p, int i, int pitch) {
        if (i < 0 || size_t(i) >= p.chords.size() || pitch < 0 || pitch > 127)
            return;
        auto &c = p.chords[i];
        if (c.root < 0 && c.custom.empty())
            return;
        if (c.custom.empty()) {
            Project copy = p;
            copy.transpose = 0;
            copy.grid = 0;
            copy.monitor.shift=0;
            for (auto &b : render(copy))
                if (b.start == c.start)
                    c.custom = b.notes;
        }
        auto it = std::find(c.custom.begin(), c.custom.end(), pitch);
        if (it == c.custom.end())
            c.custom.push_back(pitch);
        else if (c.custom.size() > 1)
            c.custom.erase(it);
        std::sort(c.custom.begin(), c.custom.end());
    }
};
