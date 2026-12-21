#pragma once
#include "Catalog.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <memory>

class HostedWindow final : public juce::DocumentWindow, private juce::Timer
{
public:
    HostedWindow (juce::AudioPluginInstance&, const juce::File& thumbnail, const juce::File& scanner,
                  std::function<void(bool)> onCapture);
    ~HostedWindow() override;
    bool open();
    void captureAgain();
    void closeButtonPressed() override;
private:
    void timerCallback() override;
    void cancelWorker();
    bool startWorker (void* nativeWindow);
    juce::AudioPluginInstance& plugin;
    juce::AudioProcessorEditor* editor=nullptr;
    juce::File imageFile, scannerFile;
    std::function<void(bool)> captured;
    std::unique_ptr<juce::ChildProcess> worker;
    std::unique_ptr<juce::TemporaryFile> temporary;
    double deadline=0;
    int attempts=0;
};
