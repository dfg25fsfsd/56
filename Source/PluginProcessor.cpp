#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

SynthProcessor::SynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

AudioProcessorValueTreeState::ParameterLayout SynthProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto F = [&] (const String& id, const String& name, float lo, float hi, float def, float skew = 1.0f, const String& unit = {})
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                     NormalisableRange<float> (lo, hi, 0.0f, skew), def,
                     AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto I = [&] (const String& id, const String& name, int lo, int hi, int def)
    {
        p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def));
    };
    auto C = [&] (const String& id, const String& name, const StringArray& items, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    StringArray tn;
    for (int i = 0; i < WaveTables::kTables; ++i) tn.add (WaveTables::tableName (i));

    for (int o = 0; o < 2; ++o)
    {
        const String x = o == 0 ? "a" : "b", N = o == 0 ? "A " : "B ";
        C (x + "Table", N + "Table", tn, o);
        F (x + "Pos", N + "Position", 0.0f, 1.0f, 0.0f);
        F (x + "Level", N + "Level", 0.0f, 1.0f, o == 0 ? 0.8f : 0.0f);
        I (x + "Oct", N + "Octave", -3, 3, 0);
        I (x + "Semi", N + "Semitone", -12, 12, 0);
        F (x + "Fine", N + "Fine", -100.0f, 100.0f, 0.0f, 1.0f, "ct");
        I (x + "Uni", N + "Unison", 1, 7, o == 0 ? 3 : 1);
        F (x + "Detune", N + "Detune", 0.0f, 1.0f, o == 0 ? 0.15f : 0.1f);
        F (x + "Spread", N + "Stereo", 0.0f, 1.0f, 0.6f);
    }

    F ("subLevel", "Sub Level", 0.0f, 1.0f, 0.0f);
    C ("subWave", "Sub Wave", { "Sine", "Square" }, 0);
    F ("noiseLevel", "Noise", 0.0f, 1.0f, 0.0f);

    C ("fType", "Filter Type", { "LP 12", "LP 24", "HP 12", "BP 12", "Notch" }, 1);
    F ("cutoff", "Cutoff", 20.0f, 20000.0f, 12000.0f, 0.3f, "Hz");
    F ("res", "Resonance", 0.0f, 1.0f, 0.1f);
    F ("fEnv", "Filter Env", -1.0f, 1.0f, 0.0f);

    for (int e = 1; e <= 2; ++e)
    {
        const String x = "e" + String (e), N = "Env " + String (e) + " ";
        F (x + "a", N + "Attack",  0.001f, 8.0f, 0.005f, 0.35f, "s");
        F (x + "d", N + "Decay",   0.001f, 8.0f, 0.4f,   0.35f, "s");
        F (x + "s", N + "Sustain", 0.0f,   1.0f, e == 1 ? 0.7f : 0.3f);
        F (x + "r", N + "Release", 0.001f, 8.0f, 0.25f,  0.35f, "s");
    }

    for (int l = 1; l <= 2; ++l)
    {
        F ("l" + String (l) + "rate", "LFO " + String (l) + " Rate", 0.05f, 30.0f, 2.0f, 0.4f, "Hz");
        C ("l" + String (l) + "shape", "LFO " + String (l) + " Shape", { "Sine", "Triangle", "Saw", "Square", "S&H" }, 0);
    }

    for (int m = 1; m <= 4; ++m)
    {
        const String x = "m" + String (m), N = "Mod " + String (m) + " ";
        C (x + "src", N + "Source", { "None", "LFO 1", "LFO 2", "Env 2", "Velocity" }, 0);
        C (x + "dst", N + "Dest", { "Cutoff", "A Pos", "B Pos", "Pitch", "Detune", "Volume" }, 0);
        F (x + "amt", N + "Amount", -1.0f, 1.0f, 0.0f);
    }

    F ("drive",   "Drive",        0.0f, 1.0f, 0.0f);
    F ("chorus",  "Chorus",       0.0f, 1.0f, 0.0f);
    F ("dlyTime", "Delay Time",   10.0f, 1000.0f, 350.0f, 0.5f, "ms");
    F ("dlyFb",   "Delay Feedback", 0.0f, 0.95f, 0.35f);
    F ("dlyMix",  "Delay Mix",    0.0f, 1.0f, 0.0f);
    F ("rvSize",  "Reverb Size",  0.0f, 1.0f, 0.5f);
    F ("rvMix",   "Reverb Mix",   0.0f, 1.0f, 0.0f);
    F ("master",  "Master",       0.0f, 1.0f, 0.7f);

    return { p.begin(), p.end() };
}

bool SynthProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void SynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = std::max (1, samplesPerBlock);

    for (auto& v : voices) v = Voice();
    bend = 0.0f;
    sustainDown = false;

    dsp::ProcessSpec spec { sampleRate, (uint32) maxBlock, 2 };
    chorus.prepare (spec);
    chorus.reset();
    chorus.setCentreDelay (7.0f);
    chorus.setDepth (0.35f);
    chorus.setRate (0.8f);
    chorus.setFeedback (0.0f);

    reverb.setSampleRate (sampleRate);
    reverb.reset();

    for (auto& b : dBuf) b.assign ((size_t) (sampleRate * 1.5) + 8, 0.0f);
    dPos = 0;
}

void SynthProcessor::readParams()
{
    auto gv = [this] (const String& id) { return apvts.getRawParameterValue (id)->load(); };

    for (int o = 0; o < 2; ++o)
    {
        const String x = o == 0 ? "a" : "b";
        auto& op = P.osc[o];
        op.table  = (int) gv (x + "Table");
        op.pos    = gv (x + "Pos");
        op.level  = gv (x + "Level");
        op.tune   = gv (x + "Oct") * 12.0f + gv (x + "Semi") + gv (x + "Fine") * 0.01f;
        op.uni    = (int) gv (x + "Uni");
        op.detune = gv (x + "Detune");
        op.spread = gv (x + "Spread");
    }

    P.subLevel   = gv ("subLevel");
    P.subWave    = (int) gv ("subWave");
    P.noiseLevel = gv ("noiseLevel");
    P.fType  = (int) gv ("fType");
    P.cutoff = gv ("cutoff");
    P.res    = gv ("res");
    P.fEnv   = gv ("fEnv");

    for (int e = 0; e < 2; ++e)
    {
        const String x = "e" + String (e + 1);
        P.env[e].a = gv (x + "a");
        P.env[e].d = gv (x + "d");
        P.env[e].s = gv (x + "s");
        P.env[e].r = gv (x + "r");
    }
    for (int l = 0; l < 2; ++l)
    {
        P.lfoRate[l]  = gv ("l" + String (l + 1) + "rate");
        P.lfoShape[l] = (int) gv ("l" + String (l + 1) + "shape");
    }
    for (int m = 0; m < 4; ++m)
    {
        const String x = "m" + String (m + 1);
        P.modSrc[m] = (int) gv (x + "src");
        P.modDst[m] = (int) gv (x + "dst");
        P.modAmt[m] = gv (x + "amt");
    }

    fx.drive = gv ("drive");     fx.chorus = gv ("chorus");
    fx.dlyTime = gv ("dlyTime"); fx.dlyFb = gv ("dlyFb"); fx.dlyMix = gv ("dlyMix");
    fx.rvSize = gv ("rvSize");   fx.rvMix = gv ("rvMix"); fx.master = gv ("master");
}

void SynthProcessor::noteOn (int note, float vel)
{
    Voice* vs = nullptr;
    for (auto& v : voices)
        if (! v.active) { vs = &v; break; }

    if (vs == nullptr)
    {
        for (auto& v : voices)               // сначала самый старый отпущенный
            if (! v.held && (vs == nullptr || v.age < vs->age)) vs = &v;
        if (vs == nullptr)
            for (auto& v : voices)           // иначе самый старый вообще
                if (vs == nullptr || v.age < vs->age) vs = &v;
    }
    vs->start (note, vel, seedCounter++, ageCounter++);
}

void SynthProcessor::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note)
        {
            if (sustainDown) v.sustained = true;
            else { v.held = false; v.release(); }
        }
}

void SynthProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn())                  noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())            noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& v : voices) { v.held = false; v.sustained = false; v.release(); }
    }
    else if (m.isPitchWheel())         bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
    else if (m.isController() && m.getControllerNumber() == 64)
    {
        sustainDown = m.getControllerValue() >= 64;
        if (! sustainDown)
            for (auto& v : voices)
                if (v.sustained) { v.sustained = false; v.held = false; v.release(); }
    }
}

void SynthProcessor::renderChunk (float* L, float* R, int len)
{
    float lfo[2];
    for (int i = 0; i < 2; ++i)
    {
        float ph = lfoPhase[i], v = 0.0f;
        switch (P.lfoShape[i])
        {
            case 0:  v = std::sin (MathConstants<float>::twoPi * ph); break;
            case 1:  v = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
            case 2:  v = 2.0f * ph - 1.0f; break;
            case 3:  v = ph < 0.5f ? 1.0f : -1.0f; break;
            default: v = lfoSH[i]; break;
        }
        lfo[i] = v;
        ph += P.lfoRate[i] * (float) len / (float) sr;
        if (ph >= 1.0f) { ph -= std::floor (ph); lfoSH[i] = lfoRandom.nextFloat() * 2.0f - 1.0f; }
        lfoPhase[i] = ph;
    }

    for (auto& v : voices)
        if (v.active)
        {
            v.updateControl (P, wt, (float) sr, bend, lfo);
            v.render (len, L, R, P, (float) sr);
        }
}

void SynthProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2) return;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    readParams();

    int pos = 0;
    auto it = midi.begin();
    while (pos < n)
    {
        while (it != midi.end() && (*it).samplePosition <= pos)
        {
            handleMidi ((*it).getMessage());
            ++it;
        }
        const int next = (it != midi.end()) ? std::min ((*it).samplePosition, n) : n;
        const int len = std::max (1, std::min (16, next - pos));
        renderChunk (L + pos, R + pos, len);
        pos += len;
    }

    // ---- эффекты ----
    if (fx.drive > 0.001f)
    {
        const float gain = 1.0f + fx.drive * 12.0f, comp = 1.0f / (1.0f + fx.drive);
        for (int i = 0; i < n; ++i)
        {
            L[i] = std::tanh (L[i] * gain) * comp;
            R[i] = std::tanh (R[i] * gain) * comp;
        }
    }

    if (fx.chorus > 0.001f)
    {
        chorus.setMix (fx.chorus * 0.6f);
        for (int start = 0; start < n; start += maxBlock)
        {
            const int len = std::min (maxBlock, n - start);
            dsp::AudioBlock<float> block (buffer);
            auto sub = block.getSubBlock ((size_t) start, (size_t) len);
            dsp::ProcessContextReplacing<float> ctx (sub);
            chorus.process (ctx);
        }
    }

    if (fx.dlyMix > 0.001f)
    {
        const int size = (int) dBuf[0].size();
        const int dl = jlimit (1, size - 1, (int) (fx.dlyTime * 0.001 * sr));
        const int dr = jlimit (1, size - 1, (int) ((float) dl * 1.33f));
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            const float yL = dBuf[0][(size_t) ((dPos - dl + size) % size)];
            const float yR = dBuf[1][(size_t) ((dPos - dr + size) % size)];
            dBuf[0][(size_t) dPos] = inL + yL * fx.dlyFb;
            dBuf[1][(size_t) dPos] = inR + yR * fx.dlyFb;
            L[i] = inL + yL * fx.dlyMix;
            R[i] = inR + yR * fx.dlyMix;
            dPos = (dPos + 1) % size;
        }
    }

    if (fx.rvMix > 0.001f)
    {
        Reverb::Parameters rp;
        rp.roomSize = fx.rvSize;
        rp.damping = 0.5f;
        rp.wetLevel = fx.rvMix * 0.4f;
        rp.dryLevel = 1.0f - fx.rvMix * 0.3f;
        rp.width = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processStereo (L, R, n);
    }

    for (int i = 0; i < n; ++i)
    {
        L[i] = std::tanh (L[i] * fx.master);
        R[i] = std::tanh (R[i] * fx.master);
    }
}

AudioProcessorEditor* SynthProcessor::createEditor()
{
    return new SynthEditor (*this);
}

void SynthProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SynthProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynthProcessor();
}
