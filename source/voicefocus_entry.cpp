#include "voicefocus_cids.h"
#include "voicefocus_controller.h"
#include "voicefocus_processor.h"
#include "version.h"

#include "public.sdk/source/main/pluginfactory.h"

#define stringPluginName "Open Voice"

using namespace Steinberg::Vst;

BEGIN_FACTORY_DEF (stringCompanyName, stringCompanyWeb, stringCompanyEmail)

    DEF_CLASS2 (INLINE_UID_FROM_FUID (VoiceFocusProcessorUID),
                PClassInfo::kManyInstances,
                kVstAudioEffectClass,
                stringPluginName,
                Vst::kDistributable,
                VoiceFocusVST3Category,
                FULL_VERSION_STR,
                kVstVersionString,
                VoiceFocusProcessor::createInstance)

    DEF_CLASS2 (INLINE_UID_FROM_FUID (VoiceFocusControllerUID),
                PClassInfo::kManyInstances,
                kVstComponentControllerClass,
                stringPluginName " Controller",
                0,
                "",
                FULL_VERSION_STR,
                kVstVersionString,
                VoiceFocusController::createInstance)

END_FACTORY
