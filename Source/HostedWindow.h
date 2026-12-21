#pragma once
#include "Catalog.h"
#include <juce_gui_extra/juce_gui_extra.h>

class HostedWindow final : public juce::DocumentWindow, private juce::Timer
{
public:
    HostedWindow (juce::AudioPluginInstance&, const juce::File& thumbnail,
                  std::function<void(bool)> onCapture);
    ~HostedWindow() override;
    bool open();
    void captureAgain();
    void closeButtonPressed() override;
private:
    void timerCallback() override;
    bool captureWindow();
    juce::AudioPluginInstance& plugin;
    juce::AudioProcessorEditor* editor = nullptr;
    juce::File imageFile;
    std::function<void(bool)> captured;
    int attempts = 0;
};
