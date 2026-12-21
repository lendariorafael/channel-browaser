#include <juce_gui_basics/juce_gui_basics.h>
#include <windows.h>
#include <iostream>

static void drawFixture(HWND hwnd,HDC dc)
{
    RECT r {}; GetClientRect(hwnd,&r);
    HBRUSH dark=CreateSolidBrush(RGB(15,25,45)), light=CreateSolidBrush(RGB(85,160,245));
    FillRect(dc,&r,dark);
    RECT block { 24,24,190,105 };
    FillRect(dc,&block,light);
    DeleteObject(dark); DeleteObject(light);
}
static LRESULT CALLBACK fixtureProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp)
{
    if(message==WM_PRINT || message==WM_PRINTCLIENT) { drawFixture(hwnd,reinterpret_cast<HDC>(wp)); return 0; }
    if(message==WM_PAINT)
    {
        PAINTSTRUCT paint {};
        auto dc=BeginPaint(hwnd,&paint); drawFixture(hwnd,dc); EndPaint(hwnd,&paint); return 0;
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}
int main(int argc,char** argv)
{
    if(argc!=2) return 1;
    juce::ScopedJuceInitialiser_GUI init;
    WNDCLASSW wc {}; wc.lpfnWndProc=fixtureProc; wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"ChannelBrowserCaptureFixture";
    if(!RegisterClassW(&wc)) return 2;
    auto hwnd=CreateWindowExW(0,wc.lpszClassName,L"Capture test",WS_OVERLAPPEDWINDOW,
                             20,20,320,200,nullptr,nullptr,wc.hInstance,nullptr);
    if(hwnd==nullptr) return 3;
    ShowWindow(hwnd,SW_SHOWNOACTIVATE); UpdateWindow(hwnd);
    const auto output=juce::File::createTempFile(".png");
    const auto handle=juce::String::toHexString(juce::int64(reinterpret_cast<std::uintptr_t>(hwnd)));
    juce::ChildProcess child;
    if(!child.start(juce::StringArray{argv[1],"--capture",handle,
                    juce::String(juce::int64(GetCurrentProcessId())),output.getFullPathName()},0))
    { DestroyWindow(hwnd); return 4; }
    const auto deadline=juce::Time::getMillisecondCounterHiRes()+10000;
    while(child.isRunning() && juce::Time::getMillisecondCounterHiRes()<deadline)
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
    if(child.isRunning()) child.kill();
    const bool ok=child.getExitCode()==0 && juce::ImageFileFormat::loadFrom(output).isValid();
    output.deleteFile(); DestroyWindow(hwnd); UnregisterClassW(wc.lpszClassName,wc.hInstance);
    if(!ok) { std::cerr << "Native window capture failed\n"; return 5; }
    std::cout << "Native window capture passed\n";
    return 0;
}
