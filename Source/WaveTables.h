#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Банк волновых таблиц: kTables таблиц, в каждой kFrames кадров (позиция "Pos"),
// для каждого кадра kLevels версий с ограничением гармоник (против алиасинга).
class WaveTables
{
public:
    static constexpr int kTables = 5, kLevels = 10, kFrames = 32, kSize = 2048;
    static constexpr float kBaseFreq = 40.0f;

    static const char* tableName (int i)
    {
        static const char* n[kTables] = { "Basic Shapes", "Sweep", "PWM", "Vocal", "Digital" };
        return n[i];
    }

    WaveTables() { generate(); }

    const float* frame (int t, int l, int f) const
    {
        return data.data() + (((size_t) t * kLevels + (size_t) l) * kFrames + (size_t) f) * (kSize + 1);
    }

    static int levelForFreq (float f)
    {
        if (f <= kBaseFreq) return 0;
        return std::min ((int) std::floor (std::log2 (f / kBaseFreq)), kLevels - 1);
    }

private:
    std::vector<float> data;

    float* frameW (int t, int l, int f)
    {
        return data.data() + (((size_t) t * kLevels + (size_t) l) * kFrames + (size_t) f) * (kSize + 1);
    }

    static float hash01 (uint32_t k, uint32_t seed)
    {
        uint32_t x = k * 374761393u + seed * 668265263u;
        x = (x ^ (x >> 13)) * 1274126177u;
        x ^= x >> 16;
        return (float) (x & 0xFFFFFF) / 16777216.0f;
    }

    static float basicShape (int w, int k)
    {
        const float pi = 3.14159265f, kf = (float) k;
        switch (w)
        {
            case 0:  return k == 1 ? 1.0f : 0.0f;
            case 1:  return (k & 1) ? ((((k - 1) / 2) & 1) ? -1.0f : 1.0f) * 8.0f / (pi * pi) / (kf * kf) : 0.0f;
            case 2:  return 2.0f / (pi * kf);
            default: return (k & 1) ? 4.0f / (pi * kf) : 0.0f;
        }
    }

    static void harmonics (int table, float m, int maxH, float* amp, float* ph)
    {
        const float pi = 3.14159265f;
        static const float F[5][3] = { { 8, 12, 26 }, { 5, 22, 28 }, { 3, 24, 30 }, { 5, 9, 26 }, { 3, 7, 25 } };

        for (int k = 1; k <= maxH; ++k)
        {
            const float kf = (float) k;
            float a = 0.0f, p = 0.0f;

            switch (table)
            {
                case 0:
                {
                    const float sh = m * 3.0f;
                    const int s = std::min ((int) sh, 2);
                    const float t = sh - (float) s;
                    a = basicShape (s, k) * (1.0f - t) + basicShape (s + 1, k) * t;
                    break;
                }
                case 1:
                {
                    const float c = 1.0f + m * 30.0f, w = 1.5f + m * 2.0f;
                    a = (1.0f / kf) * (0.15f + 3.0f * std::exp (-((kf - c) * (kf - c)) / (2.0f * w * w)));
                    break;
                }
                case 2:
                {
                    const float d = 0.5f - 0.45f * m;
                    a = 2.0f / (pi * kf) * std::sin (pi * kf * d);
                    p = pi * 0.5f - pi * kf * d;
                    break;
                }
                case 3:
                {
                    const float v = m * 4.0f;
                    const int i = std::min ((int) v, 3);
                    const float t = v - (float) i;
                    a = 0.12f / kf;
                    for (int j = 0; j < 3; ++j)
                    {
                        const float c = F[i][j] * (1.0f - t) + F[i + 1][j] * t;
                        const float w = 1.5f + 0.5f * (float) j;
                        const float g = j == 0 ? 1.0f : (j == 1 ? 0.6f : 0.35f);
                        a += g * std::exp (-((kf - c) * (kf - c)) / (2.0f * w * w));
                    }
                    break;
                }
                default:
                {
                    const float v = m * 3.0f;
                    const int s = std::min ((int) v, 2);
                    const float t = v - (float) s;
                    const float rr = hash01 ((uint32_t) k, (uint32_t) s + 1) * (1.0f - t)
                                   + hash01 ((uint32_t) k, (uint32_t) s + 2) * t;
                    a = std::pow (1.0f / kf, 0.85f) * (0.15f + 0.85f * rr * rr);
                    p = 2.0f * pi * hash01 ((uint32_t) k, 99);
                    break;
                }
            }
            amp[k] = a;
            ph[k] = p;
        }
    }

    void generate()
    {
        data.assign ((size_t) kTables * kLevels * kFrames * (kSize + 1), 0.0f);

        std::vector<float> sine ((size_t) kSize);
        for (int i = 0; i < kSize; ++i)
            sine[(size_t) i] = std::sin (6.2831853f * (float) i / (float) kSize);

        std::vector<float> amp ((size_t) kSize), ph ((size_t) kSize);

        for (int t = 0; t < kTables; ++t)
            for (int f = 0; f < kFrames; ++f)
            {
                const float m = (float) f / (float) (kFrames - 1);
                float gain = 1.0f;

                for (int l = 0; l < kLevels; ++l)
                {
                    const int maxH = std::max (1, std::min (1000, (int) (22050.0 / (kBaseFreq * std::pow (2.0, l + 1)))));
                    harmonics (t, m, maxH, amp.data(), ph.data());

                    float* out = frameW (t, l, f);
                    for (int h = 1; h <= maxH; ++h)
                    {
                        const float a = amp[(size_t) h];
                        if (a == 0.0f) continue;
                        int idx = (int) std::lround (ph[(size_t) h] / 6.2831853f * (float) kSize);
                        idx = ((idx % kSize) + kSize) % kSize;
                        for (int n = 0; n < kSize; ++n)
                        {
                            out[n] += a * sine[(size_t) idx];
                            idx = (idx + h) & (kSize - 1);
                        }
                    }

                    if (l == 0)
                    {
                        float peak = 0.0f;
                        for (int n = 0; n < kSize; ++n) peak = std::max (peak, std::abs (out[n]));
                        gain = peak > 1.0e-6f ? 0.9f / peak : 1.0f;
                    }
                    for (int n = 0; n < kSize; ++n) out[n] *= gain;
                    out[kSize] = out[0];
                }
            }
    }
};
