#include "PluginEditor.h"
#include "Session.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
using namespace Steinberg;
using namespace Steinberg::Vst;
static const FUID uid(0x1048DF21, 0x114C4B22, 0xAAF4CB30, 0x81320029);
class PluginProcessor final : public SingleComponentEffect {
  public:
    static FUnknown *make(void *) { return static_cast<IAudioProcessor *>(new PluginProcessor); }
    tresult PLUGIN_API initialize(FUnknown *context) override {
        processContextRequirements.needTempo();
        auto result = SingleComponentEffect::initialize(context);
        if (result == kResultOk) {
            addAudioOutput(STR16("Stereo"), SpeakerArr::kStereo);
            addEventInput(STR16("MIDI"), 16);
        }
        return result;
    }
    Session session;
    IPlugView *PLUGIN_API createView(FIDString name) override {
        return name && !strcmp(name, ViewType::kEditor) ? new PluginEditor(session) : nullptr;
    }
    tresult PLUGIN_API process(ProcessData &d) override {
        if (d.processContext && (d.processContext->state & ProcessContext::kTempoValid))
            session.host = d.processContext->tempo;
        if (d.numOutputs && d.outputs[0].numChannels && d.symbolicSampleSize == kSample32) {
            session.process(d.outputs[0].channelBuffers32, d.outputs[0].numChannels, d.numSamples,
                            processSetup.sampleRate);
            d.outputs[0].silenceFlags = 0;
        }
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream *stream) override {
        std::lock_guard guard(session.lock);
        auto data = serialize(session.p, session.path, session.high, session.volume);
        int32 n = int32(data.size());
        if (stream->write(&n, 4, nullptr) != kResultOk)
            return kResultFalse;
        return stream->write(data.data(), n, nullptr);
    }
    tresult PLUGIN_API setState(IBStream *stream) override {
        int32 n = 0, read = 0;
        if (stream->read(&n, 4, &read) != kResultOk || read != 4 || n <= 0 || n > 16000000)
            return kResultFalse;
        std::string data(n, ' ');
        if (stream->read(data.data(), n, &read) != kResultOk || read != n)
            return kResultFalse;
        Project p;
        std::filesystem::path path;
        bool high;
        int vol;
        if (!restore(data, p, path, high, vol))
            return kResultFalse;
        std::lock_guard guard(session.lock);
        if (session.busy)
            return kResultFalse;
        session.mode = 0;
        session.seek = 0;
        session.audio.reset();
        session.path = path;
        session.p = std::move(p);
        session.high = high;
        session.hybrid = session.p.hybrid;
        session.useAI = session.p.neural || session.hybrid;
        session.volume = vol;
        session.publish();
        session.revision++;
        if (!path.empty())
            session.launch(path, false, true);
        return kResultOk;
    }
};
BEGIN_FACTORY_DEF("Chord Extractor", "", "")
DEF_CLASS2(INLINE_UID_FROM_FUID(uid), PClassInfo::kManyInstances, kVstAudioEffectClass,
           "Chord Extractor", 0, "Instrument|Synth", "0.2.2", kVstVersionString, PluginProcessor::make)
END_FACTORY
