#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
// A quiet diagnostic tone confirms that the VST3 receives MIDI.
class TestSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

class TestVoice final : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<TestSound*> (sound) != nullptr;
    }
    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
    {
        phase = 0;
        step = juce::MidiMessage::getMidiNoteInHertz (note) / getSampleRate();
        amplitude = 0.12f * velocity;
        envelope = 0;
        releasing = false;
    }
    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) releasing = true;
        else { clearCurrentNote(); envelope = 0; }
    }
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>& output, int start, int count) override
    {
        if (! isVoiceActive()) return;
        const float attack = float (1.0 / (getSampleRate() * 0.008));
        const float release = float (std::exp (-1.0 / (getSampleRate() * 0.10)));
        for (int i = 0; i < count; ++i)
        {
            if (releasing) envelope *= release;
            else envelope = std::min (1.0f, envelope + attack);
            if (releasing && envelope < 0.0001f)
            {
                clearCurrentNote();
                break;
            }
            const float sample = amplitude * envelope * float (std::sin (6.28318530718 * phase));
            for (int ch = 0; ch < output.getNumChannels(); ++ch)
                output.addSample (ch, start + i, sample);
            phase += step;
            phase -= std::floor (phase);
        }
    }
private:
    double phase = 0, step = 0;
    float amplitude = 0, envelope = 0;
    bool releasing = false;
};
}

ChannelBrowserProcessor::ChannelBrowserProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < 8; ++i) testSynth.addVoice (new TestVoice());
    testSynth.addSound (new TestSound());
}

void ChannelBrowserProcessor::prepareToPlay (double sampleRate, int)
{
    testSynth.setCurrentPlaybackSampleRate (sampleRate);
}

void ChannelBrowserProcessor::releaseResources()
{
    testSynth.allNotesOff (0, false);
}

bool ChannelBrowserProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto output = layout.getMainOutputChannelSet();
    return layout.getMainInputChannelSet().isDisabled()
        && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
}

void ChannelBrowserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals guard;
    buffer.clear();
    testSynth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
}

void ChannelBrowserProcessor::getStateInformation (juce::MemoryBlock& data)
{
    data.reset();
}

void ChannelBrowserProcessor::setStateInformation (const void*, int) {}

juce::AudioProcessorEditor* ChannelBrowserProcessor::createEditor()
{
    return new ChannelBrowserEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelBrowserProcessor();
}
