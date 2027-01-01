#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"

namespace Steinberg {
namespace Vst {

class VoiceFocusController : public EditControllerEx1
{
public:
    static FUnknown* createInstance (void*)
    {
        return static_cast<IEditController*> (new VoiceFocusController);
    }

    tresult PLUGIN_API initialize (FUnknown* context) SMTG_OVERRIDE;
    tresult PLUGIN_API setComponentState (IBStream* state) SMTG_OVERRIDE;
    IPlugView* PLUGIN_API createView (FIDString name) SMTG_OVERRIDE;
};

} // namespace Vst
} // namespace Steinberg
