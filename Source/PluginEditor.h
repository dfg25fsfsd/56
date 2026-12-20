#pragma once
#include "PluginProcessor.h"
#include <map>

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text, bool linear = false)
        : isLinear (linear)
    {
        if (linear)
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 54, 20);
        }
        else
        {
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 14);
            label.setText (text, juce::dontSendNotification);
            label.setJustificationType (juce::Justification::centred);
            label.setFont (juce::FontOptions (12.0f));
            addAndMakeVisible (label);
        }
        addAndMakeVisible (slider);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    }

    void resized() override
    {
        if (isLinear) { slider.setBounds (getLocalBounds()); return; }
        label.setBounds (0, 0, getWidth(), 14);
        slider.setBounds (0, 14, getWidth(), getHeight() - 14);
    }

private:
    bool isLinear;
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Choice : public juce::Component
{
public:
    Choice (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text)
        : hasLabel (text.isNotEmpty())
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
            box.addItemList (p->choices, 1);
        addAndMakeVisible (box);
        if (hasLabel)
        {
            label.setText (text, juce::dontSendNotification);
            label.setJustificationType (juce::Justification::centred);
            label.setFont (juce::FontOptions (12.0f));
            addAndMakeVisible (label);
        }
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, box);
    }

    void resized() override
    {
        if (! hasLabel) { box.setBounds (getLocalBounds()); return; }
        label.setBounds (0, 0, getWidth(), 14);
        box.setBounds (0, 14, getWidth(), getHeight() - 14);
    }

private:
    bool hasLabel;
    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class WaveView : public juce::Component
{
public:
    WaveView (SynthProcessor& p, const juce::String& prefix) : proc (p), pre (prefix) {}

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xff0e1016));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

        const int t = juce::jlimit (0, WaveTables::kTables - 1, (int) proc.apvts.getRawParameterValue (pre + "Table")->load());
        const float pos = proc.apvts.getRawParameterValue (pre + "Pos")->load();
        const float fp = pos * (float) (WaveTables::kFrames - 1);
        const int f0 = std::min ((int) fp, WaveTables::kFrames - 1);
        const int f1 = std::min (f0 + 1, WaveTables::kFrames - 1);
        const float ft = fp - (float) f0;
        const float* a = proc.tables().frame (t, 0, f0);
        const float* b = proc.tables().frame (t, 0, f1);

        juce::Path path;
        const int w = getWidth(), h = getHeight();
        for (int x = 0; x < w; ++x)
        {
            const int i = x * WaveTables::kSize / w;
            const float s = a[i] + (b[i] - a[i]) * ft;
            const float y = (float) h * 0.5f - s * (float) h * 0.45f;
            if (x == 0) path.startNewSubPath (0.0f, y); else path.lineTo ((float) x, y);
        }
        g.setColour (juce::Colour (0xff4fc3f7));
        g.strokePath (path, juce::PathStrokeType (1.5f));
    }

private:
    SynthProcessor& proc;
    juce::String pre;
};

class SynthEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SynthEditor (SynthProcessor&);
    ~SynthEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { waveA.repaint(); waveB.repaint(); }

    SynthProcessor& proc;
    WaveView waveA, waveB;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Choice> choices;
    std::map<juce::String, juce::Component*> comps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthEditor)
};
