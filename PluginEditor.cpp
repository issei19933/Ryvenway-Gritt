#include "PluginEditor.h"

using namespace gritTheme;

//==============================================================================
GritLookAndFeel::GritLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panelHi);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, orange);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, orangeLo);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, panelHi);
    setColour (juce::TextButton::buttonOnColourId, orange);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, orangeLo);
    setColour (juce::TextEditor::backgroundColourId, panelHi);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::focusedOutlineColourId, orange);
    setColour (juce::CaretComponent::caretColourId, orange);
}

void GritLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 3.0f;

    // piste
    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (track);
    g.strokePath (trackArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // valeur (part du centre si la plage est bipolaire)
    const auto range = s.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float from = bipolar ? startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                               : startAngle;
    juce::Path valueArc;
    valueArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (s.isEnabled() ? orange : dim);
    g.strokePath (valueArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // corps
    const float bodyR = arcR - 7.0f;
    g.setGradientFill (juce::ColourGradient (panelHi.brighter (0.15f), centre.x, centre.y - bodyR,
                                             bg, centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (edge);
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    // index
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.5f, 1.5f);
    g.setColour (orangeHi);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void GritLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                            bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? orange : (highlighted ? panelHi.brighter (0.1f) : panelHi));
    if (down) g.setColour (orangeHi);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? orangeHi : edge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
GritKnob::GritKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 16);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (gritTheme::font (12.0f, true));
    label.setColour (juce::Label::textColourId, gritTheme::dim);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    slider.setDoubleClickReturnValue (true, (double) apvts.getParameterRange (paramId)
                                                .convertFrom0to1 (apvts.getParameter (paramId)->getDefaultValue()));
}

void GritKnob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

//==============================================================================
GrainDisplay::GrainDisplay (RyvenwayGritProcessor& p) : proc (p)
{
    readIndex = proc.viz().writeIndex.load();
    startTimerHz (30);
}

void GrainDisplay::timerCallback()
{
    auto& v = proc.viz();
    const int w = v.writeIndex.load (std::memory_order_acquire);
    if (w - readIndex > ryv::GrainViz::size) readIndex = w - ryv::GrainViz::size;

    for (; readIndex < w; ++readIndex)
    {
        const int i = readIndex & (ryv::GrainViz::size - 1);
        const float d = v.delay[i].load (std::memory_order_relaxed);
        const float pan = v.pan[i].load (std::memory_order_relaxed);
        const float st = v.pitch[i].load (std::memory_order_relaxed);
        if (dots.size() < 400)
            dots.push_back ({ 1.0f - d, 0.5f + 0.42f * pan, 1.0f, 3.0f + juce::jlimit (-2.5f, 5.0f, st * 0.2f) });
    }

    for (auto& d : dots) { d.life -= 0.045f; d.x -= 0.004f; }
    dots.erase (std::remove_if (dots.begin(), dots.end(), [] (const Dot& d) { return d.life <= 0.0f || d.x < 0.0f; }), dots.end());
    level = 0.8f * level + 0.2f * juce::jmin (1.0f, v.level.load (std::memory_order_relaxed));
    repaint();
}

void GrainDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (bg);
    g.fillRoundedRectangle (r, 8.0f);

    // grille
    g.setColour (edge.withAlpha (0.5f));
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / 8.0f), r.getY() + 6, r.getBottom() - 6);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 6, r.getRight() - 6);

    // neige de parasites (suit le niveau de sortie)
    const int specks = (int) (level * 260.0f);
    for (int i = 0; i < specks; ++i)
    {
        g.setColour (text.withAlpha (0.08f + 0.25f * random.nextFloat()));
        g.fillRect (r.getX() + random.nextFloat() * r.getWidth(), r.getY() + random.nextFloat() * r.getHeight(), 1.5f, 1.5f);
    }

    // grains
    for (const auto& d : dots)
    {
        const float px = r.getX() + 8.0f + d.x * (r.getWidth() - 16.0f);
        const float py = r.getY() + d.y * r.getHeight();
        const float s = d.size * (0.6f + 0.6f * d.life);
        g.setColour (orange.withAlpha (0.15f * d.life));
        g.fillEllipse (px - s * 2.0f, py - s * 2.0f, s * 4.0f, s * 4.0f);
        g.setColour (orangeHi.withAlpha (0.9f * d.life));
        g.fillEllipse (px - s * 0.5f, py - s * 0.5f, s, s);
    }

    g.setColour (dim);
    g.setFont (font (11.0f));
    g.drawText ("passe", r.reduced (10, 6).toNearestInt(), juce::Justification::bottomLeft);
    g.drawText ("maintenant", r.reduced (10, 6).toNearestInt(), juce::Justification::bottomRight);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
}

//==============================================================================
RyvenwayGritEditor::RyvenwayGritEditor (RyvenwayGritProcessor& p)
    : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (display);

    sections.push_back ({ "GRAINS", { addKnob ("density", "DENSITE"), addKnob ("size", "TAILLE"),
                                      addKnob ("spread", "DISPERSION"), addKnob ("pitch", "HAUTEUR"),
                                      addKnob ("pitchRand", "HAUT. ALEA"), addKnob ("reverse", "INVERSION"),
                                      addKnob ("shape", "CLICS"), addKnob ("feedback", "REINJECTION") }, 4, {} });
    sections.push_back ({ "SALETE", { addKnob ("drive", "SATURATION"), addKnob ("bits", "BITS"),
                                      addKnob ("rate", "ECHANTILLON.") }, 2, {} });
    sections.push_back ({ "PARASITES", { addKnob ("noise", "BRUIT BLANC"), addKnob ("noiseTone", "COULEUR"),
                                         addKnob ("noiseFollow", "SUIT GRAINS"), addKnob ("crackle", "CREPITEMENTS"),
                                         addKnob ("dropout", "COUPURES"), addKnob ("hum", "RONFLEMENT") }, 3, {} });
    sections.push_back ({ "SORTIE", { addKnob ("tone", "FILTRE"), addKnob ("width", "LARGEUR"),
                                      addKnob ("mix", "MIX"), addKnob ("output", "SORTIE") }, 2, {} });

    freezeButton.setClickingTogglesState (true);
    freezeButton.setTooltip ("Fige le tampon : les grains tournent sur le dernier son capture");
    addAndMakeVisible (freezeButton);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeButton);

    refreshPresetBox();
    presetBox.onChange = [this] {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0) proc.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);

    setSize (1040, 520);
}

RyvenwayGritEditor::~RyvenwayGritEditor()
{
    setLookAndFeel (nullptr);
}

GritKnob* RyvenwayGritEditor::addKnob (const juce::String& id, const juce::String& label)
{
    knobs.push_back (std::make_unique<GritKnob> (proc.apvts, id, label));
    addAndMakeVisible (*knobs.back());
    return knobs.back().get();
}

void RyvenwayGritEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
}

void RyvenwayGritEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // en-tête
    g.setColour (text);
    g.setFont (font (24.0f, true));
    g.drawText ("RYVENWAY", 24, 14, 160, 32, juce::Justification::centredLeft);
    g.setColour (orange);
    g.drawText ("GRIT", 152, 14, 100, 32, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (font (12.0f));
    g.drawText ("granulaire sale  /  bruit parasite", 222, 14, 260, 32, juce::Justification::centredLeft);
    g.setColour (orange);
    g.fillRect (24, 50, getWidth() - 48, 2);   // le fil orange

    for (const auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (orange);
        g.setFont (font (12.0f, true));
        g.drawText (s.title, s.area.getX() + 12, s.area.getY() + 6, 150, 18, juce::Justification::centredLeft);
    }
}

void RyvenwayGritEditor::resized()
{
    presetBox.setBounds (getWidth() - 24 - 230, 16, 230, 26);

    auto area = getLocalBounds().reduced (24, 0);
    area.removeFromTop (64);
    display.setBounds (area.removeFromTop (110));
    area.removeFromTop (14);
    area.removeFromBottom (20);

    const int gap = 12, pad = 10;
    int totalCols = 0;
    for (auto& s : sections) totalCols += s.cols;
    const int cw = (area.getWidth() - gap * ((int) sections.size() - 1)
                    - pad * 2 * (int) sections.size()) / juce::jmax (1, totalCols);

    int x = area.getX();
    for (auto& s : sections)
    {
        const int w = s.cols * cw + pad * 2;
        s.area = { x, area.getY(), w, area.getHeight() };
        x += w + gap;

        auto inner = s.area.reduced (pad, 0).withTrimmedTop (28).withTrimmedBottom (8);
        const int rows = ((int) s.knobs.size() + s.cols - 1) / s.cols;
        const int rh = inner.getHeight() / juce::jmax (1, rows);
        for (int k = 0; k < (int) s.knobs.size(); ++k)
        {
            const int row = k / s.cols, col = k % s.cols;
            const int inRow = juce::jmin (s.cols, (int) s.knobs.size() - row * s.cols);
            const int offset = (s.cols - inRow) * cw / 2;   // centre une rangée incomplète
            s.knobs[(size_t) k]->setBounds (inner.getX() + offset + col * cw, inner.getY() + row * rh, cw, rh);
        }
    }

    // bouton Freeze dans l'en-tête de la section GRAINS
    const auto& g = sections.front().area;
    freezeButton.setBounds (g.getRight() - 92, g.getY() + 5, 80, 20);
}
