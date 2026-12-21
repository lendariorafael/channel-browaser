#include "PluginEditor.h"
#include <algorithm>

namespace
{
const juce::Colour background { 0xff0b0e14 }, card { 0xff121824 }, border { 0xff1e293b };
const juce::Colour navy { 0xff0f294a }, royal { 0xff1e40af }, accent { 0xff3b82f6 };
const juce::Colour text { 0xffe2e8f0 }, muted { 0xff94a3b8 };

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

void label (juce::Graphics& g, const juce::String& value, juce::Rectangle<int> area,
            float size, juce::Colour colour, bool bold, juce::Justification alignment)
{
    g.setColour (colour);
    g.setFont (font (size, bold));
    g.drawText (value, area, alignment, true);
}
}

ChannelBrowserEditor::ChannelBrowserEditor (ChannelBrowserProcessor& processor)
    : AudioProcessorEditor (processor)
{
    setResizable (true, true);
    setResizeLimits (760, 480, 1600, 1000);
    setSize (960, 600);
}

void ChannelBrowserEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    const int w = getWidth(), h = getHeight();
    g.setGradientFill (juce::ColourGradient (navy, 0, 0, background, float (w) * .65f, 110, false));
    g.fillRect (0, 0, w, 94);
    g.setColour (border);
    g.drawHorizontalLine (93, 0, float (w));

    const juce::Rectangle<float> mark (24, 24, 44, 44);
    g.setGradientFill (juce::ColourGradient (royal, 24, 24, navy, 68, 68, false));
    g.fillRoundedRectangle (mark, 12);
    g.setColour (accent);
    g.drawRoundedRectangle (mark.reduced (.5f), 12, 1);
    // A small abstract level meter, used only as the product mark.
    constexpr float heights[] { 11, 21, 28, 17, 9 };
    for (int i = 0; i < 5; ++i)
        g.fillRoundedRectangle (32.f + i * 6.f, 46.f - heights[i] * .5f, 3, heights[i], 1.5f);

    label (g, "Channel Browser", { 82, 20, w - 110, 32 }, 25, text, true, juce::Justification::centredLeft);
    label (g, "Biblioteca de instrumentos virtuais", { 83, 52, w - 110, 22 }, 13, muted, false,
           juce::Justification::centredLeft);

    const int sideWidth = std::clamp (w / 4, 174, 240);
    const juce::Rectangle<int> side (20, 112, sideWidth, h - 154);
    const juce::Rectangle<int> main (side.getRight() + 14, 112,
                                      w - side.getRight() - 34, h - 154);
    for (auto area : { side, main })
    {
        g.setColour (juce::Colours::black.withAlpha (.25f));
        g.fillRoundedRectangle (area.toFloat().translated (0, 3), 12);
        g.setColour (card);
        g.fillRoundedRectangle (area.toFloat(), 12);
        g.setColour (border);
        g.drawRoundedRectangle (area.toFloat().reduced (.5f), 12, 1);
    }

    label (g, "BIBLIOTECA", side.withX (side.getX()+14).withY (side.getY()+13)
                                  .withHeight (24), 11, muted, true, juce::Justification::centredLeft);
    const juce::Rectangle<float> selected (float (side.getX()+10), 151.f, float (sideWidth-20), 38.f);
    g.setColour (navy);
    g.fillRoundedRectangle (selected, 8);
    g.setColour (accent);
    g.fillRoundedRectangle (selected.getX(), selected.getY()+8, 3, 22, 1.5f);
    label (g, "Instrumentos", { side.getX()+21, 151, sideWidth-30, 38 }, 14, text, true,
           juce::Justification::centredLeft);

    label (g, "Instrumentos", { main.getX()+18, 122, main.getWidth()-36, 28 }, 19, text, true,
           juce::Justification::centredLeft);
    g.setColour (border);
    g.drawHorizontalLine (157, float (main.getX()+18), float (main.getRight()-18));

    const auto centre = main.withTrimmedTop (55).getCentre().toFloat();
    const juce::Rectangle<float> icon (centre.x-24, centre.y-48, 48, 48);
    g.setColour (navy);
    g.fillRoundedRectangle (icon, 12);
    g.setColour (accent.withAlpha (.85f));
    g.drawRoundedRectangle (icon.reduced (.5f), 12, 1);
    // Minimal empty-card symbol. No instrument artwork is shown without a capture.
    g.drawRoundedRectangle (icon.reduced (12), 3, 1.5f);
    g.drawHorizontalLine (juce::roundToInt (centre.y-31), centre.x-7, centre.x+7);

    const int cx = juce::roundToInt (centre.x), cy = juce::roundToInt (centre.y);
    label (g, "Biblioteca ainda vazia", { cx-main.getWidth()/2+10, cy+12, main.getWidth()-20, 27 },
           18, text, true, juce::Justification::centred);
    label (g, "A deteção de instrumentos será adicionada numa próxima etapa.",
           { cx-main.getWidth()/2+12, cy+42, main.getWidth()-24, 24 }, 13, muted, false,
           juce::Justification::centred);

    label (g, "CHANNEL BROWSER  /  BASE VST3", { 22, h-35, w-44, 22 }, 10, muted, true,
           juce::Justification::centredLeft);
}
