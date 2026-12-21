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
    class Theme final : public juce::LookAndFeel_V4
    {
    public:
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    };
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
        int columns = 1, cellWidth = 200, hover = -1;
        static constexpr int cellHeight = 190, gap = 12;
    };
    void timerCallback() override;
    void refresh();
    void arrangeGrid();
    void paintCard (juce::Graphics&, const InstrumentEntry&, juce::Rectangle<int>, bool);
    void cardAction (int, juce::Point<int>, juce::Rectangle<int>);
    void cardMenu (int, juce::Point<int>);
    void openEntry (const InstrumentEntry&);
    void toggleFavourite (const InstrumentEntry&);
    void editNote (const InstrumentEntry&);
    void addMenu();
    void choosePlugin (bool folder);
    juce::Image thumbnail (const juce::String&);

    ChannelBrowserProcessor& p;
    Theme theme;
    juce::TextEditor search;
    juce::ComboBox manufacturer, sort;
    juce::TextButton instruments { "Instrumentos" }, effects { "Efeitos" }, other { "Outros" }, all { "Todos" };
    juce::TextButton favourites { "Favoritos" }, removed { "Removidos" };
    juce::TextButton add { "+ Adicionar" }, rescan { "Atualizar" }, window { "Janela" }, capture { "Capturar" };
    juce::Viewport viewport;
    Grid grid { *this };
    std::vector<InstrumentEntry> visible;
    std::map<juce::String,juce::Image> images;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastStatus, lastMessage;
    int catalogVersion = -1, imageVersion = -1, typeFilter = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelBrowserEditor)
};
