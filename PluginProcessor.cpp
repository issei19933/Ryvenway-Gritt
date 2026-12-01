#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
// Ordre des paramètres dans les presets
const char* const presetIds[] = {
    "density", "size", "spread", "pitch", "pitchRand", "reverse", "shape", "feedback", "freeze",
    "drive", "bits", "rate",
    "noise", "noiseTone", "noiseFollow", "crackle", "dropout", "hum",
    "tone", "width", "mix", "output" };

struct Preset { const char* name; float v[22]; };

const Preset presets[] = {
    //                         dens  size  sprd  pit  pRnd rev  shp  fb   frz  drv  bits  rate    noi  nTon nFol crk  drop hum  tone   wid  mix  out
    { "Poussiere (Init)",    { 20,   80,  250,   0,   0,  0,   0.2f,0,   0,   6,   16,  48000,  0.2f,0.5f,0.5f,0.1f,0,   0,   18000, 0.7f,0.5f, 0 } },
    { "Radio cassee",        { 35,   40,  150,   0,   0.3f,0.1f,0.6f,0.2f,0,  20,   6,   6000,  0.5f,0.75f,0.3f,0.4f,0.5f,0.2f,5000, 0.3f,0.8f,-3 } },
    { "Nuage sale",          { 60,  220, 1200,   0, 0.15f,0.3f,0.1f,0.5f,0,   8,  10,  22000,  0.3f,0.4f,0.8f,0.15f,0,  0,    9000, 1.0f,0.6f, 0 } },
    { "Apocalypse",          { 90,   60,  600, -12,   5,  0.5f,0.8f,0.7f,0,  30,   5,   4000,  0.6f,0.5f,0.6f,0.6f,0.3f,0.4f,12000, 0.9f,0.7f,-6 } },
    { "Cristaux givres",     { 40,  120,  800,  12,   0,  0.2f,0,   0.4f,0,   3,  12,  30000, 0.15f,0.9f,0.9f,0.25f,0,  0,   16000, 1.0f,0.5f, 0 } },
    { "Begaiement numerique",{ 12,   25,   80,   0,   0,  0.5f,1.0f,0.3f,0,  12,   4,   2500, 0.35f,0.65f,1.0f,0.2f,0.7f,0,  14000, 0.5f,1.0f,-3 } },
    { "Vieux 78 tours",      { 25,  150,   50,   0, 0.2f, 0,   0.1f,0,   0,  10,  12,  11000,  0.4f,0.35f,0, 0.7f,0.1f,0.3f, 4000, 0.1f,1.0f, 0 } },
};
constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));

std::unique_ptr<juce::AudioParameterFloat> fparam (const char* id, const char* name,
                                                   float lo, float hi, float def, float skewCentre,
                                                   const char* unit, int decimals = 1)
{
    juce::NormalisableRange<float> r (lo, hi);
    if (skewCentre > 0.0f) r.setSkewForCentre (skewCentre);
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, r, def,
        juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([decimals, unit] (float v, int) {
                return juce::String (v, decimals) + (juce::String (unit).isEmpty() ? "" : " " + juce::String (unit)); }));
}

std::unique_ptr<juce::AudioParameterFloat> pct (const char* id, const char* name, float def)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
        juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout RyvenwayGritProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // GRAINS
    l.add (fparam ("density",   "Densite",          1.0f,  200.0f,   20.0f,   25.0f, "g/s"));
    l.add (fparam ("size",      "Taille",           5.0f,  500.0f,   80.0f,   80.0f, "ms", 0));
    l.add (fparam ("spread",    "Dispersion",       0.0f, 2000.0f,  250.0f,  300.0f, "ms", 0));
    l.add (fparam ("pitch",     "Hauteur",        -24.0f,   24.0f,    0.0f,    0.0f, "dt"));
    l.add (fparam ("pitchRand", "Hauteur aleatoire",0.0f,   24.0f,    0.0f,    3.0f, "dt"));
    l.add (pct    ("reverse",   "Inversion",        0.0f));
    l.add (pct    ("shape",     "Forme (clics)",    0.2f));
    l.add (fparam ("feedback",  "Reinjection",      0.0f,    0.95f,   0.0f,    0.0f, "", 2));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    // SALETE
    l.add (fparam ("drive",     "Saturation",       0.0f,   40.0f,    6.0f,    0.0f, "dB"));
    l.add (fparam ("bits",      "Bits",             2.0f,   16.0f,   16.0f,    0.0f, "bits"));
    l.add (fparam ("rate",      "Echantillonnage",300.0f,48000.0f,48000.0f, 6000.0f, "Hz", 0));
    // PARASITES
    l.add (pct    ("noise",       "Bruit blanc",     0.2f));
    l.add (pct    ("noiseTone",   "Couleur du bruit",0.5f));
    l.add (pct    ("noiseFollow", "Bruit suit grains",0.5f));
    l.add (pct    ("crackle",     "Crepitements",    0.1f));
    l.add (pct    ("dropout",     "Coupures",        0.0f));
    l.add (pct    ("hum",         "Ronflement 50Hz", 0.0f));
    // SORTIE
    l.add (fparam ("tone",      "Filtre",         300.0f,20000.0f,18000.0f, 3000.0f, "Hz", 0));
    l.add (pct    ("width",     "Largeur",          0.7f));
    l.add (pct    ("mix",       "Mix",              0.5f));
    l.add (fparam ("output",    "Sortie",         -24.0f,   12.0f,    0.0f,    0.0f, "dB"));
    return l;
}

RyvenwayGritProcessor::RyvenwayGritProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Entree", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RyvenwayGrit", createLayout())
{
}

bool RyvenwayGritProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RyvenwayGritProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void RyvenwayGritProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    ryv::GritParams p;
    p.density     = get ("density");
    p.sizeMs      = get ("size");
    p.spreadMs    = get ("spread");
    p.pitch       = get ("pitch");
    p.pitchRand   = get ("pitchRand");
    p.reverse     = get ("reverse");
    p.shape       = get ("shape");
    p.feedback    = get ("feedback");
    p.freeze      = get ("freeze") > 0.5f;
    p.drive       = get ("drive");
    p.bits        = get ("bits");
    p.rateHz      = get ("rate");
    p.noise       = get ("noise");
    p.noiseTone   = get ("noiseTone");
    p.noiseFollow = get ("noiseFollow");
    p.crackle     = get ("crackle");
    p.dropout     = get ("dropout");
    p.hum         = get ("hum");
    p.toneHz      = get ("tone");
    p.width       = get ("width");
    p.mix         = get ("mix");
    p.outDb       = get ("output");
    engine.setParams (p);

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() >= 2)
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    else if (buffer.getNumChannels() == 1)
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (0), n);
}

int RyvenwayGritProcessor::getNumPrograms() { return numPresets; }

const juce::String RyvenwayGritProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, numPresets) ? juce::String (presets[index].name) : juce::String();
}

void RyvenwayGritProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets)) return;
    currentProgram = index;
    const auto& pr = presets[index];
    for (int i = 0; i < 22; ++i)
        if (auto* param = apvts.getParameter (presetIds[i]))
            param->setValueNotifyingHost (param->convertTo0to1 (pr.v[i]));
}

void RyvenwayGritProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RyvenwayGritProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* RyvenwayGritProcessor::createEditor()
{
    return new RyvenwayGritEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RyvenwayGritProcessor();
}
