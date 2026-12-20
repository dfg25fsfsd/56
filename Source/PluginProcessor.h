#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Synth.h"
#include <array>
#include <vector>

class SynthProcessor : public juce::AudioProcessor
{
public:
    SynthProcessor();
    ~SynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OpenWave"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    const WaveTables& tables() const { return wt; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void readParams();
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, float vel);
    void noteOff (int note);
    void renderChunk (float* l, float* r, int len);

    WaveTables wt;
    SynthParams P;
    std::array<Voice, 16> voices;

    double sr = 44100.0;
    int maxBlock = 512;
    float bend = 0.0f;
    bool sustainDown = false;
    uint32_t ageCounter = 0, seedCounter = 1;

    float lfoPhase[2] = { 0, 0 }, lfoSH[2] = { 0, 0 };
    juce::Random lfoRandom;

    struct Fx { float drive = 0, chorus = 0, dlyTime = 350, dlyFb = 0.3f, dlyMix = 0, rvSize = 0.5f, rvMix = 0, master = 0.7f; } fx;

    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    std::array<std::vector<float>, 2> dBuf;
    int dPos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthProcessor)
};
