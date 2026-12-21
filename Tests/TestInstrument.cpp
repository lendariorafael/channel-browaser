#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>

class Fixture final : public juce::AudioProcessor
{
public:
    Fixture() : AudioProcessor (BusesProperties().withOutput ("Output",juce::AudioChannelSet::stereo(),true)) {}
    const juce::String getName() const override { return "Channel Browser Test Tone"; }
    void prepareToPlay (double sampleRate,int) override { sr=sampleRate; playing=false; phase=0; }
    void releaseResources() override {}
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int,const juce::String&) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*,int) override {}
    void processBlock (juce::AudioBuffer<float>& b,juce::MidiBuffer& midi) override
    {
        b.clear();
        for (const auto metadata : midi)
        {
            const auto m=metadata.getMessage();
            if (m.isNoteOn()) { playing=true; hz=juce::MidiMessage::getMidiNoteInHertz(m.getNoteNumber()); }
            if (m.isNoteOff() || m.isAllNotesOff()) playing=false;
        }
        for (int i=0;i<b.getNumSamples();++i)
        {
            if (! playing) continue;
            const float x=.1f*float(std::sin(phase));
            phase+=6.28318530718*hz/sr;
            for(int ch=0;ch<b.getNumChannels();++ch) b.setSample(ch,i,x);
        }
    }
private:
    double sr=44100, phase=0, hz=440;
    bool playing=false;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Fixture(); }
