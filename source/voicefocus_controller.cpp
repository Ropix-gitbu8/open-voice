#include "voicefocus_controller.h"
#include "voicefocus_ids.h"
#include "voicefocus_view.h"

#include "base/source/fstreamer.h"
#include "pluginterfaces/base/ustring.h"

namespace Steinberg {
namespace Vst {

tresult PLUGIN_API VoiceFocusController::initialize (FUnknown* context)
{
    const tresult result = EditControllerEx1::initialize (context);
    if (result != kResultOk)
        return result;

    parameters.addParameter (STR16 ("Focus"), STR16 ("%"), 0, 1.0,
                             ParameterInfo::kCanAutomate, kParamFocus);
    parameters.addParameter (STR16 ("Bypass"), nullptr, 1, 0,
                             ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass, kParamBypass);
    return kResultOk;
}

tresult PLUGIN_API VoiceFocusController::setComponentState (IBStream* state)
{
    if (!state)
        return kResultFalse;

    IBStreamer streamer (state, kLittleEndian);
    float focus = 1.0f;
    int32 bypass = 0;
    if (!streamer.readFloat (focus))
        return kResultFalse;
    if (!streamer.readInt32 (bypass))
        return kResultFalse;

    setParamNormalized (kParamFocus, focus);
    setParamNormalized (kParamBypass, bypass ? 1.0 : 0.0);
    return kResultOk;
}

IPlugView* PLUGIN_API VoiceFocusController::createView (FIDString name)
{
    if (name && FIDStringsEqual (name, ViewType::kEditor))
        return new VoiceFocusView (this);
    return nullptr;
}

} // namespace Vst
} // namespace Steinberg
