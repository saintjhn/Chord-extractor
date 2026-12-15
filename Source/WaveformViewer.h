#pragma once
#include "MidiGenerationEngine.h"
#include <functional>
#include <windows.h>
using Color = COLORREF;
constexpr Color bg = RGB(15, 18, 26), panel = RGB(28, 33, 46), muted = RGB(151, 166, 192),
                ink = RGB(231, 237, 251), mint = RGB(103, 231, 190);
inline Color colour(int type) {
    if (type == 0)
        return mint;
    if (type == 1)
        return RGB(149, 155, 255);
    if (type == 2 || type == 17)
        return RGB(255, 131, 150);
    if (type == 12 || type == 13)
        return RGB(97, 191, 255);
    return RGB(255, 190, 100);
}
struct Canvas {
    HDC dc;
    void box(int x, int y, int w, int h, Color c) {
        if (w <= 0 || h <= 0)
            return;
        RECT r{x, y, x + w, y + h};
        SetDCBrushColor(dc, c);
        FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    }
    void text(int x, int y, int w, int h, std::string s, Color c = ink, bool center = true) {
        if (w < 6)
            return;
        RECT r{x, y, x + w, y + h};
        SetTextColor(dc, c);
        DrawTextA(dc, s.c_str(), -1, &r,
                  DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (center ? DT_CENTER : DT_LEFT) |
                      DT_END_ELLIPSIS);
    }
};
struct WaveformViewer {
    int width = 1000, height = 660;
    double left = 0, span = 1;
    int x(double t) const { return 238 + int((t - left) * (width - 258) / span); }
    double time(int px) const { return left + span * (px - 238) / (width - 258); }
    void draw(Canvas g, const Project &p, const Audio *a) {
        g.box(238, 91, width - 258, 112, panel);
        if (a)
            for (int i = 238; i < width - 20; i++) {
                size_t start = size_t(std::max(0., time(i)) * a->rate / 256);
                size_t end = size_t(time(i + 1) * a->rate / 256) + 1;
                float peak = 0;
                for (size_t j = start; j < std::min(end, a->peaks.size()); j++)
                    peak = std::max(peak, a->peaks[j]);
                int h = int(peak * 49);
                g.box(i, 147 - h, 1, 1 + 2 * h, RGB(81, 183, 174));
            }
        double bar = 60. / tempo(p) * (p.meter ? p.meter : 4);
        int step = std::max(1, int(ceil(115. * span / bar / (width - 258))));
        for (int j = std::max(0, int((left - p.offset) / bar)); j * bar + p.offset < left + span;
             j += step) {
            double t = j * bar + p.offset;
            int pos = x(t);
            if (pos < 238)
                continue;
            g.box(pos, 90, 1, 113, RGB(60, 77, 92));
            g.text(pos + 4, 65, 112, 23,
                   std::string(p.meter ? "" : "~") + std::to_string(j + 1) + "   " +
                       std::to_string(int(t * 10) / 10) + "." + std::to_string(int(t * 10) % 10) + "s",
                   muted, false);
        }
    }
};
