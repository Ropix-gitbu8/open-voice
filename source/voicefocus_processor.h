#pragma once

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "voice_engine.h"

namespace Steinberg {
namespace Vst {

class VoiceFocusProcessor : public AudioEffect
{
public:
    VoiceFocusProcessor ();

    static FUnknown* createInstance (void*)
    {
        return static_cast<IAudioProcessor*> (new VoiceFocusProcessor);
    }

    tresult PLUGIN_API initialize (FUnknown* context) SMTG_OVERRIDE;
    tresult PLUGIN_API terminate () SMTG_OVERRIDE;
    tresult PLUGIN_API setActive (TBool state) SMTG_OVERRIDE;
    tresult PLUGIN_API setupProcessing (ProcessSetup& newSetup) SMTG_OVERRIDE;
    tresult PLUGIN_API setBusArrangements (SpeakerArrangement* inputs, int32 numIns,
                                           SpeakerArrangement* outputs, int32 numOuts) SMTG_OVERRIDE;
    tresult PLUGIN_API canProcessSampleSize (int32 symbolicSampleSize) SMTG_OVERRIDE;
    tresult PLUGIN_API process (ProcessData& data) SMTG_OVERRIDE;
    tresult PLUGIN_API setState (IBStream* state) SMTG_OVERRIDE;
    tresult PLUGIN_API getState (IBStream* state) SMTG_OVERRIDE;
    uint32 PLUGIN_API getLatencySamples () SMTG_OVERRIDE;

private:
    void applyParamChanges (IParameterChanges* changes);

    VoiceEngine engine_;
    float focus_ = 1.0f;
    bool bypass_ = false;
};

} // namespace Vst
} // namespace Steinberg
