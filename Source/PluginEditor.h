#pragma once
#include "PluginProcessor.h"
#include <map>

class ChannelBrowserEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChannelBrowserEditor (ChannelBrowserProcessor&);
    ~ChannelBrowserEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    class Grid final : public juce::Component
    {
    public:
        explicit Grid (ChannelBrowserEditor& e) : owner (e) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void arrange (int width);
    private:
        int indexAt (juce::Point<int>) const;
        juce::Rectangle<int> boundsFor (int) const;
        ChannelBrowserEditor& owner;
        int columns = 2, cellWidth = 200, hover = -1;
        static constexpr int cellHeight = 200, gap = 10;
    };
    void timerCallback() override;
    void refresh();
    void arrangeGrid();
    void paintCard (juce::Graphics&, const InstrumentEntry&, juce::Rectangle<int>, bool);
    void cardAction (int, juce::Point<int>, juce::Rectangle<int>);
    juce::Image thumbnail (const juce::String&);
    void chooseFolder();
    void editNote (const InstrumentEntry&);
    void showBrowser (bool);

    ChannelBrowserProcessor& p;
    juce::TextEditor search;
    juce::ComboBox manufacturer, sort;
    juce::ToggleButton favourites { "Favoritos" };
    juce::TextButton browser { "Browser" }, window { "Janela" }, capture { "Capturar" };
    juce::TextButton addFolder { "+ Pasta" }, rescan { "Atualizar" }, noteButton { "Editar nota" };
    juce::Viewport viewport;
    Grid grid { *this };
    std::vector<InstrumentEntry> visible;
    std::map<juce::String,juce::Image> images;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String signature;
    int revision = -1, ticks = 0;
    bool browsing = true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelBrowserEditor)
};
