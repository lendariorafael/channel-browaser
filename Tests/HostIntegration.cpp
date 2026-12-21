#include "PluginProcessor.h"
#include <cmath>
#include <iostream>

static bool waitForInstrument (ChannelBrowserProcessor& processor)
{
    const auto end=juce::Time::getMillisecondCounterHiRes()+15000;
    while (!processor.selected().has_value() && juce::Time::getMillisecondCounterHiRes()<end)
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
    if (!processor.selected()) std::cerr << processor.message() << "\n";
    return processor.selected().has_value();
}
static bool renders (ChannelBrowserProcessor& processor,int channels)
{
    juce::AudioBuffer<float> audio(channels,256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1,60,0.8f),0);
    double energy=0;
    for(int block=0;block<8;++block)
    {
        processor.processBlock(audio,midi);
        for(int ch=0;ch<channels;++ch)
            for(int i=0;i<256;++i)
            {
                const float x=audio.getSample(ch,i);
                if (!std::isfinite(x)) return false;
                energy+=x*x;
            }
    }
    return energy>0.00001;
}
int main(int argc,char** argv)
{
    if(argc!=2) return 1;
    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioPluginFormatManager formats;
    formats.addDefaultFormats();
    juce::OwnedArray<juce::PluginDescription> descriptions;
    for(int i=0;i<formats.getNumFormats();++i)
        if(formats.getFormat(i)->fileMightContainThisPluginType(argv[1]))
            formats.getFormat(i)->findAllTypesForFile(descriptions,argv[1]);
    if(descriptions.isEmpty()) { std::cerr << "No fixture description\n"; return 2; }
    ChannelBrowserProcessor first(false);
    first.prepareToPlay(48000,256);
    first.loadInstrument(*descriptions[0]);
    if(!waitForInstrument(first) || !renders(first,2))
    { std::cerr << "Stereo routing failed\n"; return 3; }

    juce::MemoryBlock state;
    first.getStateInformation(state);
    ChannelBrowserProcessor restored(false);
    auto layout=restored.getBusesLayout();
    layout.outputBuses.set(0,juce::AudioChannelSet::mono());
    if(!restored.setBusesLayout(layout)) return 4;
    restored.prepareToPlay(44100,128);
    restored.setStateInformation(state.getData(),int(state.getSize()));
    if(!waitForInstrument(restored) || !renders(restored,1))
    { std::cerr << "Restored mono routing failed\n"; return 5; }
    first.releaseResources(); restored.releaseResources();
    std::cout << "Hosted MIDI, stereo, mono and session restore passed\n";
    return 0;
}
