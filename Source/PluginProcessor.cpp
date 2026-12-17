#include "PluginEditor.h"
#include "Session.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
using namespace Steinberg;
using namespace Steinberg::Vst;
#ifdef CE_CAPTURE
static const FUID uid(0xB18F7E4B, 0xF5A54C77, 0xAA8B342A, 0x8BB94762);
#else
static const FUID uid(0x1048DF21, 0x114C4B22, 0xAAF4CB30, 0x81320029);
#endif
class PluginProcessor final : public SingleComponentEffect {
  public:
    static FUnknown *make(void *) { return static_cast<IAudioProcessor *>(new PluginProcessor); }
    tresult PLUGIN_API initialize(FUnknown *context) override {
        processContextRequirements.needTempo();
        auto result = SingleComponentEffect::initialize(context);
        if (result == kResultOk) {
            addAudioOutput(STR16("Stereo"), SpeakerArr::kStereo);
#ifdef CE_CAPTURE
            addAudioInput(STR16("Stereo In"), SpeakerArr::kStereo);
#else
            addEventInput(STR16("MIDI"), 16);
#endif
        }
        return result;
    }
    Session session;
    IPlugView *PLUGIN_API createView(FIDString name) override {
        return name && !strcmp(name, ViewType::kEditor) ? new PluginEditor(session) : nullptr;
    }
    tresult PLUGIN_API process(ProcessData &d) override {
        if (d.processContext && (d.processContext->state & ProcessContext::kTempoValid))
            if (const auto bpm = d.processContext->tempo; std::isfinite(bpm) && bpm >= 4 && bpm <= 999)
                session.host = bpm;
        if (d.numSamples > 0 && d.numOutputs > 0 && d.outputs && d.outputs[0].numChannels > 0 &&
            d.symbolicSampleSize == kSample32 && d.outputs[0].channelBuffers32) {
            for (int c = 0; c < d.outputs[0].numChannels; ++c)
                if (!d.outputs[0].channelBuffers32[c]) return kResultFalse;
#ifdef CE_CAPTURE
            auto out = d.outputs[0].channelBuffers32;
            if (!out || d.numSamples <= 0 || d.outputs[0].numChannels != 2)
                return kResultOk;
            for (int c = 0; c < 2; ++c) {
                auto in = d.numInputs > 0 && d.inputs && d.inputs[0].numChannels > c && d.inputs[0].channelBuffers32 &&
                                  !(d.inputs[0].silenceFlags & (1ull << c))
                              ? d.inputs[0].channelBuffers32[c]
                              : nullptr;
                if (!in)
                    std::fill_n(out[c], d.numSamples, 0.f);
                else if (out[c] != in)
                    std::copy_n(in, d.numSamples, out[c]);
            }
            session.recorder.push(out, d.numSamples, unsigned(processSetup.sampleRate));
            if (session.mode || session.seek >= 0)
                session.process(out, 2, d.numSamples, processSetup.sampleRate, true);
#else
            session.process(d.outputs[0].channelBuffers32, d.outputs[0].numChannels, d.numSamples,
                            processSetup.sampleRate);
#endif
            d.outputs[0].silenceFlags = 0;
        }
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream *stream) override {
        std::lock_guard guard(session.lock);
        if (!stream) return kResultFalse;
        const int requested = session.hybrid ? 3 : session.useAI ? 2 : session.high ? 1 : 0;
        auto data = serialize(session.p, session.path, session.high, session.volume, requested);
        if(data.size()>64000000) return kResultFalse;
        int32 n = int32(data.size());
        int32 written = 0;
        if (stream->write(&n, 4, &written) != kResultOk || written != 4)
            return kResultFalse;
        written = 0;
        return stream->write(data.data(), n, &written) == kResultOk && written == n
                   ? kResultOk : kResultFalse;
    }
    tresult PLUGIN_API setState(IBStream *stream) override {
        if (!stream) return kResultFalse;
        int32 n = 0, read = 0;
        if (stream->read(&n, 4, &read) != kResultOk || read != 4 || n <= 0 || n > 64000000)
            return kResultFalse;
        std::string data(n, ' ');
        if (stream->read(data.data(), n, &read) != kResultOk || read != n)
            return kResultFalse;
        Project p;
        std::filesystem::path path;
        bool high;
        int vol, requested;
        if (!restore(data, p, path, high, vol, &requested))
            return kResultFalse;
        std::lock_guard guard(session.lock);
#ifdef CE_CAPTURE
        if (session.recorder.pending) return kResultFalse;
#endif
        if (session.busy) {
            session.cancel = true;
            session.reloadPending = !path.empty();
        }
        session.mode = 0;
        session.seek = 0;
        session.audio.reset();
        session.backend = Session::Backend::Untested;
        session.engineReport.clear();
        session.path = path;
        session.p = std::move(p);
        session.high = requested >= 1;
        session.hybrid = requested == 3;
        session.useAI = requested >= 2;
        session.volume = vol;
        session.publish();
        session.revision++;
        if (!session.busy && !path.empty())
            session.launch(path, false, true);
        return kResultOk;
    }
};
BEGIN_FACTORY_DEF("Chord Extractor", "", "")
#ifdef CE_CAPTURE
DEF_CLASS2(INLINE_UID_FROM_FUID(uid), PClassInfo::kManyInstances, kVstAudioEffectClass, "Chord Extractor FX",
           0, "Fx|Analyzer", "0.7.2-beta.3", kVstVersionString, PluginProcessor::make)
#else
DEF_CLASS2(INLINE_UID_FROM_FUID(uid), PClassInfo::kManyInstances, kVstAudioEffectClass, "Chord Extractor", 0,
           "Instrument|Synth", "0.7.2-beta.3", kVstVersionString, PluginProcessor::make)
#endif
END_FACTORY
