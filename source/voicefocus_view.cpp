#include "voicefocus_view.h"
#include "voicefocus_ids.h"

#include "pluginterfaces/gui/iplugview.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <windows.h>
#include <windowsx.h>

#ifndef kPlatformTypeHWND
#define kPlatformTypeHWND "HWND"
#endif

namespace Steinberg {
namespace Vst {

namespace
{
constexpr int kWidth = 460;
constexpr int kHeight = 268;
constexpr UINT_PTR kRefreshTimer = 1;
constexpr wchar_t kClassName[] = L"OpenAudioOpenVoiceView";

constexpr COLORREF kInk = RGB (18, 10, 28);
constexpr COLORREF kPlum = RGB (42, 22, 54);
constexpr COLORREF kCoral = RGB (255, 106, 84);
constexpr COLORREF kGold = RGB (255, 188, 74);
constexpr COLORREF kMint = RGB (86, 220, 184);
constexpr COLORREF kCream = RGB (255, 242, 228);
constexpr COLORREF kMuted = RGB (188, 160, 174);
constexpr COLORREF kTrack = RGB (52, 34, 64);

RECT sliderRect ()
{
    return RECT {36, 176, 424, 190};
}

bool containsSlider (int x, int y)
{
    const RECT s = sliderRect ();
    return x >= s.left - 10 && x <= s.right + 10 && y >= s.top - 20 && y <= s.bottom + 20;
}

void fillRound (HDC hdc, const RECT& r, int radius, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush (color);
    HPEN pen = CreatePen (PS_SOLID, 1, color);
    HGDIOBJ oldBrush = SelectObject (hdc, brush);
    HGDIOBJ oldPen = SelectObject (hdc, pen);
    RoundRect (hdc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject (hdc, oldBrush);
    SelectObject (hdc, oldPen);
    DeleteObject (brush);
    DeleteObject (pen);
}

void fillVerticalGradient (HDC hdc, const RECT& r, COLORREF top, COLORREF bottom)
{
    TRIVERTEX verts[2] {};
    verts[0].x = r.left;
    verts[0].y = r.top;
    verts[0].Red = static_cast<COLOR16> (GetRValue (top) << 8);
    verts[0].Green = static_cast<COLOR16> (GetGValue (top) << 8);
    verts[0].Blue = static_cast<COLOR16> (GetBValue (top) << 8);
    verts[0].Alpha = 0;
    verts[1].x = r.right;
    verts[1].y = r.bottom;
    verts[1].Red = static_cast<COLOR16> (GetRValue (bottom) << 8);
    verts[1].Green = static_cast<COLOR16> (GetGValue (bottom) << 8);
    verts[1].Blue = static_cast<COLOR16> (GetBValue (bottom) << 8);
    verts[1].Alpha = 0;
    GRADIENT_RECT span {0, 1};
    GradientFill (hdc, verts, 2, &span, 1, GRADIENT_FILL_RECT_V);
}

HFONT makeFont (int size, int weight)
{
    return CreateFontW (size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                        DEFAULT_PITCH, L"Segoe UI");
}

void drawMeter (HDC hdc, float focus)
{
    constexpr int kBars = 14;
    constexpr int kBaseY = 118;
    const int pattern[kBars] = {10, 18, 28, 22, 36, 30, 42, 34, 26, 38, 24, 16, 20, 12};
    for (int i = 0; i < kBars; ++i)
    {
        const int h = 8 + static_cast<int> (pattern[i] * (0.28f + 0.72f * focus));
        RECT bar {292 + i * 10, kBaseY - h, 298 + i * 10, kBaseY};
        const COLORREF color = (i % 3 == 0) ? kGold : ((i % 3 == 1) ? kCoral : kMint);
        fillRound (hdc, bar, 4, color);
    }
}
} // namespace

VoiceFocusView::VoiceFocusView (EditController* controller)
    : CPluginView (nullptr), controller_ (controller)
{
    ViewRect r (0, 0, kWidth, kHeight);
    setRect (r);
}

VoiceFocusView::~VoiceFocusView ()
{
    if (hwnd_)
        removed ();
}

tresult PLUGIN_API VoiceFocusView::isPlatformTypeSupported (FIDString type)
{
    if (type && strcmp (type, kPlatformTypeHWND) == 0)
        return kResultTrue;
    return kResultFalse;
}

tresult PLUGIN_API VoiceFocusView::attached (void* parent, FIDString type)
{
    if (isPlatformTypeSupported (type) != kResultTrue)
        return kResultFalse;

    WNDCLASSW existing {};
    if (!GetClassInfoW (GetModuleHandleW (nullptr), kClassName, &existing))
    {
        WNDCLASSW wc {};
        wc.lpfnWndProc = VoiceFocusView::wndProc;
        wc.hInstance = GetModuleHandleW (nullptr);
        wc.lpszClassName = kClassName;
        wc.hCursor = LoadCursor (nullptr, IDC_ARROW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.hbrBackground = nullptr;
        RegisterClassW (&wc);
    }

    hwnd_ = CreateWindowExW (0, kClassName, L"Open Voice",
                             WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                             0, 0, kWidth, kHeight,
                             static_cast<HWND> (parent), nullptr,
                             GetModuleHandleW (nullptr), this);
    if (!hwnd_)
        return kResultFalse;

    lastFocus_ = focusValue ();
    SetTimer (hwnd_, kRefreshTimer, 50, nullptr);
    systemWindow = hwnd_;
    attachedToParent ();
    return kResultOk;
}

tresult PLUGIN_API VoiceFocusView::removed ()
{
    if (hwnd_)
    {
        KillTimer (hwnd_, kRefreshTimer);
        DestroyWindow (hwnd_);
        hwnd_ = nullptr;
        systemWindow = nullptr;
    }
    removedFromParent ();
    return kResultOk;
}

float VoiceFocusView::focusValue () const
{
    return controller_ ? static_cast<float> (controller_->getParamNormalized (kParamFocus)) : 1.0f;
}

void VoiceFocusView::refreshIfNeeded ()
{
    const float focus = focusValue ();
    if (std::fabs (focus - lastFocus_) > 0.0005f)
    {
        lastFocus_ = focus;
        InvalidateRect (hwnd_, nullptr, FALSE);
    }
}

void VoiceFocusView::endDrag ()
{
    if (!dragging_ || !controller_)
        return;
    controller_->endEdit (kParamFocus);
    dragging_ = false;
}

void VoiceFocusView::nudgeFocus (int wheelDelta)
{
    if (!controller_)
        return;
    const float step = wheelDelta > 0 ? 0.02f : -0.02f;
    const float value = std::max (0.f, std::min (1.f, focusValue () + step));
    controller_->beginEdit (kParamFocus);
    controller_->setParamNormalized (kParamFocus, value);
    controller_->performEdit (kParamFocus, value);
    controller_->endEdit (kParamFocus);
    lastFocus_ = value;
    InvalidateRect (hwnd_, nullptr, FALSE);
}

void VoiceFocusView::updateFromMouse (int x, int y, bool beginEdit)
{
    if (!controller_)
        return;

    if (beginEdit && containsSlider (x, y))
    {
        dragging_ = true;
        controller_->beginEdit (kParamFocus);
    }
    if (!dragging_)
        return;

    const RECT s = sliderRect ();
    const float t = static_cast<float> (x - s.left) / static_cast<float> (s.right - s.left);
    const float value = std::max (0.f, std::min (1.f, t));
    controller_->setParamNormalized (kParamFocus, value);
    controller_->performEdit (kParamFocus, value);
    lastFocus_ = value;
    InvalidateRect (hwnd_, nullptr, FALSE);
}

void VoiceFocusView::paint (HDC hdc)
{
    RECT client {0, 0, kWidth, kHeight};
    fillVerticalGradient (hdc, client, kPlum, kInk);

    RECT rail {0, 0, 8, kHeight};
    fillVerticalGradient (hdc, rail, kCoral, kGold);

    HBRUSH glow = CreateSolidBrush (RGB (58, 28, 62));
    HPEN glowPen = CreatePen (PS_SOLID, 1, RGB (58, 28, 62));
    HGDIOBJ oldBrush = SelectObject (hdc, glow);
    HGDIOBJ oldPen = SelectObject (hdc, glowPen);
    Ellipse (hdc, 330, -40, 500, 130);
    SelectObject (hdc, oldBrush);
    SelectObject (hdc, oldPen);
    DeleteObject (glow);
    DeleteObject (glowPen);

    SetBkMode (hdc, TRANSPARENT);

    HFONT titleFont = makeFont (28, FW_SEMIBOLD);
    HFONT bodyFont = makeFont (15, FW_NORMAL);
    HFONT smallFont = makeFont (13, FW_NORMAL);
    HFONT valueFont = makeFont (26, FW_SEMIBOLD);
    HGDIOBJ oldFont = SelectObject (hdc, titleFont);

    SetTextColor (hdc, kCream);
    TextOutW (hdc, 28, 20, L"Open Voice", 10);

    SelectObject (hdc, smallFont);
    SetTextColor (hdc, kGold);
    TextOutW (hdc, 292, 28, L"Open Audio", 10);

    SelectObject (hdc, bodyFont);
    SetTextColor (hdc, kMuted);
    TextOutW (hdc, 28, 60, L"Cuts background noise and keyboard clicks.", 42);
    TextOutW (hdc, 28, 80, L"Keeps your voice clear while you talk.", 38);

    const float focus = focusValue ();
    drawMeter (hdc, focus);

    wchar_t amount[32];
    swprintf (amount, 32, L"%d%%", static_cast<int> (std::lround (focus * 100.f)));
    SelectObject (hdc, bodyFont);
    SetTextColor (hdc, kMint);
    TextOutW (hdc, 28, 142, L"Focus", 5);
    SelectObject (hdc, valueFont);
    SetTextColor (hdc, kGold);
    SIZE valueSize {};
    GetTextExtentPoint32W (hdc, amount, static_cast<int> (wcslen (amount)), &valueSize);
    TextOutW (hdc, 424 - valueSize.cx, 136, amount, static_cast<int> (wcslen (amount)));

    const RECT s = sliderRect ();
    fillRound (hdc, s, 14, kTrack);

    RECT fill = s;
    fill.right = s.left + static_cast<int> ((s.right - s.left) * focus);
    if (fill.right < fill.left + 14)
        fill.right = fill.left + 14;
    fillRound (hdc, fill, 14, kCoral);

    const int knobX = s.left + static_cast<int> ((s.right - s.left) * focus);
    HBRUSH knob = CreateSolidBrush (kCream);
    HPEN knobPen = CreatePen (PS_SOLID, 3, kGold);
    oldBrush = SelectObject (hdc, knob);
    oldPen = SelectObject (hdc, knobPen);
    Ellipse (hdc, knobX - 11, s.top - 9, knobX + 11, s.bottom + 9);
    SelectObject (hdc, oldBrush);
    SelectObject (hdc, oldPen);
    DeleteObject (knob);
    DeleteObject (knobPen);

    SelectObject (hdc, smallFont);
    SetTextColor (hdc, RGB (168, 138, 150));
    TextOutW (hdc, 28, 202, L"Less cleanup", 12);
    TextOutW (hdc, 340, 202, L"More cleanup", 12);

    SetTextColor (hdc, RGB (150, 122, 138));
    TextOutW (hdc, 28, 236, L"On-device cleanup. Nothing leaves this PC.", 42);

    SelectObject (hdc, oldFont);
    DeleteObject (titleFont);
    DeleteObject (bodyFont);
    DeleteObject (smallFont);
    DeleteObject (valueFont);
}

LRESULT CALLBACK VoiceFocusView::wndProc (HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    VoiceFocusView* self = nullptr;
    if (msg == WM_NCCREATE)
    {
        auto* cs = reinterpret_cast<CREATESTRUCTW*> (lParam);
        self = static_cast<VoiceFocusView*> (cs->lpCreateParams);
        SetWindowLongPtrW (hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR> (self));
    }
    else
    {
        self = reinterpret_cast<VoiceFocusView*> (GetWindowLongPtrW (hwnd, GWLP_USERDATA));
    }

    if (!self)
        return DefWindowProcW (hwnd, msg, wParam, lParam);

    switch (msg)
    {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint (hwnd, &ps);
            RECT client {};
            GetClientRect (hwnd, &client);
            HDC mem = CreateCompatibleDC (hdc);
            HBITMAP bmp = CreateCompatibleBitmap (hdc, client.right, client.bottom);
            HGDIOBJ oldBmp = SelectObject (mem, bmp);
            self->paint (mem);
            BitBlt (hdc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
            SelectObject (mem, oldBmp);
            DeleteObject (bmp);
            DeleteDC (mem);
            EndPaint (hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
            SetCapture (hwnd);
            self->updateFromMouse (GET_X_LPARAM (lParam), GET_Y_LPARAM (lParam), true);
            return 0;
        case WM_MOUSEMOVE:
            if (self->dragging_)
                self->updateFromMouse (GET_X_LPARAM (lParam), GET_Y_LPARAM (lParam), false);
            return 0;
        case WM_LBUTTONUP:
            self->endDrag ();
            ReleaseCapture ();
            return 0;
        case WM_MOUSEWHEEL:
            self->nudgeFocus (GET_WHEEL_DELTA_WPARAM (wParam));
            return 0;
        case WM_TIMER:
            self->refreshIfNeeded ();
            return 0;
        default:
            break;
    }
    return DefWindowProcW (hwnd, msg, wParam, lParam);
}

} // namespace Vst
} // namespace Steinberg
