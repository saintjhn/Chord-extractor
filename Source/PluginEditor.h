#include "MidiDrag.h"
#pragma once
#include "Session.h"
#include "ChordEditor.h"
#include "PianoRollViewer.h"
#include "public.sdk/source/common/pluginview.h"
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>
#include "AudioDropTarget.h"
struct DragSource final : IDropSource {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_IDropSource)
            return E_NOINTERFACE;
        *out = this;
        AddRef();
        return S_OK;
    }
    ULONG refs = 1;
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        auto n = --refs;
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape, DWORD keys) override {
        return escape ? DRAGDROP_S_CANCEL : (keys & MK_LBUTTON) ? S_OK : DRAGDROP_S_DROP;
    }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
inline bool dragFile(const std::filesystem::path &path) {
    if (FAILED(OleInitialize(nullptr)))
        return false;
    IShellItem *item = nullptr;
    IDataObject *data = nullptr;
    bool ok = false;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item)))) {
        if (SUCCEEDED(item->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data)))) {
            DWORD effect = 0;
            auto source = new DragSource;
            ok = DoDragDrop(data, source, DROPEFFECT_COPY, &effect) == DRAGDROP_S_DROP && (effect & DROPEFFECT_COPY);
            source->Release();
            data->Release();
        }
        item->Release();
    }
    OleUninitialize();
    return ok;
}
class PluginEditor final : public Steinberg::CPluginView, public PianoRollViewer, public ChordEditor {
    Session &s;
    HWND win = nullptr;
    bool oleReady = false;
    bool registered = false;
    HFONT font = nullptr;

    RECT engineRect() const { return {width - 348, height - 57, width - 197, height - 23}; }
    int lane=1;
    int seen = -1;
    double paintedPosition=-1, paintedTempo=-1;
    bool paintedBusy=false;
    int paintedMode=-1;
    std::string paintedStatus;
    double zoom = 1;
    struct Button {
        RECT rect;
        std::function<void()> action;
    };
    std::vector<Button> buttons;
    static std::string bpmText(double bpm) {
        const int tenth = int(std::round(bpm*10));
        return std::to_string(tenth/10) + (tenth%10 ? "." + std::to_string(tenth%10) : "");
    }
    Bytes exportSnapshot() {
        auto bytes = midi(s.p, s.host.load());
        if (bytes.empty()) s.status = "No MIDI notes. Check Analyze, export range and Grid.";
        return bytes;
    }
    void file(bool save) {
        // Freeze both timing and notes before entering the modal file picker.
        const auto bytes = save ? exportSnapshot() : Bytes{};
        if (save && bytes.empty()) return;
        wchar_t name[32768] = {};
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = win;
        dialog.lpstrFile = name;
        dialog.nMaxFile = 32768;
        dialog.lpstrFilter = save ? L"MIDI\0*.mid\0" : L"Audio\0*.wav;*.mp3\0";
        dialog.lpstrDefExt = save ? L"mid" : nullptr;
        dialog.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        if (save) {
            if (GetSaveFileNameW(&dialog))
                s.status = saveMidi(name, bytes) ? "MIDI saved" : "Write failed";
        } else if (GetOpenFileNameW(&dialog))
            s.launch(name, false);
    }
    void drag() {
        const auto bytes = exportSnapshot();
        if (bytes.empty()) return;
        std::error_code error;
        auto folder = std::filesystem::temp_directory_path(error);
        s.status = !error && dragMidi(folder, bytes, dragFile) ? "MIDI dropped" : "Use Export MIDI";
    }
    void paint(Canvas g) {
        paintedPosition=s.position;
        paintedTempo=s.host;
        paintedBusy=s.busy;
        paintedMode=s.mode;
        paintedStatus=s.status;
        auto &p = s.p;
        if (seen != s.revision) {
            moving = -1;
            seen = s.revision;
            lane=1;
            reset();
            left = 0;
            zoom = 1;
        }
        span = std::max(.01, p.length / zoom);
        left = std::clamp(left, 0., std::max(0., p.length - span));
        g.box(0, 0, width, height, bg);
        buttons.clear();
        auto button = [&](int x, int y, int w, std::string label, std::function<void()> fn,
                          bool on = false) {
            g.box(x, y, w, 34, on ? mint : panel);
            g.text(x + 3, y, w - 6, 34, label, on ? bg : ink);
            buttons.push_back({{x, y, x + w, y + 34}, fn});
        };
#ifdef CE_CAPTURE
        auto &rec=s.recorder;
        g.box(18,15,151,34,rec.pending?RGB(193,46,74):RGB(89,35,53));
        g.text(18,15,151,34,rec.pending?(rec.running?"Stop recording":"Saving WAV"):"FX   /   Record");
#else
        g.text(18, 15, 155, 34, "CHORD EXTRACTOR", mint, false);
#endif
        button(176, 15, 105, "Load Audio", [this] { file(false); });
        button(
            288, 15, 90,
#ifdef CE_CAPTURE
            rec.pending ? "Stop" :
#endif
            s.busy ? "Cancel" : "Analyze",
            [this] {
                if (s.audio)
                    s.launch(s.path, true);
            },
            true);
        button(385, 15, 132, s.hybrid ? "Hybrid" : s.useAI ? "AI Notes" : s.high ? "High Accuracy" : "Fast Mode", [this] {
            if (s.hybrid) s.hybrid = s.useAI = s.high = false;
            else if (s.useAI) s.hybrid = true;
            else if (s.high) s.useAI = true;
            else s.high = true;
        }, s.useAI);
        g.text(524, 15, 110, 34, p.bpm ? bpmText(p.bpm) + " BPM" : "BPM ?", muted);
        g.text(634, 15, 96, 34,
               p.key < 0 ? "Key ?"
                         : std::string(names[p.key % 12]) + (p.key < 12 ? " major" : " minor"));
        button(width - 252, 15, 108, "Drag MIDI", [this] { drag(); });
        button(width - 137, 15, 117, "Export MIDI", [this] { file(true); }, true);
        draw(g, p, s.audio.get());
        if (s.busy) {
            g.box(238, 203, width-258, 6, panel);
            g.box(238, 203, (width-258)*s.progress.load()/100, 6, mint);
        }
        if (!s.audio)
            g.text(238, 95, width - 258, 100, s.status, muted);
#ifdef CE_CAPTURE
        if(rec.pending){
            g.box(238,65,width-258,143,panel);
            auto count=rec.head.load(),rate=rec.rate.load();
            auto bins=rate>=8000?count/(rate/50):0;
            int w=width-258;
            unsigned first=bins>unsigned(w)?bins-w:0;
            for(unsigned k=first;k<bins;++k){
                int h=rec.peaks[k%1024].load()/2;
                g.box(238+int(k-first),149-h,1,1+2*h,RGB(255,111,135));
            }
            g.text(245,66,w-12,25,count?"REC  "+std::to_string(count/rate)+" s   /   Stereo   /   "+std::to_string(rate)+" Hz":"Waiting for mixer input",ink,false);
        }
#endif
        static const std::vector<Block> empty;
        auto *playback = s.current.load();
        PianoRollViewer::paint(g, p, playback ? playback->blocks : empty, selected);
        int pos = x(s.position);
        if (pos >= 238 && pos < width - 20)
            g.box(pos, 90, 2, height - 286, ink);
        int bottom = height - 144;
        int w = (width - 40) / 9;
        auto row = [&](int i, std::string label, std::function<void()> fn, bool on = false) {
            button(20 + i % 9 * w, bottom + i / 9 * 41, w - 6, label, fn, on);
        };
        row(0, "Play Audio", [this] { s.mode = 1; }, s.mode == 1);
        row(1, "Play MIDI", [this] { s.mode = 2; }, s.mode == 2);
        row(2, "Pause", [this] { s.mode = 0; });
        row(3, "Stop", [this] {
            s.mode = 0;
            s.seek = 0;
        });
        row(4, "Vol " + std::to_string(s.volume.load()), [this] { s.volume = (s.volume + 5) % 105; });
        row(5, p.grid ? "Grid 1/" + std::to_string(p.grid) : "Grid Off", [&p] {
            p.grid = p.grid == 32 ? 0 : p.grid ? p.grid * 2 : 4;
        });
        row(6, "Semi " + std::to_string(p.transpose),
            [&p] { p.transpose = p.transpose >= 12 ? -12 : p.transpose + 1; });
        row(7, "Oct " + std::to_string(p.octave), [&p] { p.octave = p.octave == 7 ? 1 : p.octave + 1; });
        row(8, "Vel " + std::to_string(p.velocity),
            [&p] { p.velocity = p.velocity >= 127 ? 1 : std::min(127, p.velocity + 5); });
        if (p.neural) {
            for (int i = 9; i <= 12; ++i) row(i, i == 9 ? "AI Notes" : "-", [] {});
        } else {
        row(9, p.simple ? "Triads" : "Extended", [&p] { p.simple = !p.simple; });
        row(10, "Voice lead", [&p] { p.lead = !p.lead; }, p.lead);
        row(11, "Inversions", [&p] { p.invert = !p.invert; }, p.invert);
        row(12, "Bass track", [&p] { p.bass = !p.bass; }, p.bass);
        }
        row(
            13, p.sync ? (paintedTempo > 0 ? "Host " + bpmText(paintedTempo) : "Host ?") :
                p.lockSeconds ? (paintedTempo > 0 ? "FL " + bpmText(paintedTempo) : "FL (no BPM)") : "Original",
            [&p] {
                if (p.sync) { p.sync = false; p.lockSeconds = true; }
                else if (p.lockSeconds) p.lockSeconds = false;
                else p.sync = true;
            }, p.sync || p.lockSeconds);
        row(14, "Zoom -", [this] { zoom = std::max(1., zoom / 2); });
        row(15, "Zoom +", [this] {
            zoom = std::min(2048., zoom * 2);
            left = std::max(0., s.position.load() - span / 4);
        });
        row(16, "<", [this] { left -= span * .7; });
        row(17, ">", [this] { left += span * .7; });
        auto &m=p.monitor;
        int y=bottom-41;
        auto col=[&](int i){return 20+(width-40)*i/12;};
        auto monitorButton=[&](int i,std::string label,std::function<void()> fn,bool on=false){
            button(col(i),y,col(i+1)-col(i)-4,label,fn,on);
        };
        monitorButton(0,"Play Mix",[this]{s.mode=3;},s.mode==3);
        monitorButton(1,s.mode==4?"A Audio":s.mode==5?"B MIDI":"A / B",[this]{s.mode=s.mode==4?5:4;},s.mode>=4);
        monitorButton(2,"MIDI "+std::to_string(m.blend)+"%",[&m]{m.blend=m.blend>=100?0:std::min(100,m.blend+10);});
        g.box(16,60,173,height-260,RGB(20,25,36));
        g.text(25,63,154,22,"TRACKS   /   MIXER",muted,false);
        const Color colors[]={RGB(81,183,174),p.neural?RGB(100,190,255):mint,RGB(255,190,100),RGB(205,148,255)};
        const int stride=(height-290)/4;
        for(int i=0;i<4;i++){
            int top=88+i*stride, bit=1<<i;
            std::string label=i==0?"Original":i==1?(p.neural?"AI Notes":"Chords"):i==2?"Bass":"Melody";
            bool enabled=i==1?p.includeHarmony:i==2?p.bass&&!p.neural:p.includeMelody;
            button(24,top,100,label,[this,i,&p]{
                if(i==2 && !p.neural) p.bass=true;
                if(i==3) p.includeMelody=true;
                if(i && !(i==2 && p.neural))lane=i;
            });
            g.box(24,top,4,34,colors[i]);
            if(lane==i)g.box(28,top+31,96,3,colors[i]);
            if(i && !(i==2 && p.neural))button(128,top,52,"MIDI",[&p,i]{
                bool &flag=i==1?p.includeHarmony:i==2?p.bass:p.includeMelody;
                flag=!flag;
            },enabled);
            button(24,top+36,80,std::to_string(m.level[i])+"%",[&m,i]{
                m.level[i]=m.level[i]>=100?0:std::min(100,m.level[i]+10);
            });
            button(108,top+36,34,"S",[&m,bit]{m.solo^=bit;},m.solo&bit);
            button(146,top+36,34,"M",[&m,bit]{m.mute^=bit;},m.mute&bit);
        }
        g.box(col(3),y,col(9)-col(3)-4,34,RGB(20,25,36));
        g.text(col(3)+6,y,col(9)-col(3)-16,34,lane==3?"MELODY    Click: draw / retune    Right: erase":lane==2?
            (p.separateBass ? "BASS    Click: draw / retune    Right: erase" : "BASS    Click row to set bass pitch class"):"PIANO ROLL    Click notes to edit    Ctrl + click to select",colors[lane]);
        monitorButton(9,std::to_string(m.shift)+" ms",[&m]{m.shift=0;},m.shift!=0);
        monitorButton(10,"Loop",[&m]{m.loop=!m.loop;},m.loop);
        monitorButton(11,"Full loop",[&m]{m.begin=m.end=0;});
        if(m.end>0){
            for(double mark:{m.begin,m.end}){
                int px=x(mark);
                if(px>=238 && px<=width-20) g.box(px-1,91,2,112,mint);
            }
        }
        button(width - 191, height - 57, 80, "Undo", [this] { history(s.p, false); });
        button(width - 105, height - 57, 80, "Redo", [this] { history(s.p, true); });
        auto seconds = [](double t) {
            auto n = int(round(t * 100));
            return std::to_string(n / 100) + "." + (n % 100 < 10 ? "0" : "") + std::to_string(n % 100) + "s";
        };
        double covered = 0;
        if (playback)
            for (const auto &block : playback->blocks)
                if (!block.notes.empty()) covered += block.end - block.start;
        const auto badge = engineRect();
        using Backend = Session::Backend;
        const bool failed = s.backend == Backend::Fallback;
        g.box(badge.left, badge.top, 151, 34, failed ? RGB(152,36,55) : panel);
        g.text(badge.left, badge.top, 151, 34,
               failed ? "AI error / DSP" : s.backend == Backend::AI ? "AI active" :
               s.backend == Backend::DSP ? "DSP only" : "Not tested",
               s.backend == Backend::AI ? mint : ink);
        g.text(20, height - 57, width - 378, 30,
               (p.length > 0 ? "Audio " + seconds(p.length) + (p.neural ? "   |   Notes " : "   |   Chords ") + seconds(covered)
                   + (p.to > 0 ? "   |   Range " + seconds(p.from) + " - " + seconds(p.to)
                               : "   |   Full song") + "   |   " : "") +
               s.status + (s.busy ? " " + std::to_string(s.progress.load()) + "%" : p.neural ? "   |   Click notes to edit" : "   |   Right-click chords to edit"),
               muted, false);
    }
    int moving = -1, edge = 0;
    double anchor = 0;
    void context(double t) {
        auto &p = s.p;
        HMENU menu = CreatePopupMenu();
        auto item = [&](int code, const char *name) { AppendMenuA(menu, MF_STRING, code, name); };
        if (!p.neural) item(1, "Add C in gap");
        item(2, "Split here");
        item(3, "Merge selection");
        item(4, "Delete selection");
        if (!p.neural) item(5, "No chord");
        item(6, "Export selection");
        item(7, "Export full song");
        const bool templateOnly = std::all_of(selected.begin(),selected.end(),
            [&](int i){ return canEditTemplate(p.chords[i]); });
        if (!p.neural && templateOnly) item(8, "Reset manual notes");
        for (int j = 0; !p.neural && j < 3; j++) {
            if (j != 0 && !templateOnly) continue;
            HMENU sub = CreatePopupMenu();
            for (int k = 0; k < (j == 1 ? int(types.size()) : 12); k++)
                AppendMenuA(sub, MF_STRING, 100 * (j + 1) + k,
                            j == 1 ? (k ? types[k].name : "Major") : names[k]);
            AppendMenuA(menu, MF_POPUP, (UINT_PTR)sub, j == 0 ? "Root" : j == 1 ? "Quality" : "Bass");
        }
        POINT pt;
        GetCursorPos(&pt);
        const auto revision = s.revision;
        int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win, nullptr);
        DestroyMenu(menu);
        if (!cmd || revision != s.revision || s.busy)
            return;
        checkpoint(p);
        if (cmd == 1)
            add(p, t);
        if (cmd == 2)
            split(p, t);
        if (cmd == 3)
            merge(p);
        if (cmd == 4) {
            for (auto i = selected.rbegin(); i != selected.rend(); i++)
                p.chords.erase(p.chords.begin() + *i);
            selected.clear();
        }
        if (cmd == 6 && !selected.empty()) {
            p.from = p.chords[*selected.begin()].start;
            p.to = p.chords[*selected.rbegin()].end;
        }
        if (cmd == 7)
            p.from = p.to = 0;
        if (cmd >= 100 || cmd == 5 || cmd == 8)
            for (int i : selected) {
                auto &c = p.chords[i];
                if (cmd == 5)
                    c.root = c.bass = -1;
                if (cmd / 100 == 1) {
                    if (c.root == c.bass)
                        c.bass = cmd % 100;
                    c.root = cmd % 100;
                }
                if (cmd / 100 == 2)
                    c.type = cmd % 100;
                if (cmd / 100 == 3)
                    c.bass = cmd % 100;
                c.confidence = 1;
                c.custom.clear();
            }
        s.publish();
    }
    void mouse(int px, int py, bool right) {
        auto &p = s.p;
        POINT pt{px, py};
        for (size_t j = 0; j < buttons.size(); j++)
            if (PtInRect(&buttons[j].rect, pt)) {
                auto action = buttons[j].action;
                if ((j >= 10 && j <= 18) || (j>=25 && j+2<buttons.size()))
                    checkpoint(p);
                action();
                s.publish();
                return;
            }
        if(px<238 || px>=width-20)return;
        double t = time(px);
        if (py >= 90 && py <= 205) {
            double at=std::clamp(t,0.,p.length);
            auto &m=p.monitor;
            if ((GetKeyState(VK_CONTROL)&0x8000) && p.length>0) {
                checkpoint(p);
                p.offset = right ? 0. : at;
                s.status = "Grid origin " + std::to_string(std::llround(p.offset*1000)) + " ms";
                s.publish();
            } else if ((GetKeyState(VK_SHIFT)&0x8000) && p.length>=.01) {
                checkpoint(p);
                if(right) {
                    if(at-m.begin<.01) m.begin=0;
                    m.end=std::max(.01,at);
                } else {
                    m.begin=std::min(at,p.length-.01);
                    if(m.end-m.begin<.01) m.end=p.length;
                }
                m.loop=true;
                s.publish();
                s.seek=m.begin;
            } else s.seek=at;
            return;
        }
        if(py>=274) t-=p.monitor.shift*.001;
        if (py < 210 || py >= height - 196 || t < 0 || t >= p.length)
            return;
        if(py>=274 && (lane==3 || (lane==2 && p.separateBass))){
            auto &line = lane==2 ? p.bassLine : p.melody;
            int pitch=std::clamp(note(py)-p.transpose-12*(p.octave-4),0,127);
            auto it=std::lower_bound(line.begin(),line.end(),t,
                [](const LeadNote &n,double pos){return n.end<=pos;});
            checkpoint(p);
            if(it!=line.end() && it->start<=t){
                if(right)line.erase(it);
                else it->pitch=pitch;
            }else if(!right){
                double end=std::min(it==line.end()?p.length:it->start,t+60./tempo(p));
                if(end>t)line.insert(it,{t,end,pitch});
            }
            s.publish();
            return;
        }
        int i = hit(p, t);
        if(py>=274 && lane==2 && !p.neural && i>=0){
            checkpoint(p);
            // A bass correction should not revoice the upper notes.
            if(p.chords[i].root>=0 && p.chords[i].custom.empty()){
                Project copy=p;
                copy.grid=copy.transpose=copy.monitor.shift=0;
                for(auto &b:render(copy))if(b.start==p.chords[i].start)p.chords[i].custom=b.notes;
            }
            p.chords[i].bass=(note(py)-p.transpose+120)%12;
            p.bass=true;
            s.publish();
            return;
        }
        bool multi = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (!multi && !(right && selected.count(i)))
            selected.clear();
        if (i >= 0) {
            if (multi && selected.count(i) && !right)
                selected.erase(i);
            else
                selected.insert(i);
        }
        if (right) {
            context(t);
            return;
        }
        if (i < 0)
            return;
        if (py >= 274) {
            checkpoint(p);
            toggle(p, i, note(py) - p.transpose - ((p.neural || (p.hybrid && p.chords[i].root < 0)) ? 12*(p.octave-4) : 0));
            s.publish();
            return;
        }
        moving = i;
        anchor = t;
        SetCapture(win);
        edge = abs(px - x(p.chords[i].start)) < 6 ? -1 : abs(px - x(p.chords[i].end)) < 6 ? 1 : 0;
    }
    static LRESULT CALLBACK handle(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        auto *view = (PluginEditor *)GetWindowLongPtrW(h, GWLP_USERDATA);
        if (!view)
            return DefWindowProcW(h, msg, wp, lp);
        auto &s = view->s;
        try {
            if (msg == WM_LBUTTONDOWN) {
                const auto badge = view->engineRect();
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                if (PtInRect(&badge, pt)) {
                    std::string report;
                    {
                        std::lock_guard guard(s.lock);
                        report = s.engineReport;
                    }
                    if (report.empty()) report = "Run Analyze in Hybrid or AI Notes to test ONNX Runtime.";
                    report += "\r\n\r\nPress Ctrl+C to copy this report.";
                    MessageBoxA(h, report.c_str(), "Chord Extractor - Last analysis", MB_OK | MB_ICONINFORMATION);
                    return 0;
                }
            }
            if (msg == WM_MOUSEWHEEL) {
                InvalidateRect(h,nullptr,FALSE);
                std::lock_guard guard(s.lock);
                if (s.busy || view->seen != s.revision)
                    return 0;
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ScreenToClient(h, &pt);
                int direction = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1;
                auto &p = s.p;
                if(view->lane==3 && (wp&MK_CONTROL) && pt.x>=238 && pt.y>=274 && pt.y<view->height-196) {
                    double t=view->time(pt.x)-p.monitor.shift*.001;
                    auto it=std::lower_bound(p.melody.begin(),p.melody.end(),t,
                        [](const LeadNote &n,double pos){return n.end<=pos;});
                    if(it==p.melody.end() || it->start>t)return 0;
                    double limit=it+1==p.melody.end()?p.length:(it+1)->start;
                    view->checkpoint(p);
                    it->end=std::clamp(it->end+direction*.025,std::min(limit,it->start+.025),limit);
                } else if(pt.x>=24 && pt.x<104 && pt.y>=88 && pt.y<view->height-202){
                    int index=(pt.y-88)/((view->height-290)/4);
                    if(index<4) p.monitor.level[index]=std::clamp(p.monitor.level[index]+direction,0,100);
                } else if(pt.y>=view->height-185 && pt.y<view->height-151 && pt.x>=20) {
                    int col=(pt.x-20)*12/(view->width-40);
                    auto &m=p.monitor;
                    if(col==9) {
                        view->checkpoint(p);
                        m.shift=std::clamp(m.shift+direction*((wp&MK_CONTROL)?10:1),-500,500);
                    } else if(col==2) {
                        int &value=m.blend;
                        value=std::clamp(value+direction,0,100);
                    }
                } else if (pt.y < 60 && pt.x >= 524 && pt.x < 634) {
                    view->checkpoint(p);
                    p.bpm = std::clamp(std::round(tempo(p)*10 + direction*((wp&MK_CONTROL)?1:10))/10., 30., 300.);
                } else if (pt.y >= view->height - 144 && pt.y < view->height - 110) {
                    int index = (pt.x - 20) / ((view->width - 40) / 9);
                    if (index == 4)
                        s.volume = std::clamp(s.volume.load() + direction, 0, 100);
                    if (index >= 6 && index <= 8)
                        view->checkpoint(p);
                    if (index == 6)
                        p.transpose = std::clamp(p.transpose + direction, -12, 12);
                    if (index == 7)
                        p.octave = std::clamp(p.octave + direction, 1, 7);
                    if (index == 8)
                        p.velocity = std::clamp(p.velocity + direction, 1, 127);
                } else {
                    double pivot = view->time(pt.x);
                    view->zoom = std::clamp(view->zoom * (direction > 0 ? 2. : .5), 1., 2048.);
                    view->left = pivot - (pivot - view->left) * p.length / view->zoom / view->span;
                    return 0;
                }
                s.publish();
                return 0;
            }
            if (msg == WM_TIMER) {
                std::lock_guard guard(s.lock);
                if(s.busy || view->paintedBusy || view->seen!=s.revision ||
                   view->paintedPosition!=s.position || view->paintedMode!=s.mode ||
                   view->paintedTempo!=s.host || view->paintedStatus!=s.status)
                    InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
            if (msg == WM_ERASEBKGND)
                return 1;
            if (msg == WM_PAINT) {
                PAINTSTRUCT ps;
                auto dest = BeginPaint(h, &ps);
                HDC dc = CreateCompatibleDC(dest);
                auto bmp = CreateCompatibleBitmap(dest, view->width, view->height);
                auto old = SelectObject(dc, bmp);
                SelectObject(dc, view->font);
                SetBkMode(dc, TRANSPARENT);
                {
                    std::lock_guard guard(s.lock);
                    view->paint({dc});
                }
                BitBlt(dest, 0, 0, view->width, view->height, dc, 0, 0, SRCCOPY);
                SelectObject(dc, old);
                DeleteObject(bmp);
                DeleteDC(dc);
                EndPaint(h, &ps);
                return 0;
            }
            if (msg == WM_DROPFILES || msg == AudioDropTarget::receive) {
                wchar_t file[32768]{};
                auto drop = reinterpret_cast<HDROP>(wp);
                auto length = DragQueryFileW(drop, 0, nullptr, 0);
                bool valid = length > 0 && length < 32768 &&
                             DragQueryFileW(drop, 0, file, 32768) == length;
                if (msg == WM_DROPFILES) DragFinish(drop);
                std::lock_guard guard(s.lock);
                if (s.busy) return 0;
                auto ext = std::filesystem::path(file).extension().wstring();
                if (!valid || (_wcsicmp(ext.c_str(), L".wav") && _wcsicmp(ext.c_str(), L".mp3"))) {
                    s.status = "Choose a WAV or MP3 file";
                    return 0;
                }
                s.launch(file, false);
                return msg == AudioDropTarget::receive;
            }
            if (msg == WM_CAPTURECHANGED) {
                view->moving = -1;
                return 0;
            }
            if (msg == WM_LBUTTONUP && view->moving >= 0) {
                std::lock_guard guard(s.lock);
                double amount = view->time(GET_X_LPARAM(lp)) - view->anchor;
                if (!s.busy && view->seen == s.revision && std::abs(amount) > .001) {
                    view->checkpoint(s.p);
                    InvalidateRect(h,nullptr,FALSE);
                    view->move(s.p, view->moving, view->edge, amount);
                    s.publish();
                }
                view->moving = -1;
                ReleaseCapture();
                return 0;
            }
            if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN) {
                std::lock_guard guard(s.lock);
#ifdef CE_CAPTURE
                if(s.recorder.pending && msg==WM_LBUTTONDOWN && GET_Y_LPARAM(lp)>=15 &&
                   GET_Y_LPARAM(lp)<49 && GET_X_LPARAM(lp)>=288 && GET_X_LPARAM(lp)<378){
                    s.recorder.running=false;
                    return 0;
                }
                if(msg==WM_LBUTTONDOWN && GET_X_LPARAM(lp)>=18 && GET_X_LPARAM(lp)<169 &&
                    GET_Y_LPARAM(lp)>=15 && GET_Y_LPARAM(lp)<49){
                    if(s.recorder.pending)s.recorder.running=false;
                    else if(!s.busy)s.launch({},false,false,true);
                    return 0;
                }
#endif
                if (s.busy && msg == WM_LBUTTONDOWN && GET_X_LPARAM(lp) >= 288 &&
                    GET_X_LPARAM(lp) < 378 && GET_Y_LPARAM(lp) >= 15 && GET_Y_LPARAM(lp) < 49)
                    s.cancel = true;
                else if (!s.busy && view->seen == s.revision)
                    view->mouse(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), msg == WM_RBUTTONDOWN);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
        } catch (...) {
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

  public:
    PluginEditor(Session &session) : s(session) { rect = {0, 0, width, height}; }
    ~PluginEditor() override {
        if (win)
            removed();
    }
    Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString type) override {
        return type && !strcmp(type, Steinberg::kPlatformTypeHWND) ? Steinberg::kResultTrue
                                                                  : Steinberg::kResultFalse;
    }
    Steinberg::tresult PLUGIN_API attached(void *parent, Steinberg::FIDString type) override {
        if (!parent || win || isPlatformTypeSupported(type) != Steinberg::kResultTrue)
            return Steinberg::kResultFalse;
        win = CreateWindowExW(WS_EX_ACCEPTFILES, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                              0, 0, width, height, (HWND)parent, nullptr, GetModuleHandleW(nullptr),
                              nullptr);
        if (!win)
            return Steinberg::kResultFalse;
        font = CreateFontW(-15, 0, 0, 0, 550, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                           L"Segoe UI");
        SetWindowLongPtrW(win, GWLP_USERDATA, (LONG_PTR)this);
        SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)handle);
        oleReady = SUCCEEDED(OleInitialize(nullptr));
        if (oleReady) {
            auto *target = new AudioDropTarget(win);
            registered = SUCCEEDED(RegisterDragDrop(win, target));
            target->Release();
        }
        DragAcceptFiles(win, TRUE);
        SetTimer(win, 1, 60, nullptr);
        return CPluginView::attached(parent, type);
    }
    Steinberg::tresult PLUGIN_API removed() override {
#ifdef CE_CAPTURE
        s.recorder.running=false;
        s.mode=0;
        s.seek=0;
#endif
        if (win) {
            if (registered) RevokeDragDrop(win);
            registered = false;
            KillTimer(win, 1);
            DestroyWindow(win);
            DeleteObject(font);
            win = nullptr;
            if (oleReady) OleUninitialize();
            oleReady = false;
        }
        return CPluginView::removed();
    }
    Steinberg::tresult PLUGIN_API canResize() override { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect *r) override {
        r->right = r->left + std::max(1000, int(r->getWidth()));
        r->bottom = r->top + std::max(620, int(r->getHeight()));
        return Steinberg::kResultTrue;
    }
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect *r) override {
        checkSizeConstraint(r);
        width = r->getWidth();
        height = r->getHeight();
        if (win)
            MoveWindow(win, 0, 0, width, height, TRUE);
        return CPluginView::onSize(r);
    }
};
