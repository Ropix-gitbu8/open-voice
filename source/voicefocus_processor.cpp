#include "voicefocus_processor.h"
#include "voicefocus_cids.h"
#include "voicefocus_ids.h"

#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

#include <algorithm>

namespace Steinberg {
namespace Vst {

VoiceFocusProcessor::VoiceFocusProcessor ()
{
    setControllerClass (VoiceFocusControllerUID);
}

tresult PLUGIN_API VoiceFocusProcessor::initialize (FUnknown* context)
{
    const tresult result = AudioEffect::initialize (context);
    if (result != kResultOk)
        return result;

    addAudioInput (STR16 ("Input"), SpeakerArr::kStereo);
    addAudioOutput (STR16 ("Output"), SpeakerArr::kStereo);
    return kResultOk;
}

tresult PLUGIN_API VoiceFocusProcessor::terminate ()
{
    return AudioEffect::terminate ();
}

tresult PLUGIN_API VoiceFocusProcessor::setActive (TBool state)
{
    if (state)
        engine_.reset ();
    return AudioEffect::setActive (state);
}

tresult PLUGIN_API VoiceFocusProcessor::setupProcessing (ProcessSetup& newSetup)
{
    engine_.prepare (newSetup.sampleRate, 2);
    engine_.setFocus (focus_);
    engine_.setBypass (bypass_);
    return AudioEffect::setupProcessing (newSetup);
}

tresult PLUGIN_API VoiceFocusProcessor::setBusArrangements (SpeakerArrangement* inputs, int32 numIns,
                                                            SpeakerArrangement* outputs, int32 numOuts)
{
    if (numIns == 1 && numOuts == 1 && inputs[0] == outputs[0])
    {
        const int32 channels = SpeakerArr::getChannelCount (inputs[0]);
        if (channels == 1 || channels == 2)
        {
            if (auto* inBus = FCast<AudioBus> (audioInputs.at (0)))
                inBus->setArrangement (inputs[0]);
            if (auto* outBus = FCast<AudioBus> (audioOutputs.at (0)))
                outBus->setArrangement (outputs[0]);
            engine_.prepare (processSetup.sampleRate > 0 ? processSetup.sampleRate : 48000.0, channels);
            engine_.setFocus (focus_);
            engine_.setBypass (bypass_);
            return kResultTrue;
        }
    }
    return kResultFalse;
}

tresult PLUGIN_API VoiceFocusProcessor::canProcessSampleSize (int32 symbolicSampleSize)
{
    return symbolicSampleSize == kSample32 ? kResultTrue : kResultFalse;
}

void VoiceFocusProcessor::applyParamChanges (IParameterChanges* changes)
{
    if (!changes)
        return;

    const int32 count = changes->getParameterCount ();
    for (int32 i = 0; i < count; ++i)
    {
        IParamValueQueue* queue = changes->getParameterData (i);
        if (!queue)
            continue;
        const int32 points = queue->getPointCount ();
        if (points <= 0)
            continue;
        ParamValue value = 0;
        int32 sampleOffset = 0;
        if (queue->getPoint (points - 1, sampleOffset, value) != kResultTrue)
            continue;

        switch (queue->getParameterId ())
        {
            case kParamFocus:
                focus_ = static_cast<float> (value);
                engine_.setFocus (focus_);
                break;
            case kParamBypass:
                bypass_ = value >= 0.5;
                engine_.setBypass (bypass_);
                break;
            default:
                break;
        }
    }
}

tresult PLUGIN_API VoiceFocusProcessor::process (ProcessData& data)
{
    applyParamChanges (data.inputParameterChanges);

    if (data.numInputs == 0 || data.numOutputs == 0 || data.numSamples <= 0)
        return kResultOk;

    auto& inBus = data.inputs[0];
    auto& outBus = data.outputs[0];
    const int32 channels = std::min (inBus.numChannels, outBus.numChannels);
    if (channels <= 0)
        return kResultOk;

    engine_.process (inBus.channelBuffers32, outBus.channelBuffers32, channels, data.numSamples);
    outBus.silenceFlags = 0;
    return kResultOk;
}

uint32 PLUGIN_API VoiceFocusProcessor::getLatencySamples ()
{
    return static_cast<uint32> (engine_.latencySamples ());
}

tresult PLUGIN_API VoiceFocusProcessor::setState (IBStream* state)
{
    if (!state)
        return kResultFalse;

    IBStreamer streamer (state, kLittleEndian);
    float savedFocus = 1.0f;
    int32 savedBypass = 0;
    if (!streamer.readFloat (savedFocus))
        return kResultFalse;
    if (!streamer.readInt32 (savedBypass))
        return kResultFalse;

    focus_ = savedFocus;
    bypass_ = savedBypass != 0;
    engine_.setFocus (focus_);
    engine_.setBypass (bypass_);
    return kResultOk;
}

tresult PLUGIN_API VoiceFocusProcessor::getState (IBStream* state)
{
    IBStreamer streamer (state, kLittleEndian);
    streamer.writeFloat (focus_);
    streamer.writeInt32 (bypass_ ? 1 : 0);
    return kResultOk;
}

} // namespace Vst
} // namespace Steinberg
