#include "PluginEditor.h"

SynthEditor::SynthEditor (SynthProcessor& p)
    : AudioProcessorEditor (&p), proc (p), waveA (p, "a"), waveB (p, "b")
{
    auto addKnob = [&] (const juce::String& id, const juce::String& text, bool linear = false)
    {
        auto* k = knobs.add (new Knob (proc.apvts, id, text, linear));
        addAndMakeVisible (k);
        comps[id] = k;
    };
    auto addChoice = [&] (const juce::String& id, const juce::String& text)
    {
        auto* c = choices.add (new Choice (proc.apvts, id, text));
        addAndMakeVisible (c);
        comps[id] = c;
    };

    for (int o = 0; o < 2; ++o)
    {
        const juce::String x = o == 0 ? "a" : "b";
        addChoice (x + "Table", "Wavetable");
        addKnob (x + "Pos", "Pos");       addKnob (x + "Level", "Level");
        addKnob (x + "Oct", "Oct");       addKnob (x + "Semi", "Semi");
        addKnob (x + "Fine", "Fine");     addKnob (x + "Uni", "Unison");
        addKnob (x + "Detune", "Detune"); addKnob (x + "Spread", "Stereo");
    }
    addAndMakeVisible (waveA);
    addAndMakeVisible (waveB);

    addChoice ("fType", "Type");
    addKnob ("cutoff", "Cutoff"); addKnob ("res", "Reso"); addKnob ("fEnv", "Env Amt");

    addKnob ("subLevel", "Sub"); addChoice ("subWave", "Sub Wave");
    addKnob ("noiseLevel", "Noise"); addKnob ("master", "Master");

    for (int e = 1; e <= 2; ++e)
    {
        const juce::String x = "e" + juce::String (e);
        addKnob (x + "a", "Attack"); addKnob (x + "d", "Decay");
        addKnob (x + "s", "Sustain"); addKnob (x + "r", "Release");
    }

    for (int l = 1; l <= 2; ++l)
    {
        addKnob ("l" + juce::String (l) + "rate", "LFO " + juce::String (l) + " Rate");
        addChoice ("l" + juce::String (l) + "shape", "LFO " + juce::String (l) + " Shape");
    }

    for (int m = 1; m <= 4; ++m)
    {
        const juce::String x = "m" + juce::String (m);
        addChoice (x + "src", "");
        addChoice (x + "dst", "");
        addKnob (x + "amt", "", true);
    }

    addKnob ("drive", "Drive");      addKnob ("chorus", "Chorus");
    addKnob ("dlyTime", "Dly Time"); addKnob ("dlyFb", "Dly FB");
    addKnob ("dlyMix", "Dly Mix");   addKnob ("rvSize", "Rv Size");
    addKnob ("rvMix", "Rv Mix");

    setSize (1000, 660);
    startTimerHz (20);
}

void SynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171d));
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("OpenWave", 12, 6, 200, 24, juce::Justification::left);

    struct Panel { int x, y, w, h; const char* title; };
    const Panel panels[] = {
        { 8, 34, 316, 238, "OSC A" },     { 332, 34, 316, 238, "OSC B" },
        { 656, 34, 336, 120, "FILTER" },  { 656, 162, 336, 110, "SUB / NOISE / MASTER" },
        { 8, 280, 316, 180, "ENV 1 (AMP)" }, { 332, 280, 316, 180, "ENV 2 (MOD)" },
        { 656, 280, 336, 180, "LFO" },
        { 8, 468, 640, 176, "MOD MATRIX" }, { 656, 468, 336, 176, "FX" }
    };
    for (auto& p : panels)
    {
        g.setColour (juce::Colour (0xff1f222b));
        g.fillRoundedRectangle ((float) p.x, (float) p.y, (float) p.w, (float) p.h, 8.0f);
        g.setColour (juce::Colour (0xff8a93a6));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (p.title, p.x + 10, p.y + 4, p.w - 20, 16, juce::Justification::left);
    }

    g.setColour (juce::Colour (0xff8a93a6));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Source", 16, 486, 150, 14, juce::Justification::centred);
    g.drawText ("Destination", 176, 486, 150, 14, juce::Justification::centred);
    g.drawText ("Amount", 336, 486, 300, 14, juce::Justification::centred);
}

void SynthEditor::resized()
{
    auto put = [&] (const juce::String& id, int x, int y, int w, int h)
    {
        auto it = comps.find (id);
        if (it != comps.end() && it->second != nullptr) it->second->setBounds (x, y, w, h);
    };

    for (int o = 0; o < 2; ++o)
    {
        const juce::String p = o == 0 ? "a" : "b";
        const int px = o == 0 ? 8 : 332, py = 34;
        put (p + "Table", px + 8, py + 22, 120, 36);
        (o == 0 ? waveA : waveB).setBounds (px + 134, py + 22, 174, 50);
        const char* row1[] = { "Pos", "Level", "Oct", "Semi" };
        const char* row2[] = { "Fine", "Uni", "Detune", "Spread" };
        for (int i = 0; i < 4; ++i)
        {
            put (p + row1[i], px + 8 + i * 76, py + 78, 72, 76);
            put (p + row2[i], px + 8 + i * 76, py + 156, 72, 76);
        }
    }

    put ("fType", 664, 58, 80, 36);
    put ("cutoff", 752, 56, 72, 76);
    put ("res", 828, 56, 72, 76);
    put ("fEnv", 904, 56, 72, 76);

    put ("subLevel", 664, 186, 72, 76);
    put ("subWave", 744, 198, 80, 36);
    put ("noiseLevel", 832, 186, 72, 76);
    put ("master", 908, 186, 72, 76);

    const char* env[] = { "a", "d", "s", "r" };
    for (int e = 1; e <= 2; ++e)
        for (int i = 0; i < 4; ++i)
            put ("e" + juce::String (e) + env[i], (e == 1 ? 8 : 332) + 8 + i * 76, 308, 72, 76);

    for (int l = 1; l <= 2; ++l)
    {
        const int y = 300 + (l - 1) * 78;
        put ("l" + juce::String (l) + "rate", 668, y, 90, 76);
        put ("l" + juce::String (l) + "shape", 780, y + 20, 120, 36);
    }

    for (int m = 1; m <= 4; ++m)
    {
        const juce::String x = "m" + juce::String (m);
        const int y = 504 + (m - 1) * 34;
        put (x + "src", 16, y, 150, 28);
        put (x + "dst", 176, y, 150, 28);
        put (x + "amt", 336, y, 300, 28);
    }

    const char* fxIds[] = { "drive", "chorus", "dlyTime", "dlyFb", "dlyMix", "rvSize", "rvMix" };
    for (int i = 0; i < 7; ++i)
        put (fxIds[i], 664 + (i % 4) * 80, 490 + (i / 4) * 76, 72, 76);
}
