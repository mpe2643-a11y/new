#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

// Vowel axis: 0 = OO, .25 = OH, .5 = AH, .75 = EH, 1 = EE
struct Formants { float f[5], g[5]; };

inline Formants vowelAt (float v, float hum)
{
    static const float F[5][5] = { { 325, 700, 2530, 3300, 4200 }, { 450, 800, 2830, 3400, 4300 },
                                   { 750, 1150, 2600, 3300, 4200 }, { 530, 1750, 2500, 3350, 4400 },
                                   { 290, 2200, 2960, 3500, 4500 } };
    static const float G[5][5] = { { 1.f, .20f, .03f, .02f, .01f }, { 1.f, .35f, .06f, .06f, .02f },
                                   { 1.f, .55f, .12f, .10f, .03f }, { 1.f, .30f, .20f, .10f, .04f },
                                   { 1.f, .14f, .18f, .12f, .05f } };
    static const float MF[5] = { 260, 1100, 2200, 3100, 4000 }, MG[5] = { .9f, .05f, .02f, .008f, .003f };
    const float pos = juce::jlimit (0.f, 1.f, v) * 4.f;
    const int i = juce::jmin (3, (int) pos);
    const float t = pos - (float) i;
    Formants r;
    for (int k = 0; k < 5; ++k)
    {
        const float f = F[i][k] + t * (F[i + 1][k] - F[i][k]);
        const float g = G[i][k] + t * (G[i + 1][k] - G[i][k]);
        r.f[k] = f + hum * (MF[k] - f);
        r.g[k] = g + hum * (MG[k] - g);
    }
    return r;
}

// Trapezoidal state-variable band-pass (stays stable while the formants move)
struct BandPass
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0;
    void set (float freq, float bandwidth, float sr)
    {
        freq = juce::jmin (freq, sr * .45f);
        const float g = std::tan (juce::MathConstants<float>::pi * freq / sr);
        k = bandwidth / freq;
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    float tick (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return v1 * k;
    }
    void reset() { ic1 = ic2 = 0; }
};

struct VoiceSettings
{
    float vowel = .5f, hum = 0, vibDepth = .25f, vibRate = 5.5f, glide = .08f,
          head = 0, breath = .1f, bend = 0, tune = 0;
};

struct Voice
{
    static constexpr int controlRate = 16;

    int note = -1;
    bool held = false, pedalHeld = false;
    juce::uint64 age = 0;
    float velocity = 0, pitch = 60, phase = 0, vibPhase = 0, tilt = 0, age_s = 0, sr = 44100;
    int counter = 0;
    Formants now {};
    std::array<BandPass, 5> filters;
    juce::ADSR env;
    juce::Random rng;

    void prepare (double rate) { sr = (float) rate; env.setSampleRate (rate); kill(); }
    bool active() const { return env.isActive(); }
    void kill() { env.reset(); note = -1; held = pedalHeld = false; for (auto& f : filters) f.reset(); tilt = 0; }

    void start (int n, float vel, float fromPitch, bool legato, const VoiceSettings& s)
    {
        const bool wasSilent = ! active();
        note = n; velocity = vel; held = true; pedalHeld = false; age_s = legato ? age_s : 0;
        if (fromPitch >= 0) pitch = fromPitch; else if (! legato) pitch = (float) n;
        if (wasSilent) { now = vowelAt (s.vowel, s.hum); counter = 0; }
        if (! legato) env.noteOn();
    }

    void stop() { held = pedalHeld = false; env.noteOff(); }

    float render (const VoiceSettings& s)
    {
        const float glideCoef = s.glide < .001f ? 1.f : 1.f - std::exp (-1.f / (s.glide * .35f * sr));
        pitch += ((float) note - pitch) * glideCoef;
        age_s += 1.f / sr;

        vibPhase += s.vibRate / sr; vibPhase -= std::floor (vibPhase);
        const float vibFade = juce::jlimit (0.f, 1.f, (age_s - .15f) * 2.5f);
        const float vib = std::sin (vibPhase * juce::MathConstants<float>::twoPi) * s.vibDepth * vibFade;

        const float hz = 440.f * std::pow (2.f, (pitch + vib + s.bend + s.tune - 69.f) / 12.f);
        const float dt = juce::jmin (.45f, hz / sr);
        phase += dt; phase -= std::floor (phase);

        // band-limited saw, softened into a glottal-like pulse
        float saw = 2.f * phase - 1.f;
        if (phase < dt)           { const float t = phase / dt;         saw -= t + t - t * t - 1.f; }
        else if (phase > 1 - dt)  { const float t = (phase - 1.f) / dt; saw -= t * t + t + t + 1.f; }
        tilt += (saw - tilt) * juce::jmin (1.f, 6000.f / sr);
        const float src = tilt + (rng.nextFloat() * 2.f - 1.f) * s.breath * .5f;

        if (counter-- <= 0)
        {
            counter = controlRate - 1;
            const Formants target = vowelAt (s.vowel, s.hum);
            const float size = std::pow (2.f, -s.head * .45f);   // bigger head = lower formants
            static const float bw[5] = { 80, 100, 140, 200, 260 };
            for (int i = 0; i < 5; ++i)
            {
                now.f[i] += (target.f[i] - now.f[i]) * .08f;
                now.g[i] += (target.g[i] - now.g[i]) * .08f;
                float f = now.f[i] * size;
                if (i == 0) f = juce::jmax (f, hz);              // keep high notes loud
                filters[(size_t) i].set (f, bw[i], sr);
            }
        }

        float out = 0;
        for (int i = 0; i < 5; ++i) out += filters[(size_t) i].tick (src) * now.g[i];
        return out * env.getNextSample() * (.4f + .6f * velocity);
    }
};
