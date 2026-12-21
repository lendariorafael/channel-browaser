#include "HostedWindow.h"
#include <windows.h>
#include <algorithm>

HostedWindow::HostedWindow (juce::AudioPluginInstance& instance, const juce::File& file,
                            std::function<void(bool)> callback)
    : DocumentWindow (instance.getName(), juce::Colour (0xff0b0e14),
                      juce::DocumentWindow::closeButton),
      plugin (instance), imageFile (file), captured (std::move (callback))
{
    setUsingNativeTitleBar (true);
    setResizable (false, false);
}
HostedWindow::~HostedWindow()
{
    stopTimer();
    if (editor != nullptr)
    {
        plugin.editorBeingDeleted (editor);
        clearContentComponent();
        editor = nullptr;
    }
}
bool HostedWindow::open()
{
    if (editor == nullptr)
    {
        if (! plugin.hasEditor()) return false;
        editor = plugin.createEditorIfNeeded();
        if (editor == nullptr) return false;
        setContentOwned (editor, true);
        centreWithSize (getWidth(), getHeight());
    }
    setVisible (true);
    toFront (true);
    if (! imageFile.existsAsFile()) captureAgain();
    return true;
}
void HostedWindow::closeButtonPressed() { stopTimer(); setVisible (false); }
void HostedWindow::captureAgain() { attempts = 0; startTimer (900); }
void HostedWindow::timerCallback()
{
    if (! isVisible()) { stopTimer(); return; }
    if (captureWindow())
    {
        stopTimer();
        if (captured) captured (true);
    }
    else if (++attempts >= 10)
    {
        stopTimer();
        if (captured) captured (false);
    }
}
bool HostedWindow::captureWindow()
{
    if (getPeer() == nullptr) return false;
    auto hwnd = static_cast<HWND> (getPeer()->getNativeHandle());
    if (hwnd == nullptr || ! IsWindowVisible (hwnd) || IsIconic (hwnd)
        || GetAncestor (GetForegroundWindow(), GA_ROOT) != hwnd) return false;
    RECT rect {};
    if (! GetClientRect (hwnd, &rect)) return false;
    POINT origin { 0, 0 };
    if (! ClientToScreen (hwnd, &origin)) return false;
    const int w = rect.right - rect.left, h = rect.bottom - rect.top;
    if (w < 80 || h < 60 || w > 4096 || h > 4096) return false;
    // Only capture a visible, foreground plugin window.
    for (const POINT pt : { POINT { origin.x+2, origin.y+2 },
                            POINT { origin.x+w-3, origin.y+2 },
                            POINT { origin.x+2, origin.y+h-3 },
                            POINT { origin.x+w-3, origin.y+h-3 },
                            POINT { origin.x+w/2, origin.y+h/2 } })
        if (GetAncestor (WindowFromPoint (pt), GA_ROOT) != hwnd) return false;

    HDC screen = GetDC (nullptr);
    if (screen == nullptr) return false;
    HDC memory = CreateCompatibleDC (screen);
    BITMAPINFO info {};
    info.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w; info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = memory != nullptr ? CreateDIBSection (screen, &info, DIB_RGB_COLORS,
                                                          &pixels, nullptr, 0) : nullptr;
    bool ok = false;
    juce::Image image;
    if (bitmap != nullptr && pixels != nullptr)
    {
        auto old = SelectObject (memory, bitmap);
        ok = BitBlt (memory, 0, 0, w, h, screen, origin.x, origin.y, SRCCOPY) != 0;
        GdiFlush();
        if (ok)
        {
            image = juce::Image (juce::Image::RGB, w, h, false);
            auto* src = static_cast<const unsigned char*> (pixels);
            unsigned low = 255, high = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const auto* p = src + (y*w+x)*4;
                    image.setPixelAt (x,y,juce::Colour (p[2],p[1],p[0]));
                    if ((x % 16) == 0 && (y % 16) == 0)
                    { const unsigned v = (unsigned(p[0])+p[1]+p[2])/3; low = std::min(low,v); high = std::max(high,v); }
                }
            ok = high > low + 8;
        }
        SelectObject (memory, old);
    }
    if (bitmap != nullptr) DeleteObject (bitmap);
    if (memory != nullptr) DeleteDC (memory);
    ReleaseDC (nullptr, screen);
    if (! ok) return false;
    if (image.getWidth() > 1400 || image.getHeight() > 1000)
    {
        const double scale = std::min (1400.0/image.getWidth(),1000.0/image.getHeight());
        image = image.rescaled (std::max(1,int(image.getWidth()*scale)),
                                std::max(1,int(image.getHeight()*scale)),juce::Graphics::highResamplingQuality);
    }
    imageFile.getParentDirectory().createDirectory();
    juce::TemporaryFile temporary (imageFile);
    {
        juce::FileOutputStream stream (temporary.getFile());
        if (! stream.openedOk()) return false;
        juce::PNGImageFormat png;
        if (! png.writeImageToStream (image, stream)) return false;
        stream.flush();
    }
    return temporary.overwriteTargetFileWithTemporary();
}
