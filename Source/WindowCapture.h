#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace window_capture
{
inline bool useful (const juce::Image& image)
{
    if (! image.isValid() || image.getWidth()<80 || image.getHeight()<60) return false;
    int low=255, high=0;
    juce::Image::BitmapData pixels (image,juce::Image::BitmapData::readOnly);
    for (int y=0;y<image.getHeight();y+=12)
        for (int x=0;x<image.getWidth();x+=12)
        {
            const auto c=pixels.getPixelColour(x,y);
            const int v=(int(c.getRed())+c.getGreen()+c.getBlue())/3;
            low=std::min(low,v); high=std::max(high,v);
        }
    return high-low>8;
}

// The screen path is limited to the visible foreground window. The print path
// is run in the helper process because some editors can block in PrintWindow.
inline juce::Image read (HWND hwnd, bool printWindow)
{
    if (hwnd==nullptr || ! IsWindow(hwnd) || IsIconic(hwnd)) return {};
    RECT rect {};
    if (! GetClientRect(hwnd,&rect)) return {};
    const int w=rect.right-rect.left, h=rect.bottom-rect.top;
    if (w<80 || h<60 || w>4096 || h>4096) return {};
    POINT origin { 0,0 };
    if (! printWindow)
    {
        if (! IsWindowVisible(hwnd) || GetAncestor(GetForegroundWindow(),GA_ROOT)!=hwnd
            || ! ClientToScreen(hwnd,&origin)) return {};
        for (const POINT pt : { POINT{origin.x+2,origin.y+2}, POINT{origin.x+w-3,origin.y+2},
                                POINT{origin.x+2,origin.y+h-3}, POINT{origin.x+w-3,origin.y+h-3},
                                POINT{origin.x+w/2,origin.y+h/2} })
            if (GetAncestor(WindowFromPoint(pt),GA_ROOT)!=hwnd) return {};
    }

    HDC screen=GetDC(nullptr);
    if (screen==nullptr) return {};
    HDC memory=CreateCompatibleDC(screen);
    BITMAPINFO info {};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w; info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
    info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;
    HBITMAP bitmap=memory!=nullptr ? CreateDIBSection(screen,&info,DIB_RGB_COLORS,&pixels,nullptr,0) : nullptr;
    juce::Image image;
    if (bitmap!=nullptr && pixels!=nullptr)
    {
        auto old=SelectObject(memory,bitmap);
        std::memset(pixels,0,size_t(w)*size_t(h)*4);
        const bool ok=printWindow ? PrintWindow(hwnd,memory,0x00000001|0x00000002)!=0
                                  : BitBlt(memory,0,0,w,h,screen,origin.x,origin.y,SRCCOPY)!=0;
        GdiFlush();
        if (ok)
        {
            image=juce::Image(juce::Image::RGB,w,h,false);
            juce::Image::BitmapData dest(image,juce::Image::BitmapData::writeOnly);
            auto* src=static_cast<const unsigned char*>(pixels);
            for (int y=0;y<h;++y)
                for (int x=0;x<w;++x)
                {
                    const auto* p=src+(size_t(y)*size_t(w)+size_t(x))*4;
                    dest.setPixelColour(x,y,juce::Colour(p[2],p[1],p[0]));
                }
        }
        SelectObject(memory,old);
    }
    if (bitmap!=nullptr) DeleteObject(bitmap);
    if (memory!=nullptr) DeleteDC(memory);
    ReleaseDC(nullptr,screen);
    if (! useful(image)) return {};
    if (w>1400 || h>1000)
    {
        const double scale=std::min(1400.0/w,1000.0/h);
        image=image.rescaled(std::max(1,int(w*scale)),std::max(1,int(h*scale)),
                             juce::Graphics::highResamplingQuality);
    }
    return image;
}
inline bool save (const juce::Image& image,const juce::File& destination)
{
    if (! useful(image)) return false;
    destination.getParentDirectory().createDirectory();
    juce::TemporaryFile temporary(destination);
    {
        juce::FileOutputStream stream(temporary.getFile());
        if (! stream.openedOk()) return false;
        juce::PNGImageFormat png;
        if (! png.writeImageToStream(image,stream)) return false;
        stream.flush();
        if (stream.getStatus().failed()) return false;
    }
    return temporary.overwriteTargetFileWithTemporary();
}
}
