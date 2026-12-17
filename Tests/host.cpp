#include "../Source/MidiGenerationEngine.h"
#include "../Source/ProjectStateManager.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include <iostream>
#include "dr_wav.h"
#include <shlobj.h>
#include <windows.h>
#undef NDEBUG
#include <cassert>
#include "CaptureFailures.h"
using namespace Steinberg;
using namespace Steinberg::Vst;
struct Memory final : IBStream {
    std::vector<char> data;
    size_t pos = 0;
    bool shortWrite = false;
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API queryInterface(const TUID, void **) override { return kNoInterface; }
    tresult PLUGIN_API seek(int64, int32, int64 *) override { return kNotImplemented; }
    tresult PLUGIN_API tell(int64 *value) override {
        *value = pos;
        return kResultOk;
    }
    tresult PLUGIN_API write(void *buf, int32 n, int32 *done) override {
        if (shortWrite && n > 4) --n;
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
    if (mode == "interrupt") {
        Project saved;
        saved.length = 30;
        saved.chords = {{0,30,7,0,7,1}};
        auto bytes = serialize(saved, full, false, 37, 0);
        Memory state;
        int32 length = int32(bytes.size());
        state.write(&length, 4, nullptr);
        state.write(bytes.data(), length, nullptr);
        click(325, 30);
        assert(component->setState(&state) == kResultOk);
        for (int delay : {0, 500}) {
            Sleep(delay);
            Memory actual;
            assert(component->getState(&actual) == kResultOk && actual.data == state.data);
        }
        return;
    }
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

void testCapture(HWND child,IComponent *component) {
    IAudioProcessor *proc=nullptr;
    assert(component->getBusCount(kAudio,kInput)==1);
    assert(component->queryInterface(IAudioProcessor_iid,(void**)&proc)==kResultOk);
    auto click=[&](int x){
        InvalidateRect(child,nullptr,TRUE);
        UpdateWindow(child);
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,29));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(x,29));
    };
    std::filesystem::path prior;
    for(int rate:{44100,48000,96000}){
        ProcessSetup setup{kRealtime,kSample32,512,double(rate)};
        assert(proc->setupProcessing(setup)==kResultOk);
        component->setActive(true);
        proc->setProcessing(true);
        click(65);
        int total=rate==48000?rate*24:rate*2;
        auto sample=[&](int i){return float(.15*(sin(i*6.283185307*261.63/rate)+sin(i*6.283185307*329.63/rate)+sin(i*6.283185307*392/rate)));};
        for(int i=0;i<total;i+=512){
            float l[512],r[512],ol[512],orr[512];
            float *a[]={l,r},*b[]={ol,orr};
            AudioBusBuffers in{},out{};
            in.numChannels=out.numChannels=2;
            in.channelBuffers32=a;
            out.channelBuffers32=i%1024?a:b;
            ProcessData d;
            d.numSamples=std::min(512,total-i);
            d.numInputs=d.numOutputs=1; d.inputs=&in; d.outputs=&out;
            for(int j=0;j<d.numSamples;j++){l[j]=sample(i+j);r[j]=l[j]*.5f;}
            assert(proc->process(d)==kResultOk);
            for(int j=0;j<d.numSamples;j++){
                assert(out.channelBuffers32[0][j]==sample(i+j));
                assert(out.channelBuffers32[1][j]==sample(i+j)*.5f);
            }
            if(i%32768==0)Sleep(2);
        }
        click(65);
        for(int pass=0;pass<2;pass++){
            bool done=false;
            for(int retry=0;retry<500 && !done;retry++){
                Sleep(20);
                Memory state;
                assert(component->getState(&state)==kResultOk);
                Project p;std::filesystem::path path;bool high;int vol;
                assert(restore(std::string(state.data.begin()+4,state.data.end()),p,path,high,vol));
                if(path.empty() || path==prior || (pass && p.chords.empty()))continue;
                assert(p.length==double(total)/rate);
                if(!pass){
                    std::atomic<bool> cancel{false};
                    auto audio=loadAudio(path,cancel);
                    assert(audio->rate==rate && audio->stereo.size()==size_t(total)*2);
                    for(int i=0;i<total;i++){
                        assert(audio->stereo[2*i]==sample(i));
                        assert(audio->stereo[2*i+1]==sample(i)*.5f);
                    }
                    click(320);
                }else{
                    assert(saveMidi("fx-"+std::to_string(rate)+".mid",p,120));
                    prior=path;
                    assert(component->setState(&state)==kResultOk);
                    Sleep(400);
                    Memory restored;
                    assert(component->getState(&restored)==kResultOk && state.data==restored.data);
                    InvalidateRect(child,nullptr,TRUE);
                    UpdateWindow(child);
                    SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(55,529));
                    float left[512]{},right[512]{};
                    float *buf[]={left,right};
                    AudioBusBuffers restoredOut{};
                    restoredOut.numChannels=2;
                    restoredOut.channelBuffers32=buf;
                    ProcessData data;
                    data.numSamples=512; data.numOutputs=1; data.outputs=&restoredOut;
                    assert(proc->process(data)==kResultOk);
                    assert(*std::max_element(left,left+512)>.01);
                    for(int j=0;j<512;j++)assert(std::abs(left[j]-sample(j)*vol*.01)<.00001);
                    std::cout<<"Restored capture playback OK"<<std::endl;
                }
                done=true;
            }
            assert(done);
        }
        proc->setProcessing(false);component->setActive(false);
        std::cout<<"Capture and MIDI "<<rate<<" Hz "<<total<<" frames OK"<<std::endl;
    }
    proc->release();
}

int main(int argc, char **argv) {
    if (argc == 1) testCaptureFailures();
    bool fx=argc>1 && std::string(argv[1])=="--fx";
    auto lib = LoadLibraryW(fx?L"Chord Extractor FX.vst3":L"Chord Extractor.vst3");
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
    Memory partial;
    partial.shortWrite = true;
    assert(component->getState(&partial) == kResultFalse);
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
        if(fx && argc == 2)testCapture(child,component);
        else if(fx) exercise(child, component, argv[2], argc > 3 ? argv[3] : "");
        else if (argc > 1)
            exercise(child, component, argv[1], argc > 2 ? argv[2] : "");
        else {
            const auto file = "restore-" + std::to_string(GetCurrentProcessId()) + ".wav";
            drwav wav{};
            drwav_data_format fmt{drwav_container_riff, DR_WAVE_FORMAT_PCM, 1, 16000, 16};
            assert(drwav_init_file_write(&wav, file.c_str(), &fmt, nullptr));
            std::vector<short> samples(30 * 16000);
            for (size_t i = 0; i < samples.size(); ++i)
                samples[i] = short(8000 * std::sin(i * .12));
            assert(drwav_write_pcm_frames(&wav, samples.size(), samples.data()) == samples.size());
            assert(drwav_uninit(&wav) == DRWAV_SUCCESS);
            exercise(child, component, file.c_str(), "interrupt");
            assert(std::filesystem::remove(file));
        }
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
        if (argc == 1 || fx)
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
