#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

class ChannelBrowserProcessor final : public juce::AudioProcessor
{
public:
    ChannelBrowserProcessor();
    const juce::String getName() const override { return "Channel Browser"; }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.8; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    juce::Synthesiser testSynth;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelBrowserProcessor)
};
