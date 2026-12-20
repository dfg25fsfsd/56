#pragma once
#include "WaveTables.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

struct OscParams { int table = 0, uni = 1; float pos = 0, level = 0, tune = 0, detune = 0, spread = 0; };
struct EnvParams { float a = 0.005f, d = 0.3f, s = 0.7f, r = 0.2f; };

struct SynthParams
{
    OscParams osc[2];
    float subLevel = 0, noiseLevel = 0, cutoff = 10000, res = 0, fEnv = 0;
    int subWave = 0, fType = 1;
    EnvParams env[2];
    int modSrc[4] = {}, modDst[4] = {};
    float modAmt[4] = {};
    float lfoRate[2] = { 2.0f, 2.0f };
    int lfoShape[2] = {};
};

inline float rand01 (uint32_t& s)
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return (float) (s & 0xFFFFFF) / 16777216.0f;
}

struct Envelope
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0.0f;

    void noteOn()  { stage = Attack; }
    void noteOff() { if (stage != Idle) stage = Release; }

    float next (const EnvParams& p, float sr)
    {
        switch (stage)
        {
            case Attack:
                level += 1.0f / (std::max (p.a, 0.0005f) * sr);
                if (level >= 1.0f) { level = 1.0f; stage = Decay; }
                break;
            case Decay:
            {
                const float c = 1.0f - std::exp (-4.0f / (std::max (p.d, 0.001f) * sr));
                level += (p.s - level) * c;
                if (std::abs (level - p.s) < 1.0e-4f) { level = p.s; stage = Sustain; }
                break;
            }
            case Sustain:
                level = p.s;
                break;
            case Release:
            {
                const float c = 1.0f - std::exp (-4.0f / (std::max (p.r, 0.001f) * sr));
                level -= level * c;
                if (level < 1.0e-4f) { level = 0.0f; stage = Idle; }
                break;
            }
            default: break;
        }
        return level;
    }
};

struct Voice
{
    static constexpr int maxUni = 7;

    bool active = false, held = false, sustained = false;
    int note = -1;
    float vel = 0.0f;
    uint32_t age = 0, rng = 12345;

    Envelope env[2];
    float phase[2][maxUni] = {}, inc[2][maxUni] = {}, gl[2][maxUni] = {}, gr[2][maxUni] = {};
    const float* fa[2] = { nullptr, nullptr };
    const float* fb[2] = { nullptr, nullptr };
    float ft[2] = {};
    int uni[2] = { 1, 1 };

    float subPhase = 0, subInc = 0, subGain = 0, noiseGain = 0;
    float g = 0, a1 = 0, a2 = 0, a3 = 0, fk = 1, env2Val = 0;
    float s1[2][2] = {}, s2[2][2] = {};

    void start (int n, float v, uint32_t seed, uint32_t ageStamp)
    {
        note = n; vel = v; age = ageStamp;
        rng = seed * 2654435761u + 12345u;
        if (rng == 0) rng = 1;
        active = held = true;
        sustained = false;
        env[0].noteOn();
        env[1].noteOn();
        env[1].level = 0.0f;
        env2Val = 0.0f;
        for (int o = 0; o < 2; ++o)
            for (int u = 0; u < maxUni; ++u)
                phase[o][u] = rand01 (rng);
        subPhase = 0.0f;
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 2; ++s) { s1[c][s] = 0.0f; s2[c][s] = 0.0f; }
    }

    void release()
    {
        env[0].noteOff();
        env[1].noteOff();
    }

    // вызывается каждые ~16 сэмплов
    void updateControl (const SynthParams& P, const WaveTables& wt, float sr, float bend, const float* lfo)
    {
        float mod[6] = { 0, 0, 0, 0, 0, 0 };
        for (int s = 0; s < 4; ++s)
        {
            float src = 0.0f;
            switch (P.modSrc[s])
            {
                case 1: src = lfo[0]; break;
                case 2: src = lfo[1]; break;
                case 3: src = env2Val; break;
                case 4: src = vel; break;
                default: break;
            }
            mod[P.modDst[s]] += src * P.modAmt[s];
        }

        const float baseF = 440.0f * std::exp2 (((float) note - 69.0f + bend + mod[3] * 12.0f) / 12.0f);
        const float vol = std::max (0.0f, 1.0f + mod[5]);

        for (int o = 0; o < 2; ++o)
        {
            const OscParams& op = P.osc[o];
            const int U = std::max (1, std::min (op.uni, maxUni));
            uni[o] = U;

            const float det = std::min (1.0f, std::max (0.0f, op.detune + mod[4]));
            const float pos = std::min (1.0f, std::max (0.0f, op.pos + (o == 0 ? mod[1] : mod[2])));
            const float maxCents = det * 100.0f;
            const float f0 = baseF * std::exp2 (op.tune / 12.0f);
            const int lvl = WaveTables::levelForFreq (f0 * std::exp2 (maxCents / 1200.0f));

            const float fp = pos * (float) (WaveTables::kFrames - 1);
            const int i0 = std::min ((int) fp, WaveTables::kFrames - 1);
            const int i1 = std::min (i0 + 1, WaveTables::kFrames - 1);
            fa[o] = wt.frame (op.table, lvl, i0);
            fb[o] = wt.frame (op.table, lvl, i1);
            ft[o] = fp - (float) i0;

            const float norm = 1.0f / std::sqrt ((float) U);
            for (int u = 0; u < U; ++u)
            {
                const float off = U > 1 ? -1.0f + 2.0f * (float) u / (float) (U - 1) : 0.0f;
                const float fu = f0 * std::exp2 (off * maxCents / 1200.0f);
                inc[o][u] = std::min (0.49f, fu / sr);
                const float ang = (off * op.spread + 1.0f) * 0.78539816f;
                gl[o][u] = std::cos (ang) * norm * op.level * vol;
                gr[o][u] = std::sin (ang) * norm * op.level * vol;
            }
        }

        subInc = baseF * 0.5f / sr;
        subGain = P.subLevel * 0.5f * vol;
        noiseGain = P.noiseLevel * 0.5f * vol;

        const float octs = mod[0] * 5.0f + P.fEnv * env2Val * 5.0f;
        const float fc = std::min (std::min (20000.0f, 0.45f * sr), std::max (20.0f, P.cutoff * std::exp2 (octs)));
        g = std::tan (3.14159265f * fc / sr);
        const float Q = 0.5f + 19.5f * P.res * P.res;
        fk = 1.0f / Q;
        a1 = 1.0f / (1.0f + g * (g + fk));
        a2 = g * a1;
        a3 = g * a2;
    }

    inline float svf (float x, float& st1, float& st2, int mode) const
    {
        const float v3 = x - st2;
        const float v1 = a1 * st1 + a2 * v3;
        const float v2 = st2 + a2 * st1 + a3 * v3;
        st1 = 2.0f * v1 - st1;
        st2 = 2.0f * v2 - st2;
        switch (mode)
        {
            case 0:  return v2;                    // low pass
            case 1:  return x - fk * v1 - v2;      // high pass
            case 2:  return fk * v1;               // band pass
            default: return x - fk * v1;           // notch
        }
    }

    inline float filt (int ch, float x, int type)
    {
        switch (type)
        {
            case 0:  return svf (x, s1[ch][0], s2[ch][0], 0);
            case 1:  return svf (svf (x, s1[ch][0], s2[ch][0], 0), s1[ch][1], s2[ch][1], 0);
            case 2:  return svf (x, s1[ch][0], s2[ch][0], 1);
            case 3:  return svf (x, s1[ch][0], s2[ch][0], 2);
            default: return svf (x, s1[ch][0], s2[ch][0], 3);
        }
    }

    void render (int n, float* outL, float* outR, const SynthParams& P, float sr)
    {
        const int size = WaveTables::kSize;

        for (int i = 0; i < n; ++i)
        {
            const float ae = env[0].next (P.env[0], sr);
            env2Val = env[1].next (P.env[1], sr);
            if (env[0].stage == Envelope::Idle) { active = false; return; }

            float L = 0.0f, R = 0.0f;

            for (int o = 0; o < 2; ++o)
            {
                if (P.osc[o].level <= 0.0f) continue;
                for (int u = 0; u < uni[o]; ++u)
                {
                    float ph = phase[o][u];
                    const float ip = ph * (float) size;
                    const int j = std::min ((int) ip, size - 1);
                    const float fr = ip - (float) j;
                    const float sa = fa[o][j] + (fa[o][j + 1] - fa[o][j]) * fr;
                    const float sb = fb[o][j] + (fb[o][j + 1] - fb[o][j]) * fr;
                    const float s = sa + (sb - sa) * ft[o];
                    L += s * gl[o][u];
                    R += s * gr[o][u];
                    ph += inc[o][u];
                    if (ph >= 1.0f) ph -= 1.0f;
                    phase[o][u] = ph;
                }
            }

            if (subGain > 0.0f)
            {
                float s = std::sin (6.2831853f * subPhase);
                if (P.subWave == 1) s = std::tanh (4.0f * s) * 0.8f;
                L += s * subGain;
                R += s * subGain;
                subPhase += subInc;
                if (subPhase >= 1.0f) subPhase -= 1.0f;
            }

            if (noiseGain > 0.0f)
            {
                const float nz = (rand01 (rng) * 2.0f - 1.0f) * noiseGain;
                L += nz;
                R += nz;
            }

            L = filt (0, L, P.fType);
            R = filt (1, R, P.fType);

            const float gain = ae * (0.25f + 0.75f * vel);
            outL[i] += L * gain;
            outR[i] += R * gain;
        }
    }
};
