#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

ChannelBrowserProcessor::ChannelBrowserProcessor (bool scanOnStart)
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), false)
                                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      formats (std::make_shared<juce::AudioPluginFormatManager>())
{
    formats->addDefaultFormats();
    if (scanOnStart) catalog->scan();
}
ChannelBrowserProcessor::~ChannelBrowserProcessor()
{
    window.reset();
    const juce::ScopedLock guard (audioLock);
    if (hosted != nullptr && hostPrepared) hosted->releaseResources();
    hosted.reset();
}
bool ChannelBrowserProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto out = layout.getMainOutputChannelSet();
    const auto in = layout.getMainInputChannelSet();
    return (in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}
int ChannelBrowserProcessor::configure (juce::AudioPluginInstance& instance, double sr, int block, bool instrument)
{
    auto layout = instance.getBusesLayout();
    for (auto& bus : layout.inputBuses) bus = juce::AudioChannelSet::disabled();
    for (int i = 0; i < layout.outputBuses.size(); ++i) layout.outputBuses.set (i, juce::AudioChannelSet::disabled());
    if (layout.outputBuses.isEmpty()) return 0;
    int out = 0;
    for (int outputChannels : { 2, 1 })
    {
        for (int inputChannels : { 2, 1, 0 })
        {
            if (instrument && inputChannels != 0) continue;
            if (!instrument && inputChannels == 0) continue;
            auto attempt = layout;
            attempt.outputBuses.set (0, outputChannels == 2 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono());
            if (inputChannels > 0)
            {
                if (attempt.inputBuses.isEmpty()) continue;
                attempt.inputBuses.set (0, inputChannels == 2 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono());
            }
            if (instance.setBusesLayout (attempt)) { out = outputChannels; break; }
        }
        if (out != 0) break;
    }
    if (out == 0) return 0;
    instance.setRateAndBufferSizeDetails (sr, block);
    instance.prepareToPlay (sr, block);
    return out;
}
void ChannelBrowserProcessor::prepareToPlay (double sr, int block)
{
    rate.store (sr); blockSize.store (std::max (1,block));
    const juce::ScopedLock guard (audioLock);
    scratch.setSize (2, std::max (1,block));
    midiScratch.ensureSize (16384);
    if (hosted != nullptr)
    {
        if (hostPrepared) hosted->releaseResources();
        hosted->setRateAndBufferSizeDetails (sr, std::max(1,block));
        hosted->prepareToPlay (sr, std::max(1,block));
        hostPrepared=true;
    }
}
void ChannelBrowserProcessor::releaseResources()
{
    const juce::ScopedLock guard (audioLock);
    if (hosted != nullptr && hostPrepared) hosted->releaseResources();
    hostPrepared=false;
}
void ChannelBrowserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals denormals;
    const juce::ScopedTryLock guard (audioLock);
    if (! guard.isLocked() || hosted == nullptr || ! hostPrepared || scratch.getNumSamples() == 0)
    { buffer.clear(); midi.clear(); return; }
    const int n = buffer.getNumSamples(), capacity = scratch.getNumSamples();
    for (int offset = 0; offset < n; offset += capacity)
    {
        const int count = std::min (capacity,n-offset);
        scratch.clear();
        midiScratch.clear();
        midiScratch.addEvents (midi,offset,count,-offset);
        for (int ch = 0; ch < std::min ({ hostedInputChannels, buffer.getNumChannels(), 2 }); ++ch)
            scratch.copyFrom (ch, 0, buffer, ch, offset, count);
        juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), std::max(channels, hostedInputChannels), count);
        hosted->processBlock (view,midiScratch);
        if (buffer.getNumChannels() == 1 && channels == 2)
        {
            buffer.copyFrom (0,offset,view,0,0,count);
            buffer.applyGain (0,offset,count,.5f);
            buffer.addFrom (0,offset,view,1,0,count,.5f);
        }
        else
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.copyFrom (ch,offset,view,std::min(ch,channels-1),0,count);
    }
    midi.clear();
}
void ChannelBrowserProcessor::loadInstrument (const juce::PluginDescription& desc, const juce::MemoryBlock& saved)
{
    if (! juce::File (desc.fileOrIdentifier).exists())
    {
        hostMessage = "Plugin em falta: " + desc.name + ". Reinstala-o ou adiciona a pasta correta.";
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Plugin em falta", hostMessage);
        return;
    }
    const auto token = ++request;
    hostMessage = "A carregar " + desc.name;
    juce::WeakReference<ChannelBrowserProcessor> weak (this);
    auto manager = formats;
    manager->createPluginInstanceAsync (desc,rate.load(),blockSize.load(),
        [weak,manager,token,desc,saved] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
        {
            auto* self = weak.get();
            if (self == nullptr || token != self->request) return;
            if (instance == nullptr || (desc.isInstrument && ! instance->acceptsMidi()))
            { self->hostMessage = error.isNotEmpty() ? error : "O plugin não aceita MIDI ou não tem saída de áudio"; return; }
            const int newChannels = self->configure (*instance,self->rate.load(),self->blockSize.load(),desc.isInstrument);
            if (newChannels == 0)
            { self->hostMessage = "Formato de áudio incompatível"; return; }
            if (saved.getSize() > 0) instance->setStateInformation (saved.getData(),int(saved.getSize()));
            self->window.reset();
            std::unique_ptr<juce::AudioPluginInstance> previous;
            bool previousPrepared=false;
            {
                const juce::ScopedLock guard (self->audioLock);
                previousPrepared=self->hostPrepared;
                previous = std::move (self->hosted);
                self->hosted = std::move (instance);
                self->hostPrepared=true;
                self->channels = newChannels;
                self->hostedInputChannels = desc.isInstrument ? 0 : self->hosted->getTotalNumInputChannels();
                self->selectedDescription = desc;
            }
            if (previous != nullptr && previousPrepared) previous->releaseResources();
            self->setLatencySamples (self->hosted->getLatencySamples());
            self->hostMessage = "Instrumento carregado";
            self->catalog->update (desc.createIdentifierString(), [] (InstrumentEntry& e) { ++e.uses; });
            ++self->imageRevision;
            if (! self->catalog->thumbnail(desc.createIdentifierString()).existsAsFile())
                self->toggleWindow();
        });
}
void ChannelBrowserProcessor::toggleWindow()
{
    if (hosted == nullptr || ! selectedDescription) return;
    if (window == nullptr)
    {
        juce::WeakReference<ChannelBrowserProcessor> weak (this);
        window = std::make_unique<HostedWindow> (*hosted,
            catalog->thumbnail(selectedDescription->createIdentifierString()), catalog->scannerFile(),
            [weak] (bool ok)
            {
                if (auto* p = weak.get())
                {
                    p->hostMessage = ok ? "Pré-visualização guardada" : "Captura indisponível. Tenta novamente com a janela visível";
                    ++p->imageRevision;
                }
            });
    }
    if (window->isVisible()) window->closeButtonPressed();
    else if (! window->open()) hostMessage = "Este instrumento não disponibiliza uma janela";
}
void ChannelBrowserProcessor::captureWindow()
{
    if (window == nullptr || ! window->isVisible()) toggleWindow();
    if (window != nullptr && window->isVisible())
    {
        hostMessage = "A capturar a janela";
        window->captureAgain();
    }
}
void ChannelBrowserProcessor::getStateInformation (juce::MemoryBlock& data)
{
    juce::XmlElement root ("CHANNEL_BROWSER");
    {
        const juce::ScopedLock guard (audioLock);
        if (selectedDescription)
        {
            if (auto xml = selectedDescription->createXml()) root.addChildElement (xml.release());
            juce::MemoryBlock state;
            if (hosted != nullptr) hosted->getStateInformation (state);
            root.setAttribute ("state",state.toBase64Encoding());
        }
    }
    copyXmlToBinary (root,data);
}
void ChannelBrowserProcessor::setStateInformation (const void* data,int size)
{
    auto xml = getXmlFromBinary (data,size);
    if (xml == nullptr || ! xml->hasTagName ("CHANNEL_BROWSER")) return;
    auto* child = xml->getFirstChildElement();
    juce::PluginDescription desc;
    if (child == nullptr || ! desc.loadFromXml (*child)) return;
    juce::MemoryBlock saved;
    saved.fromBase64Encoding (xml->getStringAttribute ("state"));
    juce::WeakReference<ChannelBrowserProcessor> weak (this);
    juce::MessageManager::callAsync ([weak,desc,saved]
    { if (auto* self = weak.get()) self->loadInstrument (desc,saved); });
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChannelBrowserProcessor(); }

juce::AudioProcessorEditor* ChannelBrowserProcessor::createEditor()
{
    return new ChannelBrowserEditor (*this);
}
