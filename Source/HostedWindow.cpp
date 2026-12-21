#include "HostedWindow.h"
#include "WindowCapture.h"

HostedWindow::HostedWindow (juce::AudioPluginInstance& instance,const juce::File& file,
                            const juce::File& scanner,std::function<void(bool)> callback)
    : DocumentWindow(instance.getName(),juce::Colour(0xff0b0e14),juce::DocumentWindow::closeButton),
      plugin(instance),imageFile(file),scannerFile(scanner),captured(std::move(callback))
{
    setUsingNativeTitleBar(true);
    setResizable(false,false);
}
HostedWindow::~HostedWindow()
{
    stopTimer(); cancelWorker();
    if (editor!=nullptr)
    {
        plugin.editorBeingDeleted(editor);
        clearContentComponent();
        editor=nullptr;
    }
}
bool HostedWindow::open()
{
    if (editor==nullptr)
    {
        if (!plugin.hasEditor()) return false;
        editor=plugin.createEditorIfNeeded();
        if (editor==nullptr) return false;
        setContentOwned(editor,true);
        centreWithSize(getWidth(),getHeight());
    }
    setVisible(true); toFront(true);
    if (!imageFile.existsAsFile()) captureAgain();
    return true;
}
void HostedWindow::cancelWorker()
{
    if (worker!=nullptr && worker->isRunning()) worker->kill();
    worker.reset(); temporary.reset();
}
void HostedWindow::closeButtonPressed()
{
    stopTimer(); cancelWorker(); setVisible(false);
}
void HostedWindow::captureAgain()
{
    cancelWorker(); attempts=0; startTimer(600);
}
bool HostedWindow::startWorker(void* nativeWindow)
{
    if (!scannerFile.existsAsFile()) return false;
    imageFile.getParentDirectory().createDirectory();
    temporary=std::make_unique<juce::TemporaryFile>(imageFile);
    worker=std::make_unique<juce::ChildProcess>();
    const auto handle=juce::String::toHexString(juce::int64(reinterpret_cast<std::uintptr_t>(nativeWindow)));
    const auto pid=juce::String(juce::int64(GetCurrentProcessId()));
    if (!worker->start(juce::StringArray { scannerFile.getFullPathName(),"--capture",handle,pid,
                                        temporary->getFile().getFullPathName() },0))
    { cancelWorker(); return false; }
    deadline=juce::Time::getMillisecondCounterHiRes()+5000;
    return true;
}
void HostedWindow::timerCallback()
{
    if (!isVisible()) { stopTimer(); cancelWorker(); return; }
    if (worker!=nullptr)
    {
        if (worker->isRunning() && juce::Time::getMillisecondCounterHiRes()<deadline) return;
        bool ok=false;
        if (!worker->isRunning() && worker->getExitCode()==0 && temporary!=nullptr)
        {
            const auto image=juce::ImageFileFormat::loadFrom(temporary->getFile());
            ok=window_capture::useful(image) && temporary->overwriteTargetFileWithTemporary();
        }
        cancelWorker();
        if (ok) { stopTimer(); if (captured) captured(true); return; }
    }
    if (getPeer()!=nullptr)
    {
        auto* native=getPeer()->getNativeHandle();
        const auto image=window_capture::read(static_cast<HWND>(native),false);
        if (window_capture::save(image,imageFile))
        { stopTimer(); if (captured) captured(true); return; }
        if (attempts>=2 && startWorker(native)) return;
    }
    if (++attempts>=8)
    { stopTimer(); if (captured) captured(false); }
}
