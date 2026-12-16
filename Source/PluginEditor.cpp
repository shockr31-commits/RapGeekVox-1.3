#include "PluginEditor.h"
#include "BinaryData.h"

RGVEditor::RGVEditor (RGVProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    buildBackground();
    faceImage = juce::ImageFileFormat::loadFrom (BinaryData::chigiri_face_jpg, (size_t) BinaryData::chigiri_face_jpgSize);

    for (int c = 0; c < RGV::NumCh; ++c)
    {
        tabs[c].setButtonText (RGV::chTitle (c));
        tabs[c].setClickingTogglesState (true);
        tabs[c].setRadioGroupId (1);
        tabs[c].onClick = [this, c] { selectChannel (c); };
        addAndMakeVisible (tabs[c]);

        auto s = std::make_unique<Strip>();
        s->name.setButtonText (c == 0 ? "MAIN" : c == 1 ? "BACK" : "AD-LIB");
        s->name.onClick = [this, c] { tabs[c].setToggleState (true, juce::sendNotificationSync); };
        s->fader.setSliderStyle (juce::Slider::LinearVertical);
        s->fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->fader.setPopupDisplayEnabled (true, true, nullptr);
        s->fader.setDoubleClickReturnValue (true, 0.0);
        s->pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->pan.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        s->pan.setPopupDisplayEnabled (true, true, nullptr);
        s->pan.setDoubleClickReturnValue (true, 0.0);
        s->mute.setComponentID ("ms"); s->solo.setComponentID ("ms");
        s->meter = std::make_unique<MeterBar> (proc.meter[c]);
        s->fA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, RGV::ctl (c, "vol"), s->fader);
        s->pA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, RGV::ctl (c, "pan"), s->pan);
        s->mA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, RGV::ctl (c, "mute"), s->mute);
        s->sA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, RGV::ctl (c, "solo"), s->solo);
        for (juce::Component* comp : { (juce::Component*) &s->name, (juce::Component*) &s->fader, (juce::Component*) &s->pan,
                                       (juce::Component*) &s->mute, (juce::Component*) &s->solo, (juce::Component*) s->meter.get() })
            addAndMakeVisible (comp);
        strips[c] = std::move (s);
    }
    masterMeter = std::make_unique<MeterBar> (proc.meter[3]);
    addAndMakeVisible (*masterMeter);

    // barra de presets
    for (auto* b : { &savedBtn, &prevBtn, &nextBtn, &randomBtn, &saveBtn }) addAndMakeVisible (*b);
    randomBtn.setTooltip ("Sorteia uma variacao ao redor do preset escolhido (modulos travados nao mudam)");
    saveBtn.setTooltip ("Salva o som atual como preset seu");
    savedBtn.setTooltip ("Seus presets salvos");
    prevBtn.setTooltip ("Variacao anterior"); nextBtn.setTooltip ("Proxima variacao");
    randomBtn.onClick = [this] { doRandom(); };
    prevBtn.onClick   = [this] { stepHistory (-1); };
    nextBtn.onClick   = [this] { stepHistory (+1); };
    saveBtn.onClick   = [this] { showSaveDialog(); };
    savedBtn.onClick  = [this] { showSavedMenu(); };
    countLbl.setJustificationType (juce::Justification::centred);
    countLbl.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
    countLbl.setColour (juce::Label::textColourId, RGVCol::muted);
    addAndMakeVisible (countLbl);

    // analise
    for (auto* b : { &analyzeBtn, &applyBtn, &undoBtn }) addAndMakeVisible (*b);
    analyzeBtn.onClick = [this] { analyzeClicked(); };
    applyBtn.onClick   = [this] { applySuggestion(); };
    undoBtn.onClick    = [this] { undoSuggestion(); };
    applyBtn.setEnabled (false); undoBtn.setEnabled (false);
    applyBtn.setTooltip ("Aplica os valores sugeridos nos modulos (voce pode desfazer)");

    setResizeLimits (960, 570, 2000, 1188);
    getConstrainer()->setFixedAspectRatio (1280.0 / 760.0);
    setResizable (true, true);
    setSize (1280, 760);

    tabs[0].setToggleState (true, juce::dontSendNotification);
    selectChannel (0);
    startTimerHz (20);
}

RGVEditor::~RGVEditor()
{
    stopTimer();
    for (auto& a : proc.analyzer) a.stop();
    setLookAndFeel (nullptr);
}

void RGVEditor::buildBackground()
{
    auto src = juce::ImageFileFormat::loadFrom (BinaryData::manga_bg_jpg, (size_t) BinaryData::manga_bg_jpgSize);
    if (! src.isValid()) return;
    const int w = src.getWidth(), h = src.getHeight();
    bgImage = juce::Image (juce::Image::ARGB, w, h, false);
    { juce::Graphics g (bgImage); g.drawImageAt (src, 0, 0); }
    juce::Image::BitmapData bd (bgImage, juce::Image::BitmapData::readWrite);
    const juce::Colour c0 (0xffff3d8b), c1 (0xff7a4dff);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto px = bd.getPixelColour (x, y);
            const float lum = (px.getFloatRed() + px.getFloatGreen() + px.getFloatBlue()) / 3.f;
            const float inv = (1.f - lum) * 0.6f;                         // inverte: fundo escuro, tracos claros
            const auto tint = c0.interpolatedWith (c1, ((float) x / (float) w + (float) y / (float) h) * 0.5f);
            bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (tint.getFloatRed() * inv, tint.getFloatGreen() * inv, tint.getFloatBlue() * inv, 1.f));
        }
}

// ------------------------------------------------------------------ canais
void RGVEditor::selectChannel (int ch)
{
    for (auto& a : proc.analyzer) a.stop();
    fxWin.reset();
    current = ch;
    sug = {}; statusNote = {}; undoSnap.clear();
    analyzeBtn.setButtonText ("ANALISAR"); analyzeBtn.setToggleState (false, juce::dontSendNotification);
    applyBtn.setEnabled (false); undoBtn.setEnabled (false);

    cards.clear();
    for (int m = 0; m < RGV::NumMod; ++m)
    {
        cards.push_back (std::make_unique<ModuleCard> (proc.apvts, ch, m, [this] (int mod, bool ex) { openWindow (mod, ex); }));
        addAndMakeVisible (*cards.back());
    }
    rebuildPresetButtons();
    resized();
    repaint();
}

// ------------------------------------------------------------------ janela de efeito
void RGVEditor::openWindow (int mod, bool explain)
{
    fxWin = std::make_unique<EffectWindow> (proc, current, mod, explain, [this]
    {
        juce::Component::SafePointer<RGVEditor> self (this);
        juce::MessageManager::callAsync ([self] { if (self != nullptr) self->closeWindow(); });
    });
    addAndMakeVisible (*fxWin);
    fxWin->setBounds (rOverlay);
    fxWin->toFront (false);
}

void RGVEditor::closeWindow() { fxWin.reset(); repaint(); }

// ------------------------------------------------------------------ presets / random
void RGVEditor::rebuildPresetButtons()
{
    presetBtns.clear();
    const auto& defs = RGVPreset::builtin (current);
    for (size_t i = 0; i < defs.size(); ++i)
    {
        auto b = std::make_unique<juce::TextButton> (defs[i].name);
        b->onClick = [this, i] { loadPreset ((int) i); };
        addAndMakeVisible (*b);
        presetBtns.push_back (std::move (b));
    }
    refreshPresetToggles();
    updateCount();
}

void RGVEditor::refreshPresetToggles()
{
    for (size_t i = 0; i < presetBtns.size(); ++i)
        presetBtns[i]->setToggleState ((int) i == activePreset[current], juce::dontSendNotification);
}

void RGVEditor::resetHistory (int preset)
{
    activePreset[current] = preset;
    baseSnap[current] = RGVPreset::snapshot (proc.apvts, current);
    hist[current].clear();
    hist[current].push_back (baseSnap[current]);
    histIdx[current] = 0;
    refreshPresetToggles();
    updateCount();
}

void RGVEditor::loadPreset (int idx)
{
    RGVPreset::loadBuiltin (proc.apvts, current, idx);
    resetHistory (idx);
}

void RGVEditor::doRandom()
{
    const int c = current;
    if (baseSnap[c].empty()) resetHistory (-1);          // sem preset escolhido: sorteia ao redor do som atual
    RGVPreset::randomize (proc.apvts, c, baseSnap[c], rng);
    hist[c].push_back (RGVPreset::snapshot (proc.apvts, c));
    if (hist[c].size() > 60) hist[c].erase (hist[c].begin());
    histIdx[c] = (int) hist[c].size() - 1;
    updateCount();
}

void RGVEditor::stepHistory (int d)
{
    const int c = current;
    if (hist[c].empty()) return;
    const int n = juce::jlimit (0, (int) hist[c].size() - 1, histIdx[c] + d);
    histIdx[c] = n;
    RGVPreset::restore (proc.apvts, c, hist[c][(size_t) n], true);
    updateCount();
}

void RGVEditor::updateCount()
{
    const int c = current;
    countLbl.setText (hist[c].empty() ? "-" : juce::String (histIdx[c] + 1) + " / " + juce::String ((int) hist[c].size()), juce::dontSendNotification);
}

void RGVEditor::showSaveDialog()
{
    auto* w = new juce::AlertWindow ("Salvar preset", "Nome do seu som:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", juce::String (RGV::chTitle (current)) + " - meu som");
    w->addButton ("Salvar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<RGVEditor> self (this);
    juce::Component::SafePointer<juce::AlertWindow> win (w);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([self, win] (int result)
    {
        if (self == nullptr || win == nullptr || result != 1) return;
        const auto name = win->getTextEditorContents ("name").trim();
        if (name.isEmpty()) return;
        RGVPreset::saveUser (self->proc.apvts, self->current, name);
    }), true);
}

void RGVEditor::showSavedMenu()
{
    const auto names = RGVPreset::listUser();
    juce::PopupMenu m;
    if (names.isEmpty()) m.addItem (9999, "(nenhum preset salvo ainda)", false);
    for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i]);
    m.addSeparator();
    m.addItem (10000, "Abrir a pasta dos presets");
    juce::Component::SafePointer<RGVEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&savedBtn), [self, names] (int r)
    {
        if (self == nullptr || r == 0) return;
        if (r == 10000) { RGVPreset::dir().revealToUser(); return; }
        if (r >= 1 && r <= names.size())
        {
            RGVPreset::loadUser (self->proc.apvts, self->current, names[r - 1], true);
            self->resetHistory (-1);
        }
    });
}

// ------------------------------------------------------------------ analise da voz
void RGVEditor::analyzeClicked()
{
    auto& an = proc.analyzer[current];
    if (! an.isRunning())
    {
        an.start(); sug = {}; statusNote = {};
        analyzeBtn.setButtonText ("PARAR E ANALISAR"); analyzeBtn.setToggleState (true, juce::dontSendNotification);
        applyBtn.setEnabled (false);
    }
    else
    {
        an.stop(); sug = an.analyse();
        analyzeBtn.setButtonText ("ANALISAR DE NOVO"); analyzeBtn.setToggleState (false, juce::dontSendNotification);
        applyBtn.setEnabled (sug.valid);
    }
    repaint (rAna);
}

void RGVEditor::applySuggestion()
{
    if (! sug.valid) return;
    auto& a = proc.apvts;
    undoSnap = RGVPreset::snapshot (a, current);
    int skipped = 0;
    juce::StringArray turnedOn;
    for (const auto& v : sug.values)
    {
        const auto modId = v.first.upToFirstOccurrenceOf ("_", false, false);
        const int m = RGVPreset::modIndex (modId);
        if (m < 0) continue;
        if (RGVPreset::locked (a, current, m)) { ++skipped; continue; }
        RGVPreset::setReal (a, RGV::onId (current, RGV::modules()[(size_t) m].id), 1.f);
        RGVPreset::setReal (a, juce::String (RGV::chPrefix (current)) + v.first, v.second);
    }
    statusNote = "Aplicado! Se nao gostou, clique em DESFAZER." + (skipped > 0 ? juce::String (" (") + juce::String (skipped) + " valores em modulos travados foram ignorados)" : juce::String());
    undoBtn.setEnabled (true);
    repaint (rAna);
}

void RGVEditor::undoSuggestion()
{
    if (undoSnap.empty()) return;
    RGVPreset::restore (proc.apvts, current, undoSnap, false);
    undoSnap.clear(); undoBtn.setEnabled (false);
    statusNote = "Desfeito: voltou ao som de antes.";
    repaint (rAna);
}

void RGVEditor::timerCallback()
{
    auto& an = proc.analyzer[current];
    if (an.isRunning()) { an.poll(); repaint (rAna); }
}

// ------------------------------------------------------------------ desenho
void RGVEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xff0c0614));
    if (bgImage.isValid()) g.drawImage (bgImage, b, juce::RectanglePlacement::fillDestination);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x4d0c0614), b.getCentreX() * 1.1f, b.getCentreY() * 0.9f,
                                             juce::Colour (0xeb0c0614), 0.f, 0.f, true));
    g.fillRect (b);

    const float sc = b.getWidth() / 1280.f;
    // titulo
    g.setFont (juce::Font (juce::FontOptions (30.f * sc, juce::Font::bold)));
    const juce::Rectangle<int> tr (20, 14, (int) (330 * sc), (int) (34 * sc));
    for (int i = 4; i >= 1; --i) { g.setColour (juce::Colour (0xffff3d8b).withAlpha (0.12f)); g.drawText ("RAP GEEK VOX", tr.expanded (i), juce::Justification::centredLeft); }
    g.setColour (RGVCol::text); g.drawText ("RAP GEEK VOX", tr, juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (10.f * sc))); g.setColour (RGVCol::hot);
    g.drawText ("VOCAL STATION  ·  3 CANAIS", juce::Rectangle<int> (22, (int) (48 * sc), (int) (300 * sc), 14), juce::Justification::centredLeft);

    auto panel = [&] (juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xc7261840), 0, r.getY(), juce::Colour (0xe60e0818), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.f);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r, 10.f, 1.f);
    };
    auto title = [&] (juce::Rectangle<int> r, const juce::String& t)
    {
        g.setFont (juce::Font (juce::FontOptions (10.f * sc, juce::Font::bold))); g.setColour (RGVCol::hot);
        g.drawText (t, r.getX() + (int) (12 * sc), r.getY() + (int) (8 * sc), r.getWidth() - 24, 16, juce::Justification::centredLeft);
    };

    // foto
    const auto face = rFace.toFloat();
    if (faceImage.isValid())
    {
        g.saveState();
        juce::Path clip; clip.addRoundedRectangle (face, 10.f); g.reduceClipRegion (clip, {});
        g.drawImage (faceImage, face, juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::yTop);
        g.restoreState();
        g.setColour (juce::Colours::white.withAlpha (0.2f)); g.drawRoundedRectangle (face, 10.f, 1.f);
    }

    // painel de analise da voz
    panel (rAna.toFloat());
    title (rAna, "ANALISAR MINHA VOZ  ·  " + juce::String (RGV::chTitle (current)));
    {
        const auto gr = rGraph.toFloat();
        g.setColour (juce::Colour (0xff07040d)); g.fillRoundedRectangle (gr, 6.f);
        std::array<float, VoiceAnalyzer::NB> m, t;
        auto X = [&] (int i) { return gr.getX() + gr.getWidth() * ((float) i + 0.5f) / (float) VoiceAnalyzer::NB; };
        auto Y = [&] (float db) { return gr.getBottom() - gr.getHeight() * juce::jlimit (0.f, 1.f, (db + 30.f) / 36.f); };
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine ((int) Y (0.f), gr.getX(), gr.getRight());
        g.setFont (juce::Font (juce::FontOptions (9.f * sc))); g.setColour (RGVCol::muted);
        g.drawText ("80", (int) gr.getX() + 2, (int) gr.getBottom() - 12, 30, 12, juce::Justification::left);
        g.drawText ("1k", (int) X (11) - 10, (int) gr.getBottom() - 12, 20, 12, juce::Justification::centred);
        g.drawText ("12k", (int) gr.getRight() - 30, (int) gr.getBottom() - 12, 28, 12, juce::Justification::right);
        if (proc.analyzer[current].getCurves (m, t))
        {
            juce::Path fill, line, ref;
            fill.startNewSubPath (X (0), gr.getBottom());
            for (int i = 0; i < VoiceAnalyzer::NB; ++i)
            {
                fill.lineTo (X (i), Y (m[(size_t) i]));
                if (i == 0) line.startNewSubPath (X (i), Y (m[0])); else line.lineTo (X (i), Y (m[(size_t) i]));
                if (i == 0) ref.startNewSubPath (X (i), Y (t[0])); else ref.lineTo (X (i), Y (t[(size_t) i]));
            }
            fill.lineTo (X (VoiceAnalyzer::NB - 1), gr.getBottom()); fill.closeSubPath();
            g.setColour (RGVCol::violet.withAlpha (0.28f)); g.fillPath (fill);
            g.setColour (RGVCol::violet); g.strokePath (line, juce::PathStrokeType (2.f));
            g.setColour (RGVCol::pink); g.strokePath (ref, juce::PathStrokeType (1.5f));
        }
        else
        {
            g.setColour (RGVCol::muted); g.setFont (juce::Font (juce::FontOptions (11.f * sc)));
            g.drawText ("a curva da sua voz aparece aqui", gr.toNearestInt(), juce::Justification::centred);
        }
        g.setColour (RGVCol::violet); g.fillRect (gr.getX() + 6.f, gr.getY() + 7.f, 8.f, 3.f);
        g.setColour (RGVCol::pink);   g.fillRect (gr.getX() + 70.f * sc, gr.getY() + 7.f, 8.f, 3.f);
        g.setFont (juce::Font (juce::FontOptions (9.f * sc))); g.setColour (RGVCol::muted);
        g.drawText ("sua voz", (int) gr.getX() + 17, (int) gr.getY() + 2, 50, 12, juce::Justification::left);
        g.drawText ("referencia", (int) (gr.getX() + 81.f * sc), (int) gr.getY() + 2, 70, 12, juce::Justification::left);
    }
    {
        auto& an = proc.analyzer[current];
        juce::String txt;
        if (an.isRunning())
            txt = "Ouvindo o canal " + juce::String (RGV::chTitle (current)) + "...\ntrechos com voz: " + juce::String (an.voicedFrames()) + "\n\nFale ou cante normalmente, no volume da gravacao, por uns 10 segundos. Depois clique em PARAR E ANALISAR.";
        else if (sug.lines.size() > 0)
            txt = sug.lines.joinIntoString ("\n") + (statusNote.isNotEmpty() ? "\n\n" + statusNote : juce::String());
        else
            txt = "1. Clique em ANALISAR.\n2. Fale ou cante uns 10 segundos.\n3. Clique em PARAR E ANALISAR.\n\nEu mostro o que achei na sua voz e so mexo nos controles se voce clicar em APLICAR.";
        g.setFont (juce::Font (juce::FontOptions (10.5f * sc))); g.setColour (RGVCol::muted);
        g.drawFittedText (txt, rText, juce::Justification::topLeft, 20, 0.9f);
    }

    // mixer
    panel (rMix.toFloat());
    title (rMix, "MIXER");
    if (strips[current] != nullptr)
    {
        const auto sb = strips[current]->name.getBounds().toFloat();
        const auto hl = juce::Rectangle<float> (sb.getX() - 6.f, sb.getY() - 4.f, sb.getWidth() + 12.f, (float) rMix.getBottom() - sb.getY() - 6.f);
        g.setColour (juce::Colour (0x24ff4d94)); g.fillRoundedRectangle (hl, 8.f);
        g.setColour (RGVCol::pink); g.drawRoundedRectangle (hl, 8.f, 1.f);
    }
    g.setColour (RGVCol::hot); g.setFont (juce::Font (juce::FontOptions (9.f * sc, juce::Font::bold)));
    g.drawText ("MASTER", masterMeter->getBounds().withY (masterMeter->getY() - 20).withHeight (16).expanded (10, 0), juce::Justification::centred);
}

void RGVEditor::resized()
{
    const auto b = getLocalBounds();
    const int W = b.getWidth(), H = b.getHeight();
    const float sc = (float) W / 1280.f;
    auto S = [sc] (float v) { return (int) std::round (v * sc); };

    int tx = S (330.f);
    for (int c = 0; c < RGV::NumCh; ++c) { tabs[c].setBounds (tx, S (14.f), S (150.f), S (38.f)); tx += S (158.f); }

    const int barH = S (40.f);
    rBar  = { S (20.f), H - S (20.f) - barH, W - S (40.f), barH };
    const int bodyBottom = rBar.getY() - S (12.f);
    rFace = { S (20.f), S (66.f), S (250.f), S (150.f) };
    rAna  = { S (20.f), S (230.f), S (250.f), bodyBottom - S (230.f) };
    rGrid = { S (290.f), S (66.f), W - S (290.f) - S (270.f), bodyBottom - S (66.f) };
    rMix  = { W - S (250.f), S (66.f), S (230.f), bodyBottom - S (66.f) };
    rOverlay = { S (20.f), S (66.f), W - S (40.f), bodyBottom - S (66.f) };
    if (fxWin != nullptr) fxWin->setBounds (rOverlay);

    // cartoes (3 x 3)
    const int gap = S (12.f), cw = (rGrid.getWidth() - 2 * gap) / 3, ch = (rGrid.getHeight() - 2 * gap) / 3;
    for (size_t i = 0; i < cards.size(); ++i)
        cards[i]->setBounds (rGrid.getX() + (int) (i % 3) * (cw + gap), rGrid.getY() + (int) (i / 3) * (ch + gap), cw, ch);

    // mixer
    auto mx = rMix.reduced (S (10.f), S (30.f));
    const int sw = mx.getWidth() / 4;
    for (int c = 0; c < RGV::NumCh; ++c)
    {
        auto col = mx.withX (mx.getX() + c * sw).withWidth (sw).reduced (S (2.f), 0);
        auto& s = *strips[c];
        s.name.setBounds (col.removeFromTop (S (24.f)).reduced (0, 1));
        auto bottom = col.removeFromBottom (S (28.f));
        s.mute.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2).reduced (1));
        s.solo.setBounds (bottom.reduced (1));
        s.pan.setBounds (col.removeFromBottom (S (40.f)).withSizeKeepingCentre (S (36.f), S (36.f)));
        col.removeFromBottom (S (4.f));
        auto fm = col.reduced (0, S (4.f));
        s.meter->setBounds (fm.removeFromLeft (S (10.f)).reduced (0, 2));
        s.fader.setBounds (fm.reduced (S (2.f), 0));
    }
    masterMeter->setBounds (mx.withX (mx.getX() + 3 * sw).withWidth (sw).reduced (S (8.f), 0).withTrimmedTop (S (44.f)).withTrimmedBottom (S (64.f)));

    // barra de presets
    int x = rBar.getX();
    for (auto& pb : presetBtns) { pb->setBounds (x, rBar.getY(), S (104.f), barH); x += S (112.f); }
    savedBtn.setBounds (x, rBar.getY(), S (96.f), barH);
    int rx = rBar.getRight();
    saveBtn.setBounds   (rx - S (84.f), rBar.getY(), S (84.f), barH);  rx -= S (92.f);
    randomBtn.setBounds (rx - S (100.f), rBar.getY(), S (100.f), barH); rx -= S (108.f);
    nextBtn.setBounds   (rx - S (38.f), rBar.getY(), S (38.f), barH);  rx -= S (46.f);
    countLbl.setBounds  (rx - S (56.f), rBar.getY(), S (56.f), barH);  rx -= S (64.f);
    prevBtn.setBounds   (rx - S (38.f), rBar.getY(), S (38.f), barH);

    // painel de analise
    auto ap = rAna.reduced (S (12.f));
    auto bot = ap.removeFromBottom (S (68.f));
    analyzeBtn.setBounds (bot.removeFromTop (S (34.f)));
    bot.removeFromTop (S (6.f));
    applyBtn.setBounds (bot.removeFromLeft (bot.getWidth() / 2).reduced (2, 0));
    undoBtn.setBounds (bot.reduced (2, 0));
    rGraph = { ap.getX(), ap.getY() + S (22.f), ap.getWidth(), S (120.f) };
    rText = ap.withTrimmedTop (S (22.f) + S (120.f) + S (8.f)).withTrimmedBottom (S (6.f));
}
