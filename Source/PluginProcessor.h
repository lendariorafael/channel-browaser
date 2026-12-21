#pragma once
#include "Catalog.h"
#include "HostedWindow.h"
#include <memory>
#include <optional>

class ChannelBrowserProcessor final : public juce::AudioProcessor
{
public:
    explicit ChannelBrowserProcessor (bool scanOnStart=true);
    ~ChannelBrowserProcessor() override;
    const juce::String getName() const override { return "Channel Browser"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int,const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*,int) override;

    InstrumentCatalog& getCatalog() { return *catalog; }
    void loadInstrument (const juce::PluginDescription&, const juce::MemoryBlock& state = {});
    void toggleWindow();
    void captureWindow();
    std::optional<juce::PluginDescription> selected() const { return selectedDescription; }
    juce::String message() const { return hostMessage; }
    int revision() const { return imageRevision; }

private:
    int configure (juce::AudioPluginInstance&, double, int, bool instrument);
    juce::SharedResourcePointer<InstrumentCatalog> catalog;
    std::shared_ptr<juce::AudioPluginFormatManager> formats;
    std::unique_ptr<juce::AudioPluginInstance> hosted;
    std::unique_ptr<HostedWindow> window;
    juce::CriticalSection audioLock;
    juce::AudioBuffer<float> scratch;
    juce::MidiBuffer midiScratch;
    std::atomic<double> rate { 44100 };
    std::atomic<int> blockSize { 512 };
    int channels = 2, hostedInputChannels = 0;
    bool hostPrepared = false;
    juce::uint64 request = 0;
    std::optional<juce::PluginDescription> selectedDescription;
    juce::String hostMessage { "Seleciona um instrumento" };
    int imageRevision = 0;
    JUCE_DECLARE_WEAK_REFERENCEABLE (ChannelBrowserProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelBrowserProcessor)
};
