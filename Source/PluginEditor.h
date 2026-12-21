#pragma once

#include "PluginProcessor.h"

class ChannelBrowserEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ChannelBrowserEditor (ChannelBrowserProcessor&);
    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelBrowserEditor)
};
