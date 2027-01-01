#pragma once

#include "public.sdk/source/common/pluginview.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include <windows.h>

namespace Steinberg {
namespace Vst {

class VoiceFocusView : public CPluginView
{
public:
    explicit VoiceFocusView (EditController* controller);
    ~VoiceFocusView () override;

    tresult PLUGIN_API isPlatformTypeSupported (FIDString type) SMTG_OVERRIDE;
    tresult PLUGIN_API attached (void* parent, FIDString type) SMTG_OVERRIDE;
    tresult PLUGIN_API removed () SMTG_OVERRIDE;

private:
    static LRESULT CALLBACK wndProc (HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void paint (HDC hdc);
    void updateFromMouse (int x, int y, bool beginEdit);
    void nudgeFocus (int wheelDelta);
    void endDrag ();
    void refreshIfNeeded ();
    float focusValue () const;

    EditController* controller_ = nullptr;
    HWND hwnd_ = nullptr;
    bool dragging_ = false;
    float lastFocus_ = -1.f;
};

} // namespace Vst
} // namespace Steinberg
