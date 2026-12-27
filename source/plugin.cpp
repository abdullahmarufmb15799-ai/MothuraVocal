#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/base/ustring.h"
#include "base/source/fstreamer.h"
#include "dsp.h"
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef MV_HAS_GUI
#include "editor.h"
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

// Parameter with its own (linear or logarithmic) plain-value mapping.
class MVParam : public Parameter {
public:
    explicit MVParam(int i) : id(i) {
        UString(info.title, 128).fromAscii(kInfo[i].name);
        UString(info.units, 128).fromAscii(kInfo[i].unit);
        info.id = i;
        info.stepCount = i == kBypass ? 1 : 0;
        info.defaultNormalizedValue = toNorm(i, kInfo[i].def);
        info.unitId = kRootUnitId;
        info.flags = ParameterInfo::kCanAutomate | (i == kBypass ? ParameterInfo::kIsBypass : 0);
        valueNormalized = info.defaultNormalizedValue;
    }
    ParamValue toPlain(ParamValue n) const SMTG_OVERRIDE { return ::toPlain(id, n); }
    ParamValue toNormalized(ParamValue v) const SMTG_OVERRIDE { return ::toNorm(id, v); }
    void toString(ParamValue n, String128 s) const SMTG_OVERRIDE {
        char t[64]; std::snprintf(t, sizeof t, "%.2f", ::toPlain(id, n));
        UString(s, 128).fromAscii(t);
    }
    bool fromString(const TChar* s, ParamValue& n) const SMTG_OVERRIDE {
        char t[64]; UString(const_cast<TChar*>(s), 128).toAscii(t, 64);
        n = ::toNorm(id, std::atof(t)); return true;
    }
private:
    int id;
};

class MothuraVocal : public SingleComponentEffect {
public:
    static FUnknown* createInstance(void*) { return static_cast<IAudioProcessor*>(new MothuraVocal); }

    tresult PLUGIN_API initialize(FUnknown* context) SMTG_OVERRIDE {
        tresult r = SingleComponentEffect::initialize(context);
        if (r != kResultOk) return r;
        addAudioInput(STR16("Input"), SpeakerArr::kStereo);
        addAudioOutput(STR16("Output"), SpeakerArr::kStereo);
        for (int i = 0; i < kNumParams; ++i) parameters.addParameter(new MVParam(i));
        const char* meters[] = {"Comp GR", "Limiter GR", "Out Peak"};
        for (int i = 0; i < 3; ++i) {
            String128 name; UString(name, 128).fromAscii(meters[i]);
            parameters.addParameter(name, nullptr, 0, 0, ParameterInfo::kIsReadOnly, kMeterComp + i);
        }
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in, int32 numIn,
                                          SpeakerArrangement* out, int32 numOut) SMTG_OVERRIDE {
        // mono-in/stereo-out, mono/mono and stereo/stereo
        if (numIn != 1 || numOut != 1) return kResultFalse;
        bool mi = in[0] == SpeakerArr::kMono, mo = out[0] == SpeakerArr::kMono;
        bool si = in[0] == SpeakerArr::kStereo, so = out[0] == SpeakerArr::kStereo;
        if (!((mi && (mo || so)) || (si && so))) return kResultFalse;
        removeAudioBusses();
        addAudioInput(STR16("Input"), in[0]);
        addAudioOutput(STR16("Output"), out[0]);
        return kResultTrue;
    }
    tresult PLUGIN_API canProcessSampleSize(int32 s) SMTG_OVERRIDE { return s == kSample32 ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) SMTG_OVERRIDE {
        chain.prepare(setup.sampleRate);
        silence.assign(setup.maxSamplesPerBlock, 0.f);
        scratch.assign(setup.maxSamplesPerBlock, 0.f);
        return SingleComponentEffect::setupProcessing(setup);
    }
    tresult PLUGIN_API setActive(TBool state) SMTG_OVERRIDE {
        if (state) chain.prepare(processSetup.sampleRate);
        return SingleComponentEffect::setActive(state);
    }
    uint32 PLUGIN_API getLatencySamples() SMTG_OVERRIDE { return chain.latency(); }
    uint32 PLUGIN_API getTailSamples() SMTG_OVERRIDE { return (uint32)(8 * processSetup.sampleRate); }

    tresult PLUGIN_API process(ProcessData& data) SMTG_OVERRIDE {
        if (auto* changes = data.inputParameterChanges) {
            for (int32 i = 0; i < changes->getParameterCount(); ++i) {
                auto* q = changes->getParameterData(i);
                if (!q || q->getPointCount() <= 0 || q->getParameterId() >= kNumParams) continue;
                int32 off; ParamValue v;
                if (q->getPoint(q->getPointCount() - 1, off, v) == kResultOk)
                    chain.set(q->getParameterId(), toPlain(q->getParameterId(), v));
            }
        }
        if (data.numSamples <= 0 || data.numInputs < 1 || data.numOutputs < 1) return kResultOk;
        auto& ib = data.inputs[0]; auto& ob = data.outputs[0];
        if (ib.numChannels < 1 || ob.numChannels < 1) return kResultOk;
        if (data.numSamples > (int32)silence.size()) return kResultFalse;
        const float* l = ib.channelBuffers32[0];
        const float* r = ib.numChannels > 1 ? ib.channelBuffers32[1] : l;
        float* ol = ob.channelBuffers32[0];
        float* orr = ob.numChannels > 1 ? ob.channelBuffers32[1] : scratch.data();
        FlushDenormals guard;
        chain.process(l, r, ol, orr, data.numSamples);
        ob.silenceFlags = 0;
        if (auto* out = data.outputParameterChanges) {
            const double m[] = {chain.meterComp / 24.0, chain.meterLimit / 24.0, (chain.meterOut + 60.0) / 60.0};
            for (int i = 0; i < 3; ++i) {
                int32 idx;
                if (auto* q = out->addParameterData(kMeterComp + i, idx)) {
                    int32 p; q->addPoint(0, std::clamp(m[i], 0.0, 1.0), p);
                }
            }
        }
        return kResultOk;
    }

    // State: parameter count followed by normalized values (forward compatible).
    tresult PLUGIN_API getState(IBStream* state) SMTG_OVERRIDE {
        IBStreamer s(state, kLittleEndian);
        s.writeInt32(kNumParams);
        for (int i = 0; i < kNumParams; ++i) s.writeDouble(getParamNormalized(i));
        return kResultOk;
    }
    tresult PLUGIN_API setState(IBStream* state) SMTG_OVERRIDE {
        IBStreamer s(state, kLittleEndian);
        int32 count = 0;
        if (!s.readInt32(count)) return kResultFalse;
        for (int i = 0; i < count && i < kNumParams; ++i) {
            double v; if (!s.readDouble(v)) return kResultFalse;
            setParamNormalized(i, v);
            chain.set(i, toPlain(i, v));
        }
        return kResultOk;
    }
#ifdef MV_HAS_GUI
    IPlugView* PLUGIN_API createView(FIDString name) SMTG_OVERRIDE {
        return std::strcmp(name, ViewType::kEditor) == 0 ? createEditor(this) : nullptr;
    }
#endif
private:
    struct FlushDenormals {
#if defined(__SSE__) || defined(_M_X64)
        unsigned old = _mm_getcsr();
        FlushDenormals() { _mm_setcsr(old | 0x8040); }
        ~FlushDenormals() { _mm_setcsr(old); }
#endif
    };
    mv::Chain chain;
    std::vector<float> silence, scratch;
};

BEGIN_FACTORY_DEF("Mothura Audio", "https://example.com", "mailto:info@example.com")
    DEF_CLASS2(INLINE_UID(0x6D6F7468, 0x75726156, 0x6F63616C, 0x00000001),
               PClassInfo::kManyInstances, kVstAudioEffectClass, "Mothura Vocal",
               0, "Fx|Mastering", "1.0.0", kVstVersionString, MothuraVocal::createInstance)
END_FACTORY
