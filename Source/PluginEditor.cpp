#include "PluginEditor.h"
#include <algorithm>

namespace
{
const juce::Colour bg { 0xff0b0e14 }, card { 0xff121824 }, edge { 0xff1e293b };
const juce::Colour navy { 0xff0f294a }, royal { 0xff1e40af }, blue { 0xff3b82f6 };
const juce::Colour ink { 0xffe2e8f0 }, muted { 0xff94a3b8 };
juce::Font font (float size,bool bold=false)
{
    return juce::Font (juce::FontOptions (size,bold ? juce::Font::bold : juce::Font::plain));
}
void text (juce::Graphics& g,const juce::String& value,juce::Rectangle<int> r,
           float size,juce::Colour colour,bool bold=false)
{
    g.setColour (colour); g.setFont (font (size,bold));
    g.drawText (value,r,juce::Justification::centredLeft,true);
}
void emptyIcon (juce::Graphics& g,juce::Rectangle<float> r)
{
    g.setColour (navy); g.fillRoundedRectangle (r,8);
    g.setColour (blue.withAlpha (.85f)); g.drawRoundedRectangle (r.reduced (.5f),8,1);
    g.drawRoundedRectangle (r.reduced (r.getWidth()*.26f),3,1.3f);
}
}

ChannelBrowserEditor::ChannelBrowserEditor (ChannelBrowserProcessor& processor)
    : AudioProcessorEditor (processor), p (processor)
{
    search.setTextToShowWhenEmpty ("Pesquisar instrumentos",muted);
    search.setColour (juce::TextEditor::backgroundColourId,card);
    search.setColour (juce::TextEditor::textColourId,ink);
    search.setColour (juce::TextEditor::outlineColourId,edge);
    search.setColour (juce::TextEditor::focusedOutlineColourId,blue);
    search.onTextChange = [this] { refresh(); };
    manufacturer.setTextWhenNothingSelected ("Fabricantes");
    sort.addItem ("Nome A–Z",1); sort.addItem ("Mais usados",2); sort.setSelectedId (1);
    favourites.onClick = [this] { refresh(); };
    manufacturer.onChange = [this] { refresh(); };
    sort.onChange = [this] { refresh(); };
    browser.onClick = [this] { showBrowser (true); };
    window.onClick = [this] { p.toggleWindow(); };
    capture.onClick = [this] { p.captureWindow(); };
    addFolder.onClick = [this] { chooseFolder(); };
    rescan.onClick = [this] { p.getCatalog().scan (true); };
    noteButton.onClick = [this]
    {
        if (auto selected = p.selected())
            for (const auto& e : p.getCatalog().entries())
                if (e.id() == selected->createIdentifierString()) { editNote(e); break; }
    };
    for (auto* c : { static_cast<juce::Component*>(&search), static_cast<juce::Component*>(&manufacturer),
                     static_cast<juce::Component*>(&sort), static_cast<juce::Component*>(&favourites),
                     static_cast<juce::Component*>(&browser), static_cast<juce::Component*>(&window),
                     static_cast<juce::Component*>(&capture), static_cast<juce::Component*>(&addFolder),
                     static_cast<juce::Component*>(&rescan), static_cast<juce::Component*>(&noteButton),
                     static_cast<juce::Component*>(&viewport) })
        addAndMakeVisible (c);
    for (auto* b : { &browser, &window, &capture, &addFolder, &rescan, &noteButton })
    {
        b->setColour (juce::TextButton::buttonColourId,navy);
        b->setColour (juce::TextButton::textColourOffId,ink);
    }
    for (auto* c : { &manufacturer, &sort })
    {
        c->setColour (juce::ComboBox::backgroundColourId,card);
        c->setColour (juce::ComboBox::textColourId,ink);
        c->setColour (juce::ComboBox::outlineColourId,edge);
    }
    favourites.setColour (juce::ToggleButton::textColourId,ink);
    favourites.setColour (juce::ToggleButton::tickColourId,blue);
    viewport.setViewedComponent (&grid,false);
    viewport.setScrollBarsShown (true,false);
    viewport.setColour (juce::ScrollBar::thumbColourId,edge);
    setResizable (true,true); setResizeLimits (820,520,1600,1000); setSize (1050,650);
    noteButton.setVisible (false); browser.setEnabled (false);
    refresh(); startTimerHz (15);
}
ChannelBrowserEditor::~ChannelBrowserEditor() { stopTimer(); viewport.setViewedComponent (nullptr,false); }

void ChannelBrowserEditor::refresh()
{
    auto all = p.getCatalog().entries();
    const auto oldManufacturer = manufacturer.getText();
    juce::StringArray makers;
    for (const auto& e : all) makers.addIfNotAlreadyThere (e.description.manufacturerName);
    makers.sort (true);
    manufacturer.clear (juce::dontSendNotification);
    manufacturer.addItem ("Todos os fabricantes",1);
    for (int i=0;i<makers.size();++i) manufacturer.addItem (makers[i],i+2);
    const int restored = makers.indexOf (oldManufacturer);
    manufacturer.setSelectedId (restored >= 0 ? restored+2 : 1,juce::dontSendNotification);
    const auto maker = manufacturer.getSelectedId() > 1 ? manufacturer.getText() : juce::String();
    const auto query = search.getText().trim();
    visible.clear();
    for (const auto& e : all)
        if ((! favourites.getToggleState() || e.favourite)
            && (maker.isEmpty() || e.description.manufacturerName == maker)
            && (query.isEmpty() || e.description.name.containsIgnoreCase(query)
                || e.description.manufacturerName.containsIgnoreCase(query)
                || e.note.containsIgnoreCase(query)))
            visible.push_back (e);
    std::stable_sort (visible.begin(),visible.end(),[this] (const auto& a,const auto& b)
    {
        if (sort.getSelectedId() == 2 && a.uses != b.uses) return a.uses > b.uses;
        return a.description.name.compareIgnoreCase (b.description.name) < 0;
    });
    arrangeGrid(); repaint();
}
void ChannelBrowserEditor::timerCallback()
{
    if (++ticks % 15 == 0)
    {
        juce::String next = p.getCatalog().status();
        for (const auto& e : p.getCatalog().entries())
            next << e.id() << e.note << int(e.favourite) << e.uses << int(e.available);
        if (next != signature) { signature = next; refresh(); }
    }
    if (revision != p.revision())
    {
        revision = p.revision(); images.clear(); grid.repaint(); repaint();
    }
    const bool selected = p.selected().has_value();
    window.setEnabled (selected); capture.setEnabled (selected); noteButton.setEnabled (selected);
    repaint (0,getHeight()-34,getWidth(),34);
}
void ChannelBrowserEditor::arrangeGrid()
{
    grid.arrange (std::max (200,viewport.getWidth()-15));
}
void ChannelBrowserEditor::Grid::arrange (int width)
{
    columns = std::clamp ((width+gap)/210,1,6);
    cellWidth = (width-gap*(columns-1))/columns;
    const int rows = (int(owner.visible.size())+columns-1)/columns;
    setSize (width,std::max (1,rows*(cellHeight+gap)));
    repaint();
}
juce::Rectangle<int> ChannelBrowserEditor::Grid::boundsFor (int i) const
{
    return { (i%columns)*(cellWidth+gap),(i/columns)*(cellHeight+gap),cellWidth,cellHeight };
}
int ChannelBrowserEditor::Grid::indexAt (juce::Point<int> point) const
{
    for (int i=0;i<int(owner.visible.size());++i) if (boundsFor(i).contains(point)) return i;
    return -1;
}
void ChannelBrowserEditor::Grid::paint (juce::Graphics& g)
{
    for (int i=0;i<int(owner.visible.size());++i)
    {
        auto r = boundsFor(i);
        if (g.clipRegionIntersects (r)) owner.paintCard (g,owner.visible[size_t(i)],r,i==hover);
    }
}
void ChannelBrowserEditor::Grid::mouseMove (const juce::MouseEvent& e)
{
    const int next=indexAt(e.getPosition());
    if (next!=hover) { hover=next; repaint(); }
    setMouseCursor (next>=0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void ChannelBrowserEditor::Grid::mouseExit (const juce::MouseEvent&) { hover=-1; repaint(); }
void ChannelBrowserEditor::Grid::mouseUp (const juce::MouseEvent& e)
{
    const int i=indexAt(e.getPosition());
    if (i>=0) owner.cardAction (i,e.getPosition(),boundsFor(i));
}
juce::Image ChannelBrowserEditor::thumbnail (const juce::String& id)
{
    if (auto it=images.find(id); it!=images.end()) return it->second;
    if (images.size()>96) images.clear();
    const auto file=p.getCatalog().thumbnail(id);
    auto image=file.existsAsFile() ? juce::ImageFileFormat::loadFrom(file) : juce::Image();
    images[id]=image; return image;
}
void ChannelBrowserEditor::paintCard (juce::Graphics& g,const InstrumentEntry& e,
                                       juce::Rectangle<int> r,bool hover)
{
    g.setColour (card); g.fillRoundedRectangle (r.toFloat(),11);
    g.setColour (hover ? blue : edge); g.drawRoundedRectangle (r.toFloat().reduced(.5f),11,1);
    auto art=r.reduced(8).removeFromTop(103);
    g.setColour (navy); g.fillRoundedRectangle (art.toFloat(),7);
    auto image=thumbnail(e.id());
    if (image.isValid())
    {
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path clip; clip.addRoundedRectangle(art.toFloat(),7); g.reduceClipRegion(clip);
        g.drawImageWithin (image,art.getX(),art.getY(),art.getWidth(),art.getHeight(),
                           juce::RectanglePlacement::fillDestination);
    }
    else
    {
        const auto c=art.getCentre().toFloat();
        emptyIcon (g,{c.x-16,c.y-30,32,32});
        g.setColour (muted); g.setFont(font(10));
        g.drawText ("Sem pré-visualização",art.getX(),int(c.y)+5,art.getWidth(),17,
                    juce::Justification::centred);
        g.drawText ("Clique para abrir e capturar",art.getX(),int(c.y)+22,art.getWidth(),16,
                    juce::Justification::centred);
    }
    const auto star=juce::Rectangle<int> (r.getRight()-35,r.getY()+13,23,23);
    g.setColour (bg.withAlpha(.85f)); g.fillRoundedRectangle(star.toFloat(),5);
    g.setColour (e.favourite ? blue : muted); g.setFont(font(18,true));
    g.drawText (e.favourite ? "★" : "☆",star,juce::Justification::centred);
    text (g,e.description.name,{r.getX()+10,r.getY()+114,r.getWidth()-20,24},15,ink,true);
    text (g,e.description.manufacturerName+"  ·  "+(e.available ? (e.description.isInstrument ? "Instrumento" : "Efeito") : "Em falta"),
          {r.getX()+10,r.getY()+138,r.getWidth()-20,18},11,muted);
    text (g,e.note.isNotEmpty() ? e.note : e.description.category,
          {r.getX()+10,r.getY()+161,r.getWidth()-42,25},11,muted);
    text (g,"✎",{r.getRight()-29,r.getY()+161,23,25},15,blue);
}
void ChannelBrowserEditor::cardAction (int index,juce::Point<int> pt,juce::Rectangle<int> r)
{
    if (index<0 || index>=int(visible.size())) return;
    const auto entry=visible[size_t(index)];
    if (pt.x>=r.getRight()-40 && pt.y<r.getY()+43)
    {
        p.getCatalog().update (entry.id(),[&] (InstrumentEntry& e) { e.favourite=!e.favourite; });
        refresh(); return;
    }
    if (pt.x>=r.getRight()-36 && pt.y>=r.getY()+155) { editNote(entry); return; }
    if (! entry.available || ! juce::File (entry.sourcePath).exists())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Plugin em falta",
            entry.description.name + " já não está no local guardado. Reinstala o plugin e carrega em Atualizar.");
        p.getCatalog().scan();
        return;
    }
    p.loadInstrument (entry.description); showBrowser (false);
}
void ChannelBrowserEditor::editNote (const InstrumentEntry& entry)
{
    auto dialog=std::make_unique<juce::AlertWindow> ("Nota do instrumento",
        entry.description.name,juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor ("note",entry.note,"Descrição curta");
    dialog->addButton ("Guardar",1); dialog->addButton ("Cancelar",0);
    auto* raw=dialog.release();
    juce::Component::SafePointer<ChannelBrowserEditor> safe (this);
    raw->enterModalState (true,juce::ModalCallbackFunction::create ([safe,raw,id=entry.id()] (int result)
    {
        if (safe != nullptr && result==1)
        {
            auto note=raw->getTextEditorContents("note").trim().substring(0,160);
            safe->p.getCatalog().update (id,[&] (InstrumentEntry& e) { e.note=note; });
            safe->refresh();
        }
    }),true);
}
void ChannelBrowserEditor::chooseFolder()
{
    chooser=std::make_unique<juce::FileChooser> ("Adicionar pasta de instrumentos");
    juce::Component::SafePointer<ChannelBrowserEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe] (const juce::FileChooser& c)
        {
            if (safe != nullptr && c.getResult().isDirectory()) safe->p.getCatalog().addFolder(c.getResult());
        });
}
void ChannelBrowserEditor::showBrowser (bool show)
{
    browsing=show;
    for (auto* c : { static_cast<juce::Component*>(&search), static_cast<juce::Component*>(&manufacturer),
                     static_cast<juce::Component*>(&sort), static_cast<juce::Component*>(&favourites),
                     static_cast<juce::Component*>(&addFolder), static_cast<juce::Component*>(&rescan),
                     static_cast<juce::Component*>(&viewport) }) c->setVisible(show);
    noteButton.setVisible (!show);
    browser.setEnabled (! show);
    resized(); repaint();
}
void ChannelBrowserEditor::resized()
{
    const int w=getWidth(), h=getHeight();
    browser.setBounds (w-315,16,105,34); window.setBounds (w-204,16,90,34); capture.setBounds (w-108,16,96,34);
    search.setBounds (16,80,std::max(140,w/3),32);
    int x=24+search.getWidth();
    manufacturer.setBounds (x,80,145,32); x+=153;
    sort.setBounds (x,80,100,32); x+=108;
    favourites.setBounds (x,80,92,32);
    addFolder.setBounds (w-184,80,80,32); rescan.setBounds (w-98,80,82,32);
    viewport.setBounds (16,124,w-32,h-164);
    noteButton.setBounds (24,h-82,100,34); arrangeGrid();
}
void ChannelBrowserEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setGradientFill (juce::ColourGradient (navy,0,0,bg,float(getWidth())*.7f,80,false));
    g.fillRect (0,0,getWidth(),66);
    g.setColour (edge); g.drawHorizontalLine (65,0,float(getWidth()));
    const juce::Rectangle<float> mark (16,15,36,36);
    g.setGradientFill (juce::ColourGradient (royal,16,15,navy,52,51,false));
    g.fillRoundedRectangle (mark,9); g.setColour (blue); g.drawRoundedRectangle (mark,9,1);
    for (int i=0;i<5;++i)
    {
        constexpr float heights[] { 8,15,21,13,7 };
        g.fillRoundedRectangle (22.f+i*5,33.f-heights[i]*.5f,2.5f,heights[i],1);
    }
    text(g,"Channel Browser",{62,8,240,30},22,ink,true);
    text(g,"Instrumentos virtuais",{63,37,240,20},12,muted);
    if (browsing)
    {
        g.setColour (card); g.fillRoundedRectangle (16,124,getWidth()-32,getHeight()-164,10);
        g.setColour (edge); g.drawRoundedRectangle (juce::Rectangle<float>(16,124,getWidth()-32,getHeight()-164),10,1);
        if (visible.empty())
        {
            const auto c=juce::Rectangle<int>(16,124,getWidth()-32,getHeight()-164).getCentre();
            emptyIcon(g,{float(c.x-22),float(c.y-52),44,44});
            text(g,p.getCatalog().scanning() ? "A detetar instrumentos" : "Nenhum instrumento nesta vista",
                 {c.x-170,c.y+3,340,26},17,ink,true);
            text(g,"Carrega em Atualizar ou adiciona a pasta dos VST3.",
                 {c.x-170,c.y+32,350,22},12,muted);
        }
    }
    else
    {
        auto selected=p.selected();
        juce::Rectangle<int> panel (16,80,getWidth()-32,getHeight()-120);
        g.setColour(card); g.fillRoundedRectangle(panel.toFloat(),12);
        if (selected)
        {
            auto area=panel.reduced(18);
            text(g,selected->name,area.removeFromTop(40),25,ink,true);
            text(g,selected->manufacturerName+"  ·  "+selected->category,area.removeFromTop(24),13,muted);
            auto image=thumbnail(selected->createIdentifierString());
            auto preview=area.reduced(0,14); preview.removeFromBottom(40);
            if (image.isValid()) g.drawImageWithin(image,preview.getX(),preview.getY(),preview.getWidth(),
                                                    preview.getHeight(),juce::RectanglePlacement::centred);
            else
            {
                const auto c=preview.getCentre();
                emptyIcon(g,{float(c.x-22),float(c.y-40),44,44});
                text(g,"Sem pré-visualização",{c.x-78,c.y+10,190,24},13,muted);
            }
        }
        else text(g,"Seleciona um instrumento no Browser",panel.reduced(20),18,muted);
    }
    text(g,p.getCatalog().status()+"  ·  "+p.message(),{16,getHeight()-33,getWidth()-32,26},12,muted);
}
