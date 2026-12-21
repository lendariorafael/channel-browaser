#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
const juce::Colour bg (0xff0b1018), panel (0xff111a26), card (0xff162231), border (0xff26374a);
const juce::Colour accent (0xff5ca8ff), active (0xff204776), ink (0xffe7eff9), muted (0xffa1b2c7);
const juce::Colour warning (0xffffb86b);
juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
void label (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
            float size, juce::Colour colour, bool bold = false)
{
    g.setColour (colour); g.setFont (font (size, bold));
    g.drawText (text, r, juce::Justification::centredLeft, true);
}
int kind (const InstrumentEntry& entry)
{
    if (entry.description.isInstrument) return 0;
    if (entry.description.category.containsIgnoreCase ("midi")) return 2;
    return 1;
}
void star (juce::Graphics& g, juce::Rectangle<float> r, bool filled)
{
    juce::Path path;
    auto c = r.getCentre();
    for (int i = 0; i < 10; ++i)
    {
        const float angle = -juce::MathConstants<float>::halfPi + float(i) * juce::MathConstants<float>::pi / 5.0f;
        const float radius = r.getWidth() * (i % 2 == 0 ? .48f : .22f);
        const float x = c.x + std::cos(angle)*radius, y = c.y + std::sin(angle)*radius;
        if (i == 0) path.startNewSubPath (x,y); else path.lineTo (x,y);
    }
    path.closeSubPath();
    g.setColour (filled ? accent : muted);
    if (filled) g.fillPath (path); else g.strokePath (path,juce::PathStrokeType (1.5f));
}
}

void ChannelBrowserEditor::Theme::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                                         const juce::Colour&, bool over, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (.5f);
    auto colour = button.getToggleState() ? active : panel;
    if (over || down) colour = colour.brighter (down ? .18f : .09f);
    g.setColour (colour); g.fillRoundedRectangle (r, 7);
    g.setColour (button.getToggleState() ? accent : border); g.drawRoundedRectangle (r, 7, 1);
}
void ChannelBrowserEditor::Theme::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont (font (13, button.getToggleState()));
    g.setColour (button.isEnabled() ? ink : muted.withAlpha (.45f));
    g.drawFittedText (button.getButtonText(),button.getLocalBounds().reduced(5,2),
                      juce::Justification::centred,1);
}
ChannelBrowserEditor::ChannelBrowserEditor (ChannelBrowserProcessor& processor)
    : AudioProcessorEditor (processor), p (processor)
{
    setLookAndFeel (&theme);
    search.setTextToShowWhenEmpty ("Pesquisar plugins", muted);
    search.setColour (juce::TextEditor::backgroundColourId, panel);
    search.setColour (juce::TextEditor::textColourId, ink);
    search.setColour (juce::TextEditor::outlineColourId, border);
    search.setColour (juce::TextEditor::focusedOutlineColourId, accent);
    search.onTextChange = [this] { viewport.setViewPosition (0,0); refresh(); };
    for (auto* box : { &manufacturer, &sort })
    {
        box->setColour (juce::ComboBox::backgroundColourId, panel);
        box->setColour (juce::ComboBox::textColourId, ink);
        box->setColour (juce::ComboBox::outlineColourId, border);
        box->setColour (juce::ComboBox::arrowColourId, muted);
    }
    sort.addItem ("Nome A–Z",1); sort.addItem ("Mais usados",2); sort.setSelectedId (1);
    manufacturer.onChange = [this] { viewport.setViewPosition (0,0); refresh(); };
    sort.onChange = [this] { refresh(); };
    int index = 0;
    for (auto* button : { &instruments, &effects, &other, &all })
    {
        const int selected = index++;
        button->setClickingTogglesState (true);
        button->onClick = [this,selected]
        {
            typeFilter = selected;
            int i = 0;
            for (auto* b : { &instruments, &effects, &other, &all })
                b->setToggleState (i++ == selected, juce::dontSendNotification);
            viewport.setViewPosition (0,0); refresh();
        };
    }
    instruments.setToggleState (true,juce::dontSendNotification);
    for (auto* b : { &favourites, &removed })
    {
        b->setClickingTogglesState (true);
        b->onClick = [this] { viewport.setViewPosition (0,0); refresh(); };
    }
    add.onClick = [this] { addMenu(); };
    rescan.onClick = [this] { p.getCatalog().scan(); };
    window.onClick = [this] { p.toggleWindow(); };
    capture.onClick = [this] { p.captureWindow(); };
    for (auto* c : { static_cast<juce::Component*>(&search), static_cast<juce::Component*>(&manufacturer),
                     static_cast<juce::Component*>(&sort), static_cast<juce::Component*>(&instruments),
                     static_cast<juce::Component*>(&effects), static_cast<juce::Component*>(&other),
                     static_cast<juce::Component*>(&all), static_cast<juce::Component*>(&favourites),
                     static_cast<juce::Component*>(&removed), static_cast<juce::Component*>(&add),
                     static_cast<juce::Component*>(&rescan), static_cast<juce::Component*>(&window),
                     static_cast<juce::Component*>(&capture), static_cast<juce::Component*>(&viewport) })
        addAndMakeVisible (c);
    viewport.setOpaque (false);
    viewport.setViewedComponent (&grid,false);
    viewport.setScrollBarsShown (true,false);
    viewport.setColour (juce::ScrollBar::thumbColourId,border);
    setResizable (true,true); setResizeLimits (820,520,1600,1000); setSize (1050,680);
    refresh(); startTimerHz (5);
}
ChannelBrowserEditor::~ChannelBrowserEditor()
{
    stopTimer(); viewport.setViewedComponent (nullptr,false); setLookAndFeel (nullptr);
}
void ChannelBrowserEditor::refresh()
{
    auto entries = p.getCatalog().entries();
    const auto oldMaker = manufacturer.getText();
    juce::StringArray makers;
    for (const auto& e : entries)
        if (e.description.manufacturerName.isNotEmpty()) makers.addIfNotAlreadyThere (e.description.manufacturerName);
    makers.sort (true);
    manufacturer.clear (juce::dontSendNotification);
    manufacturer.addItem ("Todos os fabricantes",1);
    for (int i = 0; i < makers.size(); ++i) manufacturer.addItem (makers[i],i+2);
    const int oldIndex = makers.indexOf (oldMaker);
    manufacturer.setSelectedId (oldIndex >= 0 ? oldIndex+2 : 1,juce::dontSendNotification);
    const auto maker = manufacturer.getSelectedId() > 1 ? manufacturer.getText() : juce::String();
    const auto query = search.getText().trim();
    visible.clear();
    for (const auto& e : entries)
    {
        if (e.hidden != removed.getToggleState()) continue;
        if (typeFilter != 3 && kind(e) != typeFilter) continue;
        if (favourites.getToggleState() && ! e.favourite) continue;
        if (maker.isNotEmpty() && e.description.manufacturerName != maker) continue;
        if (query.isNotEmpty() && ! e.description.name.containsIgnoreCase (query)
            && ! e.description.manufacturerName.containsIgnoreCase (query) && ! e.note.containsIgnoreCase (query)) continue;
        visible.push_back (e);
    }
    const bool mostUsed = sort.getSelectedId() == 2;
    std::sort (visible.begin(),visible.end(),[mostUsed] (const InstrumentEntry& a,const InstrumentEntry& b)
    {
        if (mostUsed && a.uses != b.uses) return a.uses > b.uses;
        return a.description.name.compareIgnoreCase (b.description.name) < 0;
    });
    arrangeGrid(); grid.repaint(); repaint();
}
void ChannelBrowserEditor::timerCallback()
{
    const int version = p.getCatalog().version();
    if (catalogVersion != version) { catalogVersion = version; refresh(); }
    if (imageVersion != p.revision()) { imageVersion = p.revision(); images.clear(); grid.repaint(); }
    const bool selected = p.selected().has_value();
    window.setEnabled (selected); capture.setEnabled (selected);
    const auto status = p.getCatalog().status();
    const auto message = p.message();
    if (status != lastStatus || message != lastMessage)
    {
        lastStatus = status; lastMessage = message;
        repaint (0,getHeight()-38,getWidth(),38);
        if (visible.empty()) grid.repaint();
    }
    rescan.setEnabled (! p.getCatalog().scanning());
}
void ChannelBrowserEditor::arrangeGrid() { grid.arrange (std::max (200,viewport.getWidth()-16)); }
void ChannelBrowserEditor::Grid::arrange (int width)
{
    columns = std::clamp ((width+gap)/225,1,6);
    cellWidth = (width-gap*(columns-1))/columns;
    const int rows = (int(owner.visible.size())+columns-1)/columns;
    setSize (width,std::max (1,rows*(cellHeight+gap)));
}
juce::Rectangle<int> ChannelBrowserEditor::Grid::boundsFor (int i) const
{
    return { (i%columns)*(cellWidth+gap),(i/columns)*(cellHeight+gap),cellWidth,cellHeight };
}
int ChannelBrowserEditor::Grid::indexAt (juce::Point<int> pt) const
{
    for (int i = 0; i < int(owner.visible.size()); ++i) if (boundsFor(i).contains(pt)) return i;
    return -1;
}
void ChannelBrowserEditor::Grid::paint (juce::Graphics& g)
{
    for (int i = 0; i < int(owner.visible.size()); ++i)
    {
        auto r = boundsFor(i);
        if (g.clipRegionIntersects(r)) owner.paintCard (g,owner.visible[size_t(i)],r,i == hover);
    }
}
void ChannelBrowserEditor::Grid::mouseMove (const juce::MouseEvent& e)
{
    const int next = indexAt(e.getPosition());
    if (next != hover) { hover = next; repaint(); }
    setMouseCursor (next >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void ChannelBrowserEditor::Grid::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }
void ChannelBrowserEditor::Grid::mouseUp (const juce::MouseEvent& e)
{
    const int i = indexAt(e.getPosition());
    if (i < 0) return;
    if (e.mods.isPopupMenu()) owner.cardMenu (i,e.getScreenPosition());
    else owner.cardAction (i,e.getPosition(),boundsFor(i));
}
juce::Image ChannelBrowserEditor::thumbnail (const juce::String& id)
{
    if (auto it = images.find(id); it != images.end()) return it->second;
    const auto file = p.getCatalog().thumbnail(id);
    auto image = file.existsAsFile() ? juce::ImageFileFormat::loadFrom(file) : juce::Image();
    if (images.size() >= 256) images.clear();
    images[id] = image;
    return image;
}
void ChannelBrowserEditor::paintCard (juce::Graphics& g,const InstrumentEntry& e,
                                      juce::Rectangle<int> r,bool hover)
{
    g.setColour (card); g.fillRoundedRectangle (r.toFloat(),11);
    g.setColour (hover ? accent : border); g.drawRoundedRectangle (r.toFloat().reduced(.5f),11,1);
    auto art = r.reduced(9).removeFromTop(94);
    g.setColour (bg); g.fillRoundedRectangle (art.toFloat(),7);
    auto image = thumbnail (e.id());
    if (image.isValid())
        g.drawImageWithin (image,art.getX(),art.getY(),art.getWidth(),art.getHeight(),juce::RectanglePlacement::centred);
    else
    {
        auto c = art.getCentre();
        g.setColour (active);
        for (int i=0;i<7;++i)
        {
            const float heights[] = { 9,18,29,39,25,16,8 };
            g.fillRoundedRectangle (float(c.x-24+i*7),float(c.y)-heights[i]/2,3,heights[i],1.5f);
        }
    }
    const auto fav = juce::Rectangle<int>(r.getRight()-37,r.getY()+13,25,25);
    g.setColour (bg.withAlpha(.92f)); g.fillRoundedRectangle (fav.toFloat(),6);
    star (g,fav.toFloat().reduced(3),e.favourite);
    label (g,e.description.name,{r.getX()+11,r.getY()+108,r.getWidth()-22,23},15,ink,true);
    const juce::String type = kind(e) == 0 ? "Instrumento" : kind(e) == 1 ? "Efeito" : "Outro";
    label (g,type + " · " + e.description.manufacturerName,
           {r.getX()+11,r.getY()+132,r.getWidth()-22,19},11,muted);
    label (g,!e.available ? "Em falta" : e.hidden ? "Removido do navegador" : e.note,
           {r.getX()+11,r.getY()+155,r.getWidth()-45,20},11,!e.available ? warning : muted);
    const auto menu = juce::Rectangle<int>(r.getRight()-35,r.getY()+151,26,27);
    g.setColour (border); g.fillRoundedRectangle (menu.toFloat(),5);
    g.setColour (ink); g.setFont (font(17,true));
    g.drawText ("···",menu,juce::Justification::centred);
}

void ChannelBrowserEditor::toggleFavourite (const InstrumentEntry& entry)
{
    p.getCatalog().update (entry.id(), [] (InstrumentEntry& e) { e.favourite = !e.favourite; });
    refresh();
}
void ChannelBrowserEditor::openEntry (const InstrumentEntry& entry)
{
    if (!entry.available || !juce::File (entry.sourcePath).exists())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Plugin em falta",
            entry.description.name + " já não está no local guardado. Reinstala o plugin ou adiciona a pasta correta.");
        p.getCatalog().scan();
        return;
    }
    p.loadInstrument (entry.description);
}
void ChannelBrowserEditor::cardAction (int index,juce::Point<int> point,juce::Rectangle<int> r)
{
    if (index < 0 || index >= int(visible.size())) return;
    const auto entry = visible[size_t(index)];
    if (point.x >= r.getRight()-42 && point.y < r.getY()+44) { toggleFavourite (entry); return; }
    if (point.x >= r.getRight()-42 && point.y >= r.getY()+146)
    {
        cardMenu (index,grid.localPointToGlobal (point)); return;
    }
    if (entry.hidden) { cardMenu (index,grid.localPointToGlobal (point)); return; }
    openEntry (entry);
}
void ChannelBrowserEditor::cardMenu (int index,juce::Point<int> screen)
{
    if (index < 0 || index >= int(visible.size())) return;
    const auto entry = visible[size_t(index)];
    juce::PopupMenu menu;
    menu.addItem (1,"Abrir plugin",entry.available && !entry.hidden);
    menu.addItem (2,entry.favourite ? "Remover dos favoritos" : "Adicionar aos favoritos");
    menu.addItem (3,"Editar nota");
    menu.addSeparator();
    menu.addItem (4,entry.hidden ? "Restaurar no navegador" : "Remover do navegador");
    juce::Component::SafePointer<ChannelBrowserEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({screen.x,screen.y,1,1}),
        [safe,entry] (int result)
        {
            if (safe == nullptr) return;
            if (result == 1) safe->openEntry (entry);
            else if (result == 2) safe->toggleFavourite (entry);
            else if (result == 3) safe->editNote (entry);
            else if (result == 4)
            {
                safe->p.getCatalog().update (entry.id(), [] (InstrumentEntry& e) { e.hidden = !e.hidden; });
                safe->refresh();
            }
        });
}
void ChannelBrowserEditor::editNote (const InstrumentEntry& entry)
{
    auto dialog = std::make_unique<juce::AlertWindow> ("Nota do plugin", entry.description.name,
                                                        juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor ("note",entry.note,"Descrição curta");
    dialog->addButton ("Guardar",1); dialog->addButton ("Cancelar",0);
    auto* raw = dialog.release();
    juce::Component::SafePointer<ChannelBrowserEditor> safe (this);
    raw->enterModalState (true,juce::ModalCallbackFunction::create ([safe,raw,id=entry.id()] (int result)
    {
        if (safe != nullptr && result == 1)
        {
            auto note = raw->getTextEditorContents ("note").trim().substring (0,160);
            safe->p.getCatalog().update (id,[&] (InstrumentEntry& e) { e.note = note; });
            safe->refresh();
        }
    }),true);
}
void ChannelBrowserEditor::addMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1,"Adicionar plugin VST3");
    menu.addItem (2,"Adicionar pasta de plugins");
    juce::Component::SafePointer<ChannelBrowserEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&add), [safe] (int result)
    {
        if (safe != nullptr && (result == 1 || result == 2)) safe->choosePlugin (result == 2);
    });
}
void ChannelBrowserEditor::choosePlugin (bool folder)
{
    chooser = std::make_unique<juce::FileChooser> (folder ? "Selecionar pasta ou pacote VST3" : "Selecionar plugin VST3",
                                                   juce::File(),folder ? "*" : "*.vst3");
    juce::Component::SafePointer<ChannelBrowserEditor> safe (this);
    const int flags = juce::FileBrowserComponent::openMode |
        (folder ? juce::FileBrowserComponent::canSelectDirectories : juce::FileBrowserComponent::canSelectFiles);
    chooser->launchAsync (flags,[safe,folder] (const juce::FileChooser& c)
    {
        if (safe == nullptr || c.getResult() == juce::File()) return;
        if (folder) safe->p.getCatalog().addFolder (c.getResult());
        else safe->p.getCatalog().addPlugin (c.getResult());
    });
}
void ChannelBrowserEditor::resized()
{
    const int w = getWidth(), h = getHeight();
    window.setBounds (w-211,16,94,34); capture.setBounds (w-109,16,93,34);
    int x = 16;
    for (auto* b : { &instruments, &effects, &other, &all })
    {
        const int width = b == &instruments ? 125 : 90;
        b->setBounds (x,72,width,34); x += width+8;
    }
    favourites.setBounds (w-235,72,105,34); removed.setBounds (w-122,72,106,34);
    const int searchWidth = std::max (140, (w-490)/2);
    search.setBounds (16,116,searchWidth,32);
    manufacturer.setBounds (24+searchWidth,116,135,32);
    sort.setBounds (167+searchWidth,116,108,32);
    add.setBounds (w-202,116,104,32); rescan.setBounds (w-90,116,74,32);
    viewport.setBounds (16,162,w-32,h-204); arrangeGrid();
}
void ChannelBrowserEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setGradientFill (juce::ColourGradient (active,0,0,bg,float(getWidth())*.75f,65,false));
    g.fillRect (0,0,getWidth(),62);
    g.setColour (border); g.drawHorizontalLine (61,0,float(getWidth()));
    g.setColour (active); g.fillRoundedRectangle (16,13,37,37,9);
    g.setColour (accent);
    constexpr float heights[] { 9,17,25,15,8 };
    for (int i=0;i<5;++i) g.fillRoundedRectangle (23.f+i*5.4f,31.5f-heights[i]/2,3,heights[i],1.5f);
    label (g,"Channel Browser",{63,8,250,27},21,ink,true);
    label (g,"Biblioteca de plugins VST3",{64,35,270,18},12,muted);
    g.setColour (panel); g.fillRoundedRectangle (16,162,getWidth()-32,getHeight()-204,11);
    g.setColour (border); g.drawRoundedRectangle (juce::Rectangle<float>(16,162,getWidth()-32,getHeight()-204),11,1);
    if (visible.empty())
    {
        const auto centre = juce::Rectangle<int>(16,162,getWidth()-32,getHeight()-204).getCentre();
        const auto title = p.getCatalog().scanning() ? "A procurar plugins" : "Nenhum plugin nesta vista";
        label (g,title,{centre.x-130,centre.y-22,270,25},17,ink,true);
        label (g,"Altera os filtros ou adiciona um plugin.",{centre.x-130,centre.y+8,300,22},12,muted);
    }
    g.setColour (border); g.drawHorizontalLine (getHeight()-36,16,float(getWidth()-16));
    label (g,p.getCatalog().status() + "  ·  " + p.message(),
           {16,getHeight()-32,getWidth()-32,25},12,muted);
}
