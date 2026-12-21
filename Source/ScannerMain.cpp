#include <juce_audio_processors/juce_audio_processors.h>
#include "WindowCapture.h"
#include <windows.h>
#include <shellapi.h>
#include <cmath>
#include <iostream>

// Each candidate is inspected in a separate process.
int main()
{
    int argc = 0;
    auto argv = CommandLineToArgvW (GetCommandLineW(), &argc);
    if (argv!=nullptr && argc==5 && juce::String(argv[1])=="--capture")
    {
        const auto address=juce::String(argv[2]).getHexValue64();
        const auto expectedPid=juce::String(argv[3]).getLargeIntValue();
        const juce::File destination{juce::String(argv[4])};
        LocalFree(argv);
        juce::ScopedJuceInitialiser_GUI init;
        const auto hwnd=reinterpret_cast<HWND>(static_cast<std::uintptr_t>(address));
        DWORD pid=0;
        GetWindowThreadProcessId(hwnd,&pid);
        if (pid==0 || juce::int64(pid)!=expectedPid) return 4;
        return window_capture::save(window_capture::read(hwnd,true),destination) ? 0 : 5;
    }
    if (argv == nullptr || argc != 3) { if (argv != nullptr) LocalFree (argv); return 1; }
    const bool verify = juce::String (argv[1]) == "--verify";
    const juce::String input (verify ? argv[2] : argv[1]), output (argv[2]);
    LocalFree (argv);
    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioPluginFormatManager formats;
    formats.addDefaultFormats();
    juce::OwnedArray<juce::PluginDescription> descriptions;
    for (int i = 0; i < formats.getNumFormats(); ++i)
        if (formats.getFormat(i)->fileMightContainThisPluginType(input))
            formats.getFormat(i)->findAllTypesForFile(descriptions,input);

    juce::XmlElement root ("SCAN");
    for (auto* desc : descriptions)
    {
        if (desc->name.equalsIgnoreCase("Channel Browser")) continue;
        // List descriptions without opening every installed plug-in.
        if (! verify)
        {
            if (auto xml = desc->createXml()) root.addChildElement (xml.release());
            continue;
        }
        // Verification explicitly instantiates and renders the instrument.
        juce::String error;
        auto instance = formats.createPluginInstance (*desc,48000,256,error);
        if (instance == nullptr || (desc->isInstrument && ! instance->acceptsMidi())) continue;
        instance->enableAllBuses();
        desc->numInputChannels = instance->getTotalNumInputChannels();
        desc->numOutputChannels = instance->getTotalNumOutputChannels();
        if (desc->numOutputChannels <= 0) continue;

        if (verify)
        {
            instance->setPlayConfigDetails (0,2,48000,256);
            instance->prepareToPlay (48000,256);
            juce::AudioBuffer<float> audio (2,256);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn(1,60,0.8f),0);
            double energy = 0;
            for (int block = 0; block < 8; ++block)
            {
                audio.clear(); instance->processBlock(audio,midi); midi.clear();
                for (int ch = 0; ch < 2; ++ch)
                    for (int sample = 0; sample < 256; ++sample)
                    {
                        const float x = audio.getSample(ch,sample);
                        if (! std::isfinite(x)) return 3;
                        energy += x*x;
                    }
            }
            instance->releaseResources();
            std::cerr << "Rendered energy: " << energy << "\n";
            if (energy > 0.00001) return 0;
        }
        else if (auto xml = desc->createXml()) root.addChildElement(xml.release());
    }
    if (verify) { std::cerr << "Instrument verification failed for " << input << "\n"; return 2; }
    return root.writeTo (juce::File(output)) ? 0 : 2;
}
