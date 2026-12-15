#include "../Source/ProjectStateManager.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include <iostream>
#include <shlobj.h>
#include <windows.h>
#undef NDEBUG
#include <cassert>
using namespace Steinberg;
using namespace Steinberg::Vst;
struct Memory final : IBStream {
    std::vector<char> data;
    size_t pos = 0;
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void **) override { return kNoInterface; }
    tresult PLUGIN_API seek(int64, int32, int64 *) override { return kNotImplemented; }
    tresult PLUGIN_API tell(int64 *value) override {
        *value = pos;
        return kResultOk;
    }
    tresult PLUGIN_API write(void *buf, int32 n, int32 *done) override {
        data.insert(data.end(), (char *)buf, (char *)buf + n);
        if (done)
            *done = n;
        return kResultOk;
    }
    tresult PLUGIN_API read(void *buf, int32 n, int32 *done) override {
        if (pos + n > data.size())
            return kResultFalse;
        memcpy(buf, data.data() + pos, n);
        pos += n;
        if (done)
            *done = n;
        return kResultOk;
    }
};
void exercise(HWND child, IComponent *component, const char *file, std::string mode) {
    wchar_t full[4096];
    wchar_t tmp[4096];
    MultiByteToWideChar(CP_UTF8, 0, file, -1, tmp, 4096);
    GetFullPathNameW(tmp, 4096, full, nullptr);
    auto size = sizeof(DROPFILES) + 2 * (wcslen(full) + 2);
    HGLOBAL h = GlobalAlloc(GHND, size);
    auto header = (DROPFILES *)GlobalLock(h);
    header->pFiles = sizeof(DROPFILES);
    header->fWide = TRUE;
    memcpy(header + 1, full, 2 * wcslen(full));
    GlobalUnlock(h);
    SendMessageW(child, WM_DROPFILES, (WPARAM)h, 0);
    auto waitFor = [&](bool analysed) {
        for (int tries = 0; tries < 1500; tries++) {
            Sleep(20);
            Memory state;
            assert(component->getState(&state) == kResultOk);
            Project p;
            std::filesystem::path path;
            bool high = false;
            int volume = 0;
            assert(
                restore(std::string(state.data.begin() + 4, state.data.end()), p, path, high, volume));
            if (p.length > 0 && (!analysed || !p.chords.empty())) {
                if (analysed) {
                    assert(p.neural == (mode == "ai"));
                    assert(p.hybrid == (mode == "hybrid"));
                    std::cout << (p.neural ? "AI " : p.hybrid ? "Hybrid " : "DSP ");
                }
                std::cout << p.length << " s, " << p.chords.size() << " blocks" << std::endl;
                return;
            }
        }
        assert(false);
    };
    waitFor(false);
    auto click = [&](int x, int y) {
        InvalidateRect(child, nullptr, TRUE);
        SendMessageW(child, WM_PAINT, 0, 0);
        SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        SendMessageW(child, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    };
    if (!mode.empty()) {
        click(430, 30);
        if (mode == "hybrid" || mode == "fallback") click(430,30);
        click(430, 30);
    }
    click(325, 30);
    waitFor(true);
    Memory state;
    assert(component->getState(&state) == kResultOk);
    assert(component->setState(&state) == kResultOk);
    Sleep(400);
    Memory restored;
    assert(component->getState(&restored) == kResultOk && state.data == restored.data);
    if(mode=="hybrid") {
        click(55,285); // bass
        click(55,378); // melody
        click(330,350); // draw or retune
        click(160,194); // omit harmony from export
    }
    click(200,490); // blend 50 -> 60
    click(120,140); // source solo
    click(845,490); // full-length loop
    Memory monitor;
    assert(component->getState(&monitor)==kResultOk);
    Project check;
    std::filesystem::path filePath;
    bool high;
    int volume;
    assert(restore(std::string(monitor.data.begin()+4,monitor.data.end()),check,filePath,high,volume));
    if(mode=="hybrid"){
        assert(check.bass && check.includeMelody && !check.includeHarmony && !check.melody.empty());
        std::cout<<"Melody events: "<<check.melody.size()<<std::endl;
    }
    assert(check.monitor.blend==60 && check.monitor.loop && check.monitor.solo==1);
    click(120,140);
    click(130,490); // A
    click(130,490); // B
    click(50,490); // mix
}

int main(int argc, char **argv) {
    auto lib = LoadLibraryW(L"Chord Extractor.vst3");
    if (!lib) {
        std::cerr << "LoadLibrary " << GetLastError();
        return 1;
    }
    auto init = (bool (*)())GetProcAddress(lib, "InitDll");
    assert(init && init());
    auto factory = ((IPluginFactory * (*)()) GetProcAddress(lib, "GetPluginFactory"))();
    assert(factory && factory->countClasses() == 1);
    PClassInfo info{};
    assert(factory->getClassInfo(0, &info) == kResultOk);
    std::cout << info.name << " " << info.category << std::endl;
    IComponent *component = nullptr;
    assert(factory->createInstance(info.cid, IComponent_iid, (void **)&component) == kResultOk);
    assert(component->initialize(nullptr) == kResultOk);
    IEditController *controller = nullptr;
    assert(component->queryInterface(IEditController_iid, (void **)&controller) == kResultOk);
    auto view = controller->createView(ViewType::kEditor);
    assert(view);
    if (view->isPlatformTypeSupported(kPlatformTypeHWND) != kResultTrue) {
        std::cerr << "The editor did not advertise HWND support" << std::endl;
        return 2;
    }
    assert(view->isPlatformTypeSupported("unsupported") == kResultFalse);
    assert(view->isPlatformTypeSupported(nullptr) == kResultFalse);
    ViewRect r;
    assert(view->getSize(&r) == kResultOk && r.getWidth() >= 1000);
    HWND parent = CreateWindowW(L"STATIC", L"Test", WS_OVERLAPPEDWINDOW, 0, 0, 1100, 800, nullptr,
                                nullptr, nullptr, nullptr);
    if (argc > 1)
        assert(parent);
    if (parent) {
        assert(view->attached(parent, kPlatformTypeHWND) == kResultOk);
        auto child = GetWindow(parent, GW_CHILD);
        assert(child);
        ShowWindow(parent, SW_SHOWNORMAL);
        UpdateWindow(parent);
        assert(IsWindowVisible(child));
        InvalidateRect(child, nullptr, FALSE);
        UpdateWindow(child);
        HDC dc = GetDC(child);
        // The Analyze button must be painted in a different colour from the background.
        COLORREF background = GetPixel(dc, 5, 5);
        COLORREF button = GetPixel(dc, 293, 22);
        ReleaseDC(child, dc);
        assert(background != CLR_INVALID && button != CLR_INVALID && background != button);
        SendMessageW(child, WM_PAINT, 0, 0);
        if (argc > 1)
            exercise(child, component, argv[1], argc > 2 ? argv[2] : "");
        view->removed();
        DestroyWindow(parent);
        std::cout << "Attached editor" << std::endl;
    }
    view->release();
    controller->release();
    IAudioProcessor *processor = nullptr;
    assert(component->queryInterface(IAudioProcessor_iid, (void **)&processor) == kResultOk);
    for (double rate : {44100., 48000., 96000.}) {
        ProcessSetup setup{kRealtime, kSample32, 512, rate};
        assert(processor->setupProcessing(setup) == kResultOk);
        component->setActive(true);
        processor->setProcessing(true);
        float l[512] = {1}, rbuf[512] = {1};
        float *buffers[] = {l, rbuf};
        AudioBusBuffers out;
        out.numChannels = 2;
        out.channelBuffers32 = buffers;
        ProcessData d;
        d.numOutputs = 1;
        d.outputs = &out;
        d.numSamples = 512;
        assert(processor->process(d) == kResultOk);
        if (argc == 1)
            assert(l[0] == 0 && rbuf[0] == 0);
        else {
            double sum = 0;
            for (int block = 0; block < 100; block++) {
                processor->process(d);
                for (float v : l)
                    sum += std::abs(v);
            }
            assert(sum > 0);
        }
        processor->setProcessing(false);
        component->setActive(false);
        std::cout << rate << " OK" << std::endl;
    }
    processor->release();
    component->terminate();
    component->release();
    factory->release();
    ((bool (*)())GetProcAddress(lib, "ExitDll"))();
    FreeLibrary(lib);
}
