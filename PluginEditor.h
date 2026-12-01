// Ryvenway Grit — interface
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace gritTheme
{
const juce::Colour bg       { 0xff0d0e11 };
const juce::Colour panel    { 0xff16181d };
const juce::Colour panelHi  { 0xff1d2027 };
const juce::Colour edge     { 0xff2a2e36 };
const juce::Colour text     { 0xffe9e6e1 };
const juce::Colour dim      { 0xff8b9099 };
const juce::Colour orange   { 0xffff7a1a };
const juce::Colour orangeHi { 0xffffb066 };
const juce::Colour orangeLo { 0xff7a3a0c };
const juce::Colour track    { 0xff2b2f37 };

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

class GritLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GritLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return gritTheme::font (13.0f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return gritTheme::font (14.0f); }
    juce::Font getPopupMenuFont() override { return gritTheme::font (14.0f); }
};

// Bouton rotatif + étiquette
class GritKnob : public juce::Component
{
public:
    GritKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    void resized() override;

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Affichage animé des grains et des parasites
class GrainDisplay : public juce::Component, private juce::Timer
{
public:
    explicit GrainDisplay (RyvenwayGritProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    struct Dot { float x, y, life, size; };
    RyvenwayGritProcessor& proc;
    std::vector<Dot> dots;
    int readIndex = 0;
    float level = 0.0f;
    juce::Random random;
};

class RyvenwayGritEditor : public juce::AudioProcessorEditor
{
public:
    explicit RyvenwayGritEditor (RyvenwayGritProcessor&);
    ~RyvenwayGritEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Section { juce::String title; std::vector<GritKnob*> knobs; int cols; juce::Rectangle<int> area; };

    GritKnob* addKnob (const juce::String& id, const juce::String& label);
    void refreshPresetBox();

    RyvenwayGritProcessor& proc;
    GritLookAndFeel lnf;
    GrainDisplay display;
    juce::ComboBox presetBox;
    juce::TextButton freezeButton { "FREEZE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAttachment;
    std::vector<std::unique_ptr<GritKnob>> knobs;
    std::vector<Section> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RyvenwayGritEditor)
};
