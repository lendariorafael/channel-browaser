#include <juce_audio_processors/juce_audio_processors.h>
#include <windows.h>
#include <shellapi.h>
#include <cmath>
#include <iostream>

// Runs in a separate process so an incompatible instrument cannot interrupt the DAW scan.
int main()
{
    int argc = 0;
    auto argv = CommandLineToArgvW (GetCommandLineW(), &argc);
    if (argv == nullptr || argc != 3) { if (argv != nullptr) LocalFree (argv); return 1; }
    const bool verify = juce::String (argv[1]) == "--verify";
    const juce::String input (verify ? argv[2] : argv[1]), output (argv[2]);
    LocalFree (argv);
    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioPluginFormatManager formats;
    formats.addDefaultFormats();
    if (verify)
    {
        juce::OwnedArray<juce::PluginDescription> descriptions;
        for (int i=0;i<formats.getNumFormats();++i)
            if (formats.getFormat(i)->fileMightContainThisPluginType(input))
                formats.getFormat(i)->findAllTypesForFile(descriptions,input);
        std::cerr << "Found " << descriptions.size() << " descriptions for " << input << "\n";
        for (auto* desc : descriptions)
        {
            if (! desc->isInstrument || desc->numOutputChannels <= 0) continue;
            juce::String error;
            auto instance=formats.createPluginInstance(*desc,48000,256,error);
            if (instance == nullptr || ! instance->acceptsMidi())
            { std::cerr << "Could not load instrument: " << error << "\n"; continue; }
            instance->setPlayConfigDetails(0,2,48000,256);
            instance->prepareToPlay(48000,256);
            juce::AudioBuffer<float> audio(2,256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1,60,0.8f),0);
            double energy=0;
            for (int block=0;block<8;++block)
            {
                audio.clear(); instance->processBlock(audio,midi); midi.clear();
                for(int ch=0;ch<2;++ch)
                    for(int sample=0;sample<256;++sample)
                    {
                        const float x=audio.getSample(ch,sample);
                        if (! std::isfinite(x)) return 3;
                        energy+=x*x;
                    }
            }
            instance->releaseResources();
            std::cerr << "Rendered energy: " << energy << "\n";
            if (energy>0.00001) return 0;
        }
        return 2;
    }
    juce::XmlElement root ("SCAN");
    for (int i = 0; i < formats.getNumFormats(); ++i)
    {
        auto* format = formats.getFormat (i);
        if (! format->fileMightContainThisPluginType (input)) continue;
        juce::OwnedArray<juce::PluginDescription> descriptions;
        format->findAllTypesForFile (descriptions, input);
        for (auto* desc : descriptions)
        {
            if (! desc->isInstrument || desc->numOutputChannels <= 0
                || desc->name.equalsIgnoreCase ("Channel Browser")) continue;
            if (auto xml = desc->createXml()) root.addChildElement (xml.release());
        }
    }
    return root.writeTo (juce::File (output)) ? 0 : 2;
}
