// Ryvenway Grit — processeur audio
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "GritEngine.h"

class RyvenwayGritProcessor : public juce::AudioProcessor
{
public:
    RyvenwayGritProcessor();
    ~RyvenwayGritProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Ryvenway Grit"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    ryv::GrainViz& viz() { return engine.viz(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    ryv::GritEngine engine;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RyvenwayGritProcessor)
};
