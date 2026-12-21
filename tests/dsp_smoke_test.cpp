#include "../Source/SeleneDSP.h"
#include "../Source/Presets.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{

constexpr double kSampleRate = 48000.0;
constexpr int kBlockSize = 256;

struct Stats
{
    double rms = 0.0;
    double peak = 0.0;
    double dc = 0.0;
    int nonFinite = 0;
};

Stats measureBuffer(const std::vector<float>& l, const std::vector<float>& r, size_t start = 0, size_t end = 0)
{
    Stats s;
    const size_t nEnd = (end == 0 || end > l.size()) ? l.size() : end;
    if (nEnd <= start)
        return s;

    double sumSq = 0.0;
    double sumDc = 0.0;
    const size_t count = nEnd - start;

    for (size_t i = start; i < nEnd; ++i)
    {
        const float sl = l[i];
        const float sr = r[i];
        if (!std::isfinite(sl) || !std::isfinite(sr))
        {
            s.nonFinite++;
            continue;
        }
        sumSq += static_cast<double>(sl) * sl + static_cast<double>(sr) * sr;
        sumDc += static_cast<double>(sl) + static_cast<double>(sr);
        s.peak = std::max(s.peak, static_cast<double>(std::max(std::abs(sl), std::abs(sr))));
    }

    s.rms = std::sqrt(sumSq / (2.0 * static_cast<double>(count)));
    s.dc = sumDc / (2.0 * static_cast<double>(count));
    return s;
}

void processInBlocks(Selene::SeleneDSP& dsp, std::vector<float>& l, std::vector<float>& r)
{
    const size_t total = l.size();
    for (size_t pos = 0; pos < total; pos += static_cast<size_t>(kBlockSize))
    {
        const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(kBlockSize), total - pos));
        dsp.processBlock(l.data() + pos, r.data() + pos, n);
    }
}

Selene::Params presetToParams(const Selene::Preset& pr)
{
    Selene::Params p;
    p.decaySec = pr.decaySec;
    p.dampHz = pr.dampHz;
    p.preDelayMs = pr.preDelayMs;
    p.sway = pr.swayPct * 0.01f;
    p.eclipseMode = static_cast<Selene::EclipseMode>(pr.eclipseMode);
    p.eclipseAmount = pr.eclipsePct * 0.01f;
    p.tide = pr.tidePct * 0.01f;
    p.varnish = pr.varnishPct * 0.01f;
    p.freeze = pr.freeze;
    p.mix = pr.mixPct * 0.01f;
    p.outputDb = pr.outputDb;
    p.bypass = false;
    return p;
}

// Simple plucked guitar-like voice for preview & test material
float darkGuitarPluck(double tSec, double noteStart, double freqHz, double durSec, double brightness)
{
    const double dt = tSec - noteStart;
    if (dt < 0.0 || dt > durSec)
        return 0.0f;

    const double env = (1.0 - std::exp(-dt * 420.0)) * std::exp(-dt * 3.4);
    const double h1 = std::sin(2.0 * 3.14159265358979323846 * freqHz * dt);
    const double h2 = 0.45 * std::exp(-dt * 4.5) * std::sin(2.0 * 3.14159265358979323846 * freqHz * 2.0 * dt + 0.3);
    const double h3 = 0.24 * brightness * std::exp(-dt * 7.0) * std::sin(2.0 * 3.14159265358979323846 * freqHz * 3.0 * dt + 0.8);
    const double h4 = 0.14 * brightness * std::exp(-dt * 11.0) * std::sin(2.0 * 3.14159265358979323846 * freqHz * 4.0 * dt + 1.1);
    const double raw = (h1 + h2 + h3 + h4) * env;
    return static_cast<float>(std::tanh(raw * 1.15) * 0.36);
}

void writeStereoWav16(const std::string& path, const std::vector<float>& left, const std::vector<float>& right, int sr)
{
    const uint32_t numFrames = static_cast<uint32_t>(std::min(left.size(), right.size()));
    const uint16_t numChannels = 2;
    const uint16_t bitsPerSample = 16;
    const uint32_t byteRate = static_cast<uint32_t>(sr) * numChannels * (bitsPerSample / 8);
    const uint16_t blockAlign = numChannels * (bitsPerSample / 8);
    const uint32_t dataBytes = numFrames * blockAlign;
    const uint32_t riffSize = 36 + dataBytes;

    std::ofstream out(path, std::ios::binary);
    if (!out)
    {
        std::cerr << "Failed to open WAV output path: " << path << "\n";
        std::exit(1);
    }

    auto writeU32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    auto writeU16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };

    out.write("RIFF", 4);
    writeU32(riffSize);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    writeU32(16);
    writeU16(1); // PCM
    writeU16(numChannels);
    writeU32(static_cast<uint32_t>(sr));
    writeU32(byteRate);
    writeU16(blockAlign);
    writeU16(bitsPerSample);
    out.write("data", 4);
    writeU32(dataBytes);

    for (uint32_t i = 0; i < numFrames; ++i)
    {
        const float sl = std::clamp(left[i], -0.999f, 0.999f);
        const float srS = std::clamp(right[i], -0.999f, 0.999f);
        const int16_t il = static_cast<int16_t>(std::lrint(sl * 32767.0f));
        const int16_t ir = static_cast<int16_t>(std::lrint(srS * 32767.0f));
        out.write(reinterpret_cast<const char*>(&il), 2);
        out.write(reinterpret_cast<const char*>(&ir), 2);
    }
}

void renderPreviewWav(const std::string& wavPath)
{
    constexpr double kDurSec = 12.0;
    const size_t totalSamples = static_cast<size_t>(kSampleRate * kDurSec);
    std::vector<float> dryL(totalSamples, 0.0f);
    std::vector<float> dryR(totalSamples, 0.0f);

    // Moody D minor / dark arpeggio + power chord pulses repeated across 4 x 3-second phrases
    struct Note { double t; double f; double dur; float pan; };
    const std::vector<Note> phrase = {
        { 0.00, 146.83, 1.35, -0.25f }, // D3
        { 0.28, 220.00, 1.10,  0.22f }, // A3
        { 0.56, 261.63, 1.10, -0.18f }, // C4
        { 0.84, 329.63, 1.15,  0.28f }, // E4
        { 1.15, 174.61, 1.25, -0.20f }, // F3
        { 1.15, 261.63, 1.25,  0.20f }, // C4
        { 1.48, 293.66, 1.05,  0.15f }, // D4
        { 1.78, 130.81, 1.10, -0.22f }, // C3
        { 1.78, 196.00, 1.10,  0.22f }, // G3
    };

    for (size_t i = 0; i < totalSamples; ++i)
    {
        const double t = static_cast<double>(i) / kSampleRate;
        const int seg = static_cast<int>(t / 3.0);
        const double segT = t - static_cast<double>(seg) * 3.0;

        // In the last segment (9-12s), stop playing new notes after 1.15s so Lunar Freeze suspends the chord!
        float sL = 0.0f;
        float sR = 0.0f;
        for (const auto& note : phrase)
        {
            if (seg == 3 && note.t > 0.90)
                continue;
            const float v = darkGuitarPluck(segT, note.t, note.f, note.dur, 0.85);
            const float gL = 0.5f * (1.0f - note.pan);
            const float gR = 0.5f * (1.0f + note.pan);
            sL += v * gL * 1.4f;
            sR += v * gR * 1.4f;
        }
        dryL[i] = std::tanh(sL);
        dryR[i] = std::tanh(sR);
    }

    std::vector<float> outL = dryL;
    std::vector<float> outR = dryR;

    Selene::SeleneDSP dsp;
    dsp.prepare(kSampleRate, kBlockSize);

    for (size_t pos = 0; pos < totalSamples; pos += static_cast<size_t>(kBlockSize))
    {
        const double t = static_cast<double>(pos) / kSampleRate;
        Selene::Params p;
        if (t < 3.0)
        {
            // 0-3s: Dry
            p.mix = 0.0f;
            p.bypass = true;
        }
        else if (t < 6.0)
        {
            // 3-6s: Moonlit Cavern + Tide
            p = presetToParams(Selene::kFactoryPresets[0]);
            p.tide = 0.68f;
            p.mix = 0.54f;
        }
        else if (t < 9.0)
        {
            // 6-9s: Bloodmoon Sway
            p = presetToParams(Selene::kFactoryPresets[1]);
            p.sway = 0.92f;
            p.mix = 0.64f;
        }
        else
        {
            // 9-12s: Sub-Ocean Eclipse + Lunar Freeze at 10.2s
            p = presetToParams(Selene::kFactoryPresets[4]);
            p.mix = 0.68f;
            p.freeze = (t >= 10.2);
        }

        dsp.setParams(p);
        const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(kBlockSize), totalSamples - pos));
        dsp.processBlock(outL.data() + pos, outR.data() + pos, n);
    }

    // Gentle 20 ms fade out at the very end to prevent end-of-file click
    const size_t fadeLen = static_cast<size_t>(kSampleRate * 0.04);
    for (size_t i = 0; i < fadeLen && i < totalSamples; ++i)
    {
        const float g = static_cast<float>(fadeLen - i) / static_cast<float>(fadeLen);
        outL[totalSamples - 1 - i] *= (1.0f - g);
        outR[totalSamples - 1 - i] *= (1.0f - g);
    }

    writeStereoWav16(wavPath, outL, outR, static_cast<int>(kSampleRate));
    std::cout << "Rendered 12s 48kHz stereo preview WAV: " << wavPath << "\n";
}

} // namespace

int main(int argc, char** argv)
{
    std::cout << std::fixed << std::setprecision(6);
    std::cout << "=== Selene. DSP Smoke Test ===\n";

    // 1. All 8 factory presets + all 4 Eclipse modes: finite, bounded, negligible DC
    for (size_t i = 0; i < Selene::kFactoryPresets.size(); ++i)
    {
        const auto& preset = Selene::kFactoryPresets[i];
        Selene::SeleneDSP dsp;
        dsp.setParams(presetToParams(preset));
        dsp.prepare(kSampleRate, kBlockSize);

        const size_t len = static_cast<size_t>(kSampleRate * 2.5);
        std::vector<float> l(len, 0.0f), r(len, 0.0f);
        for (size_t n = 0; n < len; ++n)
        {
            const double t = static_cast<double>(n) / kSampleRate;
            const float pluck = darkGuitarPluck(t, 0.05, 146.83, 0.9, 0.9)
                              + darkGuitarPluck(t, 0.45, 220.00, 0.9, 0.9);
            l[n] = pluck;
            r[n] = pluck * 0.92f;
        }

        processInBlocks(dsp, l, r);
        const Stats st = measureBuffer(l, r);

        std::cout << "Preset [" << i << "] " << preset.name
                  << " | RMS=" << st.rms
                  << " | Peak=" << st.peak
                  << " | DC=" << st.dc << "\n";

        if (st.nonFinite != 0 || st.peak > 2.0 || std::abs(st.dc) > 0.002 || st.rms < 0.005)
        {
            std::cerr << "FAIL: Preset stability/bounds failed for " << preset.name << "\n";
            return 1;
        }
    }

    // 2. Tide transient ducking verification
    {
        const size_t len = static_cast<size_t>(kSampleRate * 2.5);
        auto runTideCase = [&](float tideAmt, float& outBurstRms, float& outBloomRms, float& outBloomMeter)
        {
            Selene::SeleneDSP dsp;
            Selene::Params p;
            p.decaySec = 8.0f;
            p.dampHz = 4500.0f;
            p.preDelayMs = 10.0f;
            p.sway = 0.2f;
            p.tide = tideAmt;
            p.mix = 1.0f; // wet only to isolate Tide ducking on wet return
            dsp.setParams(p);
            dsp.prepare(kSampleRate, kBlockSize);

            std::vector<float> l(len, 0.0f), r(len, 0.0f);
            for (size_t n = 0; n < len; ++n)
            {
                const double t = static_cast<double>(n) / kSampleRate;
                // Initial chord (0..0.5s) to fill cavern, then loud transient burst (1.0..1.35s)
                if (t < 0.5)
                {
                    const float s = 0.45f * static_cast<float>(std::sin(2.0 * 3.14159265 * 220.0 * t));
                    l[n] = s;
                    r[n] = s;
                }
                else if (t >= 1.0 && t < 1.35)
                {
                    const float s = 0.90f * static_cast<float>(std::sin(2.0 * 3.14159265 * 440.0 * t));
                    l[n] = s;
                    r[n] = s;
                }
            }

            processInBlocks(dsp, l, r);
            // Measure during the transient burst (1.05..1.30s) and during bloom after (1.75..2.10s)
            const Stats burstSt = measureBuffer(l, r, static_cast<size_t>(kSampleRate * 1.05),
                                                      static_cast<size_t>(kSampleRate * 1.30));
            const Stats bloomSt = measureBuffer(l, r, static_cast<size_t>(kSampleRate * 1.75),
                                                      static_cast<size_t>(kSampleRate * 2.10));
            outBurstRms = static_cast<float>(burstSt.rms);
            outBloomRms = static_cast<float>(bloomSt.rms);
            outBloomMeter = dsp.getTideBloom();
        };

        float burstNoTide = 0.0f, bloomNoTide = 0.0f, meterNoTide = 0.0f;
        float burstTide = 0.0f, bloomTide = 0.0f, meterTide = 0.0f;
        runTideCase(0.0f, burstNoTide, bloomNoTide, meterNoTide);
        runTideCase(0.95f, burstTide, bloomTide, meterTide);

        const double duckDb = 20.0 * std::log10(std::max(1e-6, static_cast<double>(burstTide)) / std::max(1e-6, static_cast<double>(burstNoTide)));
        const double bloomRatio = static_cast<double>(bloomTide) / std::max(1e-6, static_cast<double>(burstTide));
        std::cout << "Tide Ducking | burstNoTide=" << burstNoTide
                  << " | burstTide=" << burstTide
                  << " (" << duckDb << " dB)"
                  << " | bloomTide=" << bloomTide
                  << " (bloom/burst=" << bloomRatio << "x)"
                  << " | bloomMeter=" << meterTide << "\n";

        if (duckDb > -6.0 || bloomTide <= burstTide * 1.4f)
        {
            std::cerr << "FAIL: Tide ducking/bloom did not meet threshold\n";
            return 1;
        }
    }

    // 3. Sway: bit-exact dry at Mix=0%, measurable wet trail modulation at Mix=100%
    {
        const size_t len = static_cast<size_t>(kSampleRate * 2.0);
        std::vector<float> dryL(len), dryR(len);
        for (size_t n = 0; n < len; ++n)
        {
            const double t = static_cast<double>(n) / kSampleRate;
            dryL[n] = 0.4f * static_cast<float>(std::sin(2.0 * 3.14159265 * 330.0 * t));
            dryR[n] = 0.4f * static_cast<float>(std::sin(2.0 * 3.14159265 * 330.0 * t + 0.4));
        }

        // Mix = 0% with Sway = 100% must be bit-exact dry
        {
            Selene::SeleneDSP dsp;
            Selene::Params p;
            p.sway = 1.0f;
            p.mix = 0.0f;
            p.outputDb = 0.0f;
            dsp.setParams(p);
            dsp.prepare(kSampleRate, kBlockSize);

            std::vector<float> l = dryL, r = dryR;
            processInBlocks(dsp, l, r);
            float maxDiff = 0.0f;
            for (size_t n = 0; n < len; ++n)
                maxDiff = std::max({ maxDiff, std::abs(l[n] - dryL[n]), std::abs(r[n] - dryR[n]) });

            std::cout << "Sway Mix=0% Dry Isolation | maxDiff=" << maxDiff << "\n";
            if (maxDiff > 1e-6f)
            {
                std::cerr << "FAIL: Mix=0% with Sway=100% touched dry signal!\n";
                return 1;
            }
        }

        // Mix = 100%: Sway=0% vs Sway=90% produces strong wet trail modulation difference
        auto runWet = [&](float swayAmt)
        {
            Selene::SeleneDSP dsp;
            Selene::Params p;
            p.decaySec = 6.0f;
            p.sway = swayAmt;
            p.mix = 1.0f;
            dsp.setParams(p);
            dsp.prepare(kSampleRate, kBlockSize);
            std::vector<float> l = dryL, r = dryR;
            processInBlocks(dsp, l, r);
            return l;
        };

        const auto wet0 = runWet(0.0f);
        const auto wet90 = runWet(0.90f);
        double diffSq = 0.0;
        const size_t start = static_cast<size_t>(kSampleRate * 0.5);
        for (size_t n = start; n < len; ++n)
        {
            const double d = static_cast<double>(wet90[n]) - static_cast<double>(wet0[n]);
            diffSq += d * d;
        }
        const double swayDiffRms = std::sqrt(diffSq / static_cast<double>(len - start));
        std::cout << "Sway Wet Trail Modulation (0% vs 90%) | diffRMS=" << swayDiffRms << "\n";
        if (swayDiffRms < 0.02)
        {
            std::cerr << "FAIL: Sway modulation difference too weak\n";
            return 1;
        }
    }

    // 4. Lunar Freeze: sustains indefinitely after input stops without blowing up or decaying to silence
    {
        Selene::SeleneDSP dsp;
        Selene::Params p;
        p.decaySec = 4.0f;
        p.dampHz = 4500.0f;
        p.sway = 0.35f;
        p.mix = 1.0f;
        p.freeze = false;
        dsp.setParams(p);
        dsp.prepare(kSampleRate, kBlockSize);

        // Feed 0.6s chord
        const size_t feedLen = static_cast<size_t>(kSampleRate * 0.6);
        std::vector<float> fL(feedLen), fR(feedLen);
        for (size_t n = 0; n < feedLen; ++n)
        {
            const double t = static_cast<double>(n) / kSampleRate;
            const float s = 0.35f * static_cast<float>(std::sin(2.0 * 3.14159265 * 220.0 * t)
                                                   + 0.7 * std::sin(2.0 * 3.14159265 * 329.63 * t));
            fL[n] = s;
            fR[n] = s * 0.95f;
        }
        processInBlocks(dsp, fL, fR);

        // Engage Lunar Freeze and feed 6.0 seconds of complete silence
        p.freeze = true;
        dsp.setParams(p);
        const size_t holdLen = static_cast<size_t>(kSampleRate * 6.0);
        std::vector<float> hL(holdLen, 0.0f), hR(holdLen, 0.0f);
        processInBlocks(dsp, hL, hR);

        const Stats early = measureBuffer(hL, hR, static_cast<size_t>(kSampleRate * 0.5),
                                                  static_cast<size_t>(kSampleRate * 1.5));
        const Stats late  = measureBuffer(hL, hR, static_cast<size_t>(kSampleRate * 4.8),
                                                  static_cast<size_t>(kSampleRate * 5.8));
        const double ratio = late.rms / std::max(1e-6, early.rms);

        std::cout << "Lunar Freeze (6s silence) | earlyRMS=" << early.rms
                  << " | lateRMS=" << late.rms
                  << " | ratio=" << ratio
                  << " | peak=" << late.peak << "\n";

        if (late.nonFinite != 0 || late.peak > 1.5 || late.rms < 0.01 || ratio < 0.65 || ratio > 1.45)
        {
            std::cerr << "FAIL: Lunar Freeze sustain out of bounds\n";
            return 1;
        }
    }

    // 5. Bypass passes input cleanly
    {
        Selene::SeleneDSP dsp;
        Selene::Params p;
        p.bypass = true;
        p.mix = 1.0f;
        dsp.setParams(p);
        dsp.prepare(kSampleRate, kBlockSize);

        const size_t len = 4096;
        std::vector<float> dryL(len), dryR(len);
        for (size_t n = 0; n < len; ++n)
        {
            dryL[n] = 0.5f * static_cast<float>(std::sin(0.05 * static_cast<double>(n)));
            dryR[n] = -0.35f * static_cast<float>(std::cos(0.07 * static_cast<double>(n)));
        }
        std::vector<float> l = dryL, r = dryR;
        processInBlocks(dsp, l, r);

        float maxDiff = 0.0f;
        for (size_t n = 0; n < len; ++n)
            maxDiff = std::max({ maxDiff, std::abs(l[n] - dryL[n]), std::abs(r[n] - dryR[n]) });

        std::cout << "Bypass Clean Pass | maxDiff=" << maxDiff << "\n";
        if (maxDiff > 1e-6f)
        {
            std::cerr << "FAIL: Bypass altered signal\n";
            return 1;
        }
    }

    std::cout << "ALL SELENE. DSP SMOKE TESTS PASSED!\n";

    if (argc >= 3 && std::string(argv[1]) == "--render")
        renderPreviewWav(argv[2]);

    return 0;
}
