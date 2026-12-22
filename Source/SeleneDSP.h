#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Selene
{

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr float kHalfPi = 1.57079632679489661923f;

enum class EclipseMode : int
{
    Off = 0,
    Sub12 = 1,
    Just5th = 2,
    DeepOct = 3
};

inline constexpr float kDampBrightHz = 19000.0f; // Damp 0%  — wide open / airy
inline constexpr float kDampDarkHz   = 800.0f;   // Damp 100% — deep cavern low-pass

inline float dampPercentToHz(float damp01) noexcept
{
    const float t = std::clamp(damp01, 0.0f, 1.0f);
    return kDampBrightHz * std::pow(kDampDarkHz / kDampBrightHz, t);
}

inline float tideInputGainFromDb(float db) noexcept
{
    return std::pow(10.0f, std::clamp(db, -24.0f, 24.0f) / 20.0f);
}

struct Params
{
    float decaySec = 4.8f;                  // 0.5 .. 35.0 seconds
    float damp = 0.48f;                     // 0 .. 1 (0% bright/open, 100% dark)
    float preDelayMs = 24.0f;               // 0 .. 150 ms
    float lowCutHz = 20.0f;                 // 20 .. 800 Hz (20 Hz = OFF)
    float sway = 0.32f;                     // 0 .. 1 (Bloodmoon pitch-modulated trails)
    EclipseMode eclipseMode = EclipseMode::Off;
    float eclipseAmount = 0.0f;             // 0 .. 1
    float tide = 0.35f;                     // 0 .. 1 (transient ducking)
    float tideInputDb = 0.0f;               // -24 .. +24 dB detector gain
    bool tideSidechain = false;             // EXT SC detector select
    float varnish = 0.28f;                  // 0 .. 1 (tail-only analog saturation & tape warmth)
    bool freeze = false;                    // Lunar Freeze latch
    float mix = 0.42f;                      // 0 .. 1
    float outputDb = 0.0f;                  // -12 .. +12 dB
    bool bypass = false;
};

inline float flushDenormal(float x) noexcept
{
    return (std::abs(x) < 1.0e-24f) ? 0.0f : x;
}

inline float sanitize(float x) noexcept
{
    return std::isfinite(x) ? flushDenormal(x) : 0.0f;
}

class DelayLine
{
public:
    void prepare(size_t minLength)
    {
        size_t sz = 16;
        while (sz < minLength + 8)
            sz <<= 1;
        buffer.assign(sz, 0.0f);
        mask = sz - 1;
        writeIdx = 0;
    }

    void reset() noexcept
    {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writeIdx = 0;
    }

    void write(float sample) noexcept
    {
        buffer[writeIdx] = sample;
        writeIdx = (writeIdx + 1) & mask;
    }

    float readHermite(float delaySamples) const noexcept
    {
        const float maxD = static_cast<float>(mask - 3);
        const float clamped = std::clamp(delaySamples, 1.0f, maxD);
        const float readPos = static_cast<float>(writeIdx) - clamped;
        const int idx0 = static_cast<int>(std::floor(readPos));
        const float f = readPos - static_cast<float>(idx0);

        const size_t i0 = static_cast<size_t>(idx0) & mask;
        const size_t im1 = (i0 - 1) & mask;
        const size_t i1 = (i0 + 1) & mask;
        const size_t i2 = (i0 + 2) & mask;

        const float ym1 = buffer[im1];
        const float y0 = buffer[i0];
        const float y1 = buffer[i1];
        const float y2 = buffer[i2];

        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    float readLinear(float delaySamples) const noexcept
    {
        const float maxD = static_cast<float>(mask - 2);
        const float clamped = std::clamp(delaySamples, 0.0f, maxD);
        const float readPos = static_cast<float>(writeIdx) - clamped;
        const int idx0 = static_cast<int>(std::floor(readPos));
        const float f = readPos - static_cast<float>(idx0);

        const size_t i0 = static_cast<size_t>(idx0) & mask;
        const size_t i1 = (i0 + 1) & mask;
        return buffer[i0] + f * (buffer[i1] - buffer[i0]);
    }

private:
    std::vector<float> buffer;
    size_t mask = 0;
    size_t writeIdx = 0;
};

class AllpassDiffuser
{
public:
    void prepare(size_t delayLen)
    {
        length = std::max<size_t>(4, delayLen);
        line.prepare(length + 32);
        lfoPhase = 0.0f;
    }

    void reset() noexcept
    {
        line.reset();
        lfoPhase = 0.0f;
    }

    float process(float x, float coeff, float modSamples, float lfoInc) noexcept
    {
        lfoPhase += lfoInc;
        if (lfoPhase >= kTwoPi)
            lfoPhase -= kTwoPi;

        const float d = static_cast<float>(length) + std::sin(lfoPhase) * modSamples;
        const float delayed = line.readLinear(d);
        const float v = flushDenormal(x + delayed * coeff);
        line.write(v);
        return delayed - v * coeff;
    }

private:
    DelayLine line;
    size_t length = 128;
    float lfoPhase = 0.0f;
};

class OnePoleLP
{
public:
    void reset() noexcept { z = 0.0f; }

    float process(float x, float coeff) noexcept
    {
        z = flushDenormal(z + coeff * (x - z));
        return z;
    }

private:
    float z = 0.0f;
};

class Biquad
{
public:
    void reset() noexcept
    {
        z1 = 0.0f;
        z2 = 0.0f;
    }

    void setHighpassButterworth(float hz, float sampleRate) noexcept
    {
        const float nyquist = std::max(1000.0f, sampleRate * 0.49f);
        const float freq = std::clamp(hz, 10.0f, nyquist);
        const float w0 = kTwoPi * freq / std::max(sampleRate, 8000.0f);
        const float cosw = std::cos(w0);
        const float sinw = std::sin(w0);
        const float alpha = sinw / (2.0f * 0.70710678118f); // Butterworth Q
        const float b0n =  0.5f * (1.0f + cosw);
        const float b1n = -(1.0f + cosw);
        const float b2n =  0.5f * (1.0f + cosw);
        const float a0n =  1.0f + alpha;
        const float a1n = -2.0f * cosw;
        const float a2n =  1.0f - alpha;
        const float invA0 = 1.0f / a0n;
        b0 = b0n * invA0;
        b1 = b1n * invA0;
        b2 = b2n * invA0;
        a1 = a1n * invA0;
        a2 = a2n * invA0;
    }

    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = flushDenormal(b1 * x - a1 * y + z2);
        z2 = flushDenormal(b2 * x - a2 * y);
        return flushDenormal(y);
    }

private:
    float b0 = 1.0f;
    float b1 = 0.0f;
    float b2 = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    float z1 = 0.0f;
    float z2 = 0.0f;
};

class DCBlocker
{
public:
    void prepare(double sampleRate) noexcept
    {
        const double r = 1.0 - (2.0 * 3.14159265358979323846 * 10.0 / std::max(sampleRate, 8000.0));
        pole = static_cast<float>(std::clamp(r, 0.990, 0.9997));
    }

    void reset() noexcept
    {
        x1 = 0.0f;
        y1 = 0.0f;
    }

    float process(float x) noexcept
    {
        const float y = flushDenormal(x - x1 + pole * y1);
        x1 = x;
        y1 = y;
        return y;
    }

private:
    float pole = 0.9987f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

class EclipseShifter
{
public:
    void prepare(double sampleRate)
    {
        sr = static_cast<float>(std::max(sampleRate, 8000.0));
        windowSamples = std::max(256.0f, sr * 0.068f); // ~68 ms Hann grain window
        line.prepare(static_cast<size_t>(windowSamples) + 64);
        phase = 0.0f;
    }

    void reset() noexcept
    {
        line.reset();
        phase = 0.0f;
    }

    float process(float x, float pitchRatio) noexcept
    {
        line.write(x);

        const float inc = (1.0f - pitchRatio) / windowSamples;
        phase += inc;
        while (phase >= 1.0f)
            phase -= 1.0f;
        while (phase < 0.0f)
            phase += 1.0f;

        const float p1 = phase;
        float p2 = phase + 0.5f;
        if (p2 >= 1.0f)
            p2 -= 1.0f;

        const float d1 = 2.0f + p1 * windowSamples;
        const float d2 = 2.0f + p2 * windowSamples;

        const float w1 = 0.5f * (1.0f - std::cos(kTwoPi * p1));
        const float w2 = 0.5f * (1.0f - std::cos(kTwoPi * p2));

        return w1 * line.readHermite(d1) + w2 * line.readHermite(d2);
    }

private:
    DelayLine line;
    float sr = 48000.0f;
    float windowSamples = 3264.0f;
    float phase = 0.0f;
};

class SeleneDSP
{
public:
    static constexpr size_t kNumLines = 8;

    void setParams(const Params& p) noexcept
    {
        params = p;
        params.decaySec = std::clamp(params.decaySec, 0.5f, 35.0f);
        params.damp = std::clamp(params.damp, 0.0f, 1.0f);
        params.preDelayMs = std::clamp(params.preDelayMs, 0.0f, 150.0f);
        params.lowCutHz = std::clamp(params.lowCutHz, 20.0f, 800.0f);
        params.sway = std::clamp(params.sway, 0.0f, 1.0f);
        params.eclipseAmount = std::clamp(params.eclipseAmount, 0.0f, 1.0f);
        params.tide = std::clamp(params.tide, 0.0f, 1.0f);
        params.tideInputDb = std::clamp(params.tideInputDb, -24.0f, 24.0f);
        params.varnish = std::clamp(params.varnish, 0.0f, 1.0f);
        params.mix = std::clamp(params.mix, 0.0f, 1.0f);
        params.outputDb = std::clamp(params.outputDb, -12.0f, 12.0f);
        freezeActive.store(params.freeze, std::memory_order_relaxed);
    }

    const Params& getParams() const noexcept { return params; }

    void prepare(double sampleRate, int /*maxBlockSize*/)
    {
        sr = std::max(sampleRate, 8000.0);
        const double srScale = sr / 48000.0;

        // Pre-delay up to 160 ms
        const size_t maxPreDelay = static_cast<size_t>(std::ceil(sr * 0.165)) + 32;
        preDelayL.prepare(maxPreDelay);
        preDelayR.prepare(maxPreDelay);

        // 4 stereo input allpass diffusers (mutually prime lengths @ 48 kHz)
        constexpr std::array<size_t, 4> kDiffBaseL = { 142, 211, 379, 523 };
        constexpr std::array<size_t, 4> kDiffBaseR = { 157, 239, 401, 569 };
        for (size_t i = 0; i < 4; ++i)
        {
            diffL[i].prepare(static_cast<size_t>(std::max(12.0, std::round(static_cast<double>(kDiffBaseL[i]) * srScale))));
            diffR[i].prepare(static_cast<size_t>(std::max(12.0, std::round(static_cast<double>(kDiffBaseR[i]) * srScale))));
        }

        // 8-channel FDN delay lines (mutually prime lengths @ 48 kHz, ~31 ms .. 74 ms)
        constexpr std::array<size_t, kNumLines> kFdnBase = {
            1499, 1783, 2089, 2393, 2719, 3049, 3389, 3541
        };
        const size_t maxSwayPad = static_cast<size_t>(std::ceil(sr * 0.006)) + 32;
        for (size_t i = 0; i < kNumLines; ++i)
        {
            fdnBaseLengths[i] = static_cast<float>(std::max(64.0, std::round(static_cast<double>(kFdnBase[i]) * srScale)));
            fdnLines[i].prepare(static_cast<size_t>(fdnBaseLengths[i]) + maxSwayPad);
            fdnDcBlock[i].prepare(sr);
        }

        // Dedicated post-FDN Bloodmoon Sway vibrato delay lines (up to 20 ms)
        const size_t swayDelayCap = static_cast<size_t>(std::ceil(sr * 0.024)) + 32;
        swayLineL.prepare(swayDelayCap);
        swayLineR.prepare(swayDelayCap);

        // Eclipse dual-window pitch shifters
        eclipseL.prepare(sr);
        eclipseR.prepare(sr);

        // Input HPF & wet DC blockers
        inDcL.prepare(sr);
        inDcR.prepare(sr);
        wetDcL.prepare(sr);
        wetDcR.prepare(sr);

        // Envelope & smoothing coefficients
        smoothCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.015 * sr)));
        freezeSmoothCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.025 * sr)));
        tideAttackCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.0018 * sr)));
        tideReleaseCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.280 * sr)));
        duckAttackCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.0025 * sr)));
        duckReleaseCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.340 * sr)));
        meterCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.045 * sr)));
        bloomMeterCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (0.080 * sr)));
        inHpfCoeff = 1.0f - static_cast<float>(std::exp(-kTwoPi * 55.0 / sr));
        eclipseLpCoeff = 1.0f - static_cast<float>(std::exp(-kTwoPi * 1850.0 / sr));
        varnishLpCoeff = 1.0f - static_cast<float>(std::exp(-kTwoPi * 4200.0 / sr));

        reset();
    }

    void reset() noexcept
    {
        preDelayL.reset();
        preDelayR.reset();
        for (size_t i = 0; i < 4; ++i)
        {
            diffL[i].reset();
            diffR[i].reset();
        }
        for (size_t i = 0; i < kNumLines; ++i)
        {
            fdnLines[i].reset();
            fdnDamp[i].reset();
            fdnDcBlock[i].reset();
            fdnLfoPhase[i] = static_cast<float>(i) * (kTwoPi / static_cast<float>(kNumLines));
        }
        swayLineL.reset();
        swayLineR.reset();
        swayLfoPhaseL = 0.0f;
        swayLfoPhaseR = kHalfPi;
        eclipseL.reset();
        eclipseR.reset();
        eclipseLpL1.reset();
        eclipseLpL2.reset();
        eclipseLpR1.reset();
        eclipseLpR2.reset();
        varnishLpL.reset();
        varnishLpR.reset();
        inHpfL.reset();
        inHpfR.reset();
        inDcL.reset();
        inDcR.reset();
        wetDcL.reset();
        wetDcR.reset();
        lowCutL.reset();
        lowCutR.reset();
        lowCutL.setHighpassButterworth(params.lowCutHz, static_cast<float>(sr));
        lowCutR.setHighpassButterworth(params.lowCutHz, static_cast<float>(sr));

        eclipseFbL = 0.0f;
        eclipseFbR = 0.0f;

        // Snap smoothers to current params
        decaySmooth = params.decaySec;
        dampSmooth = params.damp;
        preDelaySmooth = params.preDelayMs * 0.001f * static_cast<float>(sr);
        lowCutSmooth = params.lowCutHz;
        swaySmooth = params.sway;
        eclipseAmtSmooth = params.eclipseAmount;
        tideSmooth = params.tide;
        varnishSmooth = params.varnish;
        mixSmooth = params.mix;
        outputGainSmooth = std::pow(10.0f, params.outputDb / 20.0f);
        freezeSmooth = params.freeze ? 1.0f : 0.0f;
        bypassSmooth = params.bypass ? 1.0f : 0.0f;

        tideEnv = 0.0f;
        tideDuckGain = 1.0f;
        bloomMeter = 1.0f;
        wetRmsEnv = 0.0f;
        freezeRmsEnv = 0.0f;
        freezeTargetRms = 0.0f;
        wasFrozen = params.freeze;

        tideBloom.store(1.0f, std::memory_order_relaxed);
        wetEnergy.store(0.0f, std::memory_order_relaxed);
        duckGainMeter.store(1.0f, std::memory_order_relaxed);
        freezeActive.store(params.freeze, std::memory_order_relaxed);
    }

    void processBlock(float* left, float* right, int numSamples,
                      const float* sidechainLeft = nullptr,
                      const float* sidechainRight = nullptr) noexcept
    {
        if (left == nullptr || right == nullptr || numSamples <= 0)
            return;

        const float targetDecay = params.decaySec;
        const float targetDamp = params.damp;
        const float targetPreDelay = params.preDelayMs * 0.001f * static_cast<float>(sr);
        const float targetLowCut = params.lowCutHz;
        const float targetSway = params.sway;
        const float targetEclipseAmt = (params.eclipseMode == EclipseMode::Off) ? 0.0f : params.eclipseAmount;
        const float targetTide = params.tide;
        const float tideInGain = tideInputGainFromDb(params.tideInputDb);
        const bool useSidechain = params.tideSidechain && sidechainLeft != nullptr;
        const float targetVarnish = params.varnish;
        const float targetMix = params.mix;
        const float targetOutGain = std::pow(10.0f, params.outputDb / 20.0f);
        const float targetFreeze = params.freeze ? 1.0f : 0.0f;
        const float targetBypass = params.bypass ? 1.0f : 0.0f;

        if (params.freeze && !wasFrozen)
        {
            freezeTargetRms = std::clamp(freezeRmsEnv, 0.02f, 0.45f);
            wasFrozen = true;
        }
        else if (!params.freeze && wasFrozen)
        {
            wasFrozen = false;
        }

        // Pitch ratios for Eclipse modes
        float ratioL = 1.0f;
        float ratioR = 1.0f;
        switch (params.eclipseMode)
        {
            case EclipseMode::Sub12:
                ratioL = 0.5f;
                ratioR = 0.5f;
                break;
            case EclipseMode::Just5th:
                ratioL = 0.75f; // Just lower 4th (3:4, -4.98 st)
                ratioR = 1.5f;  // Just 5th (3:2, +7.02 st)
                break;
            case EclipseMode::DeepOct:
                ratioL = 0.5f;  // -12 st dark sub
                ratioR = 2.0f;  // +12 st heavily dark-filtered halo
                break;
            case EclipseMode::Off:
            default:
                ratioL = 1.0f;
                ratioR = 1.0f;
                break;
        }

        // Spread LFO rates for FDN internal Sway (in Hz)
        constexpr std::array<float, kNumLines> kFdnLfoHz = {
            0.19f, 0.23f, 0.29f, 0.34f, 0.39f, 0.43f, 0.49f, 0.55f
        };
        constexpr float kHadamardScale = 0.35355339059327376f; // 1 / sqrt(8)
        const float invSr = 1.0f / static_cast<float>(sr);
        const float srRatio = static_cast<float>(sr / 48000.0);

        for (int n = 0; n < numSamples; ++n)
        {
            const float dryL = sanitize(left[n]);
            const float dryR = sanitize(right[n]);

            // Smooth parameters
            decaySmooth += smoothCoeff * (targetDecay - decaySmooth);
            dampSmooth += smoothCoeff * (targetDamp - dampSmooth);
            preDelaySmooth += smoothCoeff * (targetPreDelay - preDelaySmooth);
            lowCutSmooth += smoothCoeff * (targetLowCut - lowCutSmooth);
            swaySmooth += smoothCoeff * (targetSway - swaySmooth);
            eclipseAmtSmooth += smoothCoeff * (targetEclipseAmt - eclipseAmtSmooth);
            tideSmooth += smoothCoeff * (targetTide - tideSmooth);
            varnishSmooth += smoothCoeff * (targetVarnish - varnishSmooth);
            mixSmooth += smoothCoeff * (targetMix - mixSmooth);
            outputGainSmooth += smoothCoeff * (targetOutGain - outputGainSmooth);
            freezeSmooth += freezeSmoothCoeff * (targetFreeze - freezeSmooth);
            bypassSmooth += smoothCoeff * (targetBypass - bypassSmooth);

            // Exact bypass fast-path once settled
            if (params.bypass && bypassSmooth > 0.9995f)
            {
                left[n] = dryL;
                right[n] = dryR;
                wetRmsEnv *= 0.999f;
                continue;
            }

            // 1. Tide transient envelope follower (internal dry or external sidechain)
            float detL = dryL;
            float detR = dryR;
            if (useSidechain)
            {
                detL = sanitize(sidechainLeft[n]);
                detR = (sidechainRight != nullptr) ? sanitize(sidechainRight[n]) : detL;
            }
            const float dryPeak = std::max(std::abs(detL), std::abs(detR)) * tideInGain;
            const float envCoeff = (dryPeak > tideEnv) ? tideAttackCoeff : tideReleaseCoeff;
            tideEnv = flushDenormal(tideEnv + envCoeff * (dryPeak - tideEnv));

            const float duckDepth = tideSmooth * 0.90f;
            const float envNorm = std::min(1.0f, std::max(0.0f, (tideEnv - 0.008f) * 5.2f));
            const float targetDuck = 1.0f - duckDepth * envNorm;
            const float dCoeff = (targetDuck < tideDuckGain) ? duckAttackCoeff : duckReleaseCoeff;
            tideDuckGain = flushDenormal(tideDuckGain + dCoeff * (targetDuck - tideDuckGain));
            if (tideSmooth <= 0.0005f)
                tideDuckGain = 1.0f;

            // 2. Input conditioning + pre-delay (gated off smoothly in Lunar Freeze)
            const float inputGate = 1.0f - freezeSmooth;
            const float hpL = dryL - inHpfL.process(dryL, inHpfCoeff);
            const float hpR = dryR - inHpfR.process(dryR, inHpfCoeff);
            const float condL = inDcL.process(hpL) * inputGate;
            const float condR = inDcR.process(hpR) * inputGate;

            preDelayL.write(condL);
            preDelayR.write(condR);

            float diffInL = (preDelaySmooth > 0.5f) ? preDelayL.readLinear(preDelaySmooth) : condL;
            float diffInR = (preDelaySmooth > 0.5f) ? preDelayR.readLinear(preDelaySmooth) : condR;

            // 3. 4-stage stereo allpass input diffusion
            constexpr float kDiffG = 0.60f;
            const float diffMod = (0.35f + 1.2f * swaySmooth) * srRatio;
            for (size_t i = 0; i < 4; ++i)
            {
                const float lfoInc = kTwoPi * (0.17f + 0.07f * static_cast<float>(i)) * invSr;
                diffInL = diffL[i].process(diffInL, kDiffG, diffMod, lfoInc);
                diffInR = diffR[i].process(diffInR, kDiffG, diffMod, lfoInc * 1.13f);
            }

            // 4. 8-channel Dark FDN Reverb Core with Bloodmoon internal Sway
            // Effective damping cutoff: open up to 6.5 kHz in Freeze so frozen chords don't die dark
            const float dampHz = dampPercentToHz(dampSmooth);
            const float nyquistSafe = 0.45f * static_cast<float>(sr);
            const float openDampHz = std::min(dampHz, nyquistSafe);
            const float freezeOpenHz = std::min(6500.0f, nyquistSafe);
            const float effDampHz = openDampHz + freezeSmooth * std::max(0.0f, freezeOpenHz - openDampHz);
            const float dampCoeff = 1.0f - std::exp(-kTwoPi * std::clamp(effDampHz, 200.0f, nyquistSafe) * invSr);

            // Sway modulation depth & speed inside FDN
            const float swayRateMult = 1.0f + 0.85f * swaySmooth;
            const float fdnModDepth = (1.5f + 44.0f * swaySmooth * swaySmooth + 10.0f * swaySmooth) * srRatio;

            std::array<float, kNumLines> tap{};
            float sumSq = 0.0f;

            for (size_t i = 0; i < kNumLines; ++i)
            {
                fdnLfoPhase[i] += kTwoPi * (kFdnLfoHz[i] * swayRateMult) * invSr;
                if (fdnLfoPhase[i] >= kTwoPi)
                    fdnLfoPhase[i] -= kTwoPi;

                const float d = fdnBaseLengths[i] + std::sin(fdnLfoPhase[i]) * fdnModDepth;
                float s = fdnLines[i].readHermite(d);

                // Dark analog lowpass damping + DC blocker
                s = fdnDamp[i].process(s, dampCoeff);
                s = fdnDcBlock[i].process(s);

                // Per-line RT60 feedback gain
                const float lineSec = fdnBaseLengths[i] * invSr;
                const float rtGain = std::min(0.9968f, std::pow(10.0f, -3.0f * lineSec / decaySmooth));
                const float effGain = rtGain + freezeSmooth * (1.0f - rtGain);

                tap[i] = s * effGain;
                sumSq += tap[i] * tap[i];
            }

            // Track FDN RMS for rock-solid Lunar Freeze sustain stabilization
            const float instRms = std::sqrt(sumSq * (1.0f / static_cast<float>(kNumLines)));
            freezeRmsEnv = flushDenormal(freezeRmsEnv + meterCoeff * (instRms - freezeRmsEnv));

            float freezeAgc = 1.0f;
            if (freezeSmooth > 0.5f && freezeRmsEnv > 1.0e-4f)
            {
                const float targetRms = std::max(0.03f, freezeTargetRms);
                const float ratio = targetRms / freezeRmsEnv;
                freezeAgc = std::clamp(1.0f + (ratio - 1.0f) * 0.0025f, 0.9965f, 1.0035f);
            }

            // Fast 8x8 Walsh-Hadamard orthogonal feedback mix
            std::array<float, kNumLines> mixed = tap;
            for (size_t step = 1; step < kNumLines; step <<= 1)
            {
                for (size_t i = 0; i < kNumLines; i += (step << 1))
                {
                    for (size_t j = 0; j < step; ++j)
                    {
                        const float a = mixed[i + j];
                        const float b = mixed[i + j + step];
                        mixed[i + j] = a + b;
                        mixed[i + j + step] = a - b;
                    }
                }
            }

            // Inject diffused stereo input + dark Eclipse halo feedback into FDN
            const float inScale = 0.35f;
            const float haloFbScale = 0.22f * eclipseAmtSmooth * (1.0f - 0.85f * freezeSmooth);

            for (size_t i = 0; i < kNumLines; ++i)
            {
                const float fb = mixed[i] * kHadamardScale * freezeAgc;
                const bool isLeft = ((i & 1u) == 0u);
                const float sign = ((i & 2u) == 0u) ? 1.0f : -1.0f;
                const float inject = (isLeft ? diffInL : diffInR) * inScale * sign
                                   + (isLeft ? eclipseFbL : eclipseFbR) * haloFbScale;
                // Gentle safety soft-ceiling inside feedback loop
                const float nextVal = 1.6f * std::tanh((fb + inject) / 1.6f);
                fdnLines[i].write(flushDenormal(nextVal));
            }

            // Stereo wet extraction from decorrelated FDN taps
            float wetL = 0.44f * (tap[0] - tap[2] + tap[4] - tap[6] + 0.35f * (tap[1] - tap[5]));
            float wetR = 0.44f * (tap[1] - tap[3] + tap[5] - tap[7] + 0.35f * (tap[2] - tap[6]));

            // 5. Eclipse — Dark Pitch Halo (strictly wet path)
            if (eclipseAmtSmooth > 0.0005f)
            {
                const float shiftedL = eclipseL.process(wetL, ratioL);
                const float shiftedR = eclipseR.process(wetR, ratioR);

                // Dark 2-pole analog lowpass so the halo sits under black water
                const float darkL = eclipseLpL2.process(eclipseLpL1.process(shiftedL, eclipseLpCoeff), eclipseLpCoeff);
                const float darkR = eclipseLpR2.process(eclipseLpR1.process(shiftedR, eclipseLpCoeff), eclipseLpCoeff);

                eclipseFbL = darkL;
                eclipseFbR = darkR;

                const float haloBlend = eclipseAmtSmooth * 0.72f;
                wetL = wetL * (1.0f - haloBlend * 0.25f) + darkL * haloBlend;
                wetR = wetR * (1.0f - haloBlend * 0.25f) + darkR * haloBlend;
            }
            else
            {
                eclipseFbL = 0.0f;
                eclipseFbR = 0.0f;
            }

            // 6. Dedicated Bloodmoon Sway Trail Pitch-Drift Stage (wet only!)
            swayLineL.write(wetL);
            swayLineR.write(wetR);
            if (swaySmooth > 0.0005f)
            {
                const float swayHzL = 0.28f + 0.36f * swaySmooth;
                const float swayHzR = 0.33f + 0.41f * swaySmooth;
                swayLfoPhaseL += kTwoPi * swayHzL * invSr;
                swayLfoPhaseR += kTwoPi * swayHzR * invSr;
                if (swayLfoPhaseL >= kTwoPi) swayLfoPhaseL -= kTwoPi;
                if (swayLfoPhaseR >= kTwoPi) swayLfoPhaseR -= kTwoPi;

                // Center delay ~7.5 ms, swing up to ±4.8 ms at 100% Sway for lush seasick Bloodmoon pitch drift
                const float centerSamples = 0.0075f * static_cast<float>(sr);
                const float swingSamples = (0.0004f + 0.0044f * swaySmooth * swaySmooth) * static_cast<float>(sr);

                const float dL = centerSamples + std::sin(swayLfoPhaseL) * swingSamples;
                const float dR = centerSamples + std::sin(swayLfoPhaseR) * swingSamples;

                const float modWetL = swayLineL.readHermite(dL);
                const float modWetR = swayLineR.readHermite(dR);

                const float swayMix = std::min(1.0f, swaySmooth * 1.35f);
                wetL = wetL + swayMix * (modWetL - wetL);
                wetR = wetR + swayMix * (modWetR - wetR);
            }

            // 7. Varnish — Tail-only Analog Saturation & Dark Tape Warmth
            if (varnishSmooth > 0.0005f)
            {
                const float drive = 1.0f + varnishSmooth * 3.8f;
                const float invNorm = 1.0f / std::tanh(drive * 0.72f);
                const float asym = 0.08f * varnishSmooth;

                float satL = std::tanh(drive * wetL + asym * wetL * wetL) * invNorm * 0.78f;
                float satR = std::tanh(drive * wetR + asym * wetR * wetR) * invNorm * 0.78f;

                // Gentle tape high-frequency warmth rolloff
                const float warmL = varnishLpL.process(satL, varnishLpCoeff);
                const float warmR = varnishLpR.process(satR, varnishLpCoeff);

                const float tapeBlend = varnishSmooth * 0.55f;
                satL = satL + tapeBlend * (warmL - satL);
                satR = satR + tapeBlend * (warmR - satR);

                wetL = wetL + varnishSmooth * (satL - wetL);
                wetR = wetR + varnishSmooth * (satR - wetR);
            }

            // Final wet DC cleanup
            wetL = wetDcL.process(wetL);
            wetR = wetDcR.process(wetR);

            // Post-reverb Low Cut (after FDN + Eclipse, before dry mix)
            if (lowCutSmooth > 20.5f)
            {
                lowCutL.setHighpassButterworth(lowCutSmooth, static_cast<float>(sr));
                lowCutR.setHighpassButterworth(lowCutSmooth, static_cast<float>(sr));
                wetL = lowCutL.process(wetL);
                wetR = lowCutR.process(wetR);
            }

            // 8. Apply Tide transient ducking to wet return
            wetL *= tideDuckGain;
            wetR *= tideDuckGain;

            // Update telemetry envelope
            const float wetMag = 0.5f * (std::abs(wetL) + std::abs(wetR));
            wetRmsEnv = flushDenormal(wetRmsEnv + meterCoeff * (wetMag - wetRmsEnv));

            // 9. Dry/Wet Mix + Output Gain + Smooth Bypass
            float outL = dryL;
            float outR = dryR;
            if (mixSmooth <= 0.00001f)
            {
                outL = dryL * outputGainSmooth;
                outR = dryR * outputGainSmooth;
            }
            else
            {
                const float dryGain = std::cos(mixSmooth * kHalfPi);
                const float wetGain = std::sin(mixSmooth * kHalfPi);
                outL = (dryL * dryGain + wetL * wetGain) * outputGainSmooth;
                outR = (dryR * dryGain + wetR * wetGain) * outputGainSmooth;
            }

            if (bypassSmooth > 0.0005f)
            {
                outL = outL + bypassSmooth * (dryL - outL);
                outR = outR + bypassSmooth * (dryR - outR);
            }

            left[n] = sanitize(outL);
            right[n] = sanitize(outR);
        }

        // Publish lock-free telemetry for the Moon Phase Display.
        // Tide Bloom tracks ducking openness directly: Tide 0% stays at 100%.
        const float energyNorm = std::clamp(wetRmsEnv * 3.8f, 0.0f, 1.0f);
        const float bloomTarget = (params.tide <= 0.0005f) ? 1.0f : std::clamp(tideDuckGain, 0.0f, 1.0f);
        bloomMeter = flushDenormal(bloomMeter + bloomMeterCoeff * (bloomTarget - bloomMeter));
        if (params.tide <= 0.0005f)
            bloomMeter = 1.0f;
        wetEnergy.store(energyNorm, std::memory_order_relaxed);
        tideBloom.store(std::clamp(bloomMeter, 0.0f, 1.0f), std::memory_order_relaxed);
        duckGainMeter.store(tideDuckGain, std::memory_order_relaxed);
    }

    float getTideBloom() const noexcept { return tideBloom.load(std::memory_order_relaxed); }
    float getWetEnergy() const noexcept { return wetEnergy.load(std::memory_order_relaxed); }
    float getDuckGain() const noexcept { return duckGainMeter.load(std::memory_order_relaxed); }
    bool isFreezeActive() const noexcept { return freezeActive.load(std::memory_order_relaxed); }

private:
    Params params;
    double sr = 48000.0;

    DelayLine preDelayL;
    DelayLine preDelayR;
    std::array<AllpassDiffuser, 4> diffL;
    std::array<AllpassDiffuser, 4> diffR;

    std::array<DelayLine, kNumLines> fdnLines;
    std::array<float, kNumLines> fdnBaseLengths{};
    std::array<float, kNumLines> fdnLfoPhase{};
    std::array<OnePoleLP, kNumLines> fdnDamp;
    std::array<DCBlocker, kNumLines> fdnDcBlock;

    DelayLine swayLineL;
    DelayLine swayLineR;
    float swayLfoPhaseL = 0.0f;
    float swayLfoPhaseR = kHalfPi;

    EclipseShifter eclipseL;
    EclipseShifter eclipseR;
    OnePoleLP eclipseLpL1;
    OnePoleLP eclipseLpL2;
    OnePoleLP eclipseLpR1;
    OnePoleLP eclipseLpR2;
    float eclipseFbL = 0.0f;
    float eclipseFbR = 0.0f;

    OnePoleLP varnishLpL;
    OnePoleLP varnishLpR;
    OnePoleLP inHpfL;
    OnePoleLP inHpfR;
    DCBlocker inDcL;
    DCBlocker inDcR;
    DCBlocker wetDcL;
    DCBlocker wetDcR;
    Biquad lowCutL;
    Biquad lowCutR;

    // Smoothing & envelope state
    float smoothCoeff = 0.001f;
    float freezeSmoothCoeff = 0.001f;
    float tideAttackCoeff = 0.01f;
    float tideReleaseCoeff = 0.0001f;
    float duckAttackCoeff = 0.01f;
    float duckReleaseCoeff = 0.0001f;
    float meterCoeff = 0.0005f;
    float bloomMeterCoeff = 0.0003f;
    float inHpfCoeff = 0.007f;
    float eclipseLpCoeff = 0.22f;
    float varnishLpCoeff = 0.42f;

    float decaySmooth = 4.8f;
    float dampSmooth = 0.48f;
    float preDelaySmooth = 1152.0f;
    float lowCutSmooth = 20.0f;
    float swaySmooth = 0.32f;
    float eclipseAmtSmooth = 0.0f;
    float tideSmooth = 0.35f;
    float varnishSmooth = 0.28f;
    float mixSmooth = 0.42f;
    float outputGainSmooth = 1.0f;
    float freezeSmooth = 0.0f;
    float bypassSmooth = 0.0f;

    float tideEnv = 0.0f;
    float tideDuckGain = 1.0f;
    float bloomMeter = 1.0f;
    float wetRmsEnv = 0.0f;
    float freezeRmsEnv = 0.0f;
    float freezeTargetRms = 0.0f;
    bool wasFrozen = false;

    std::atomic<float> tideBloom { 1.0f };
    std::atomic<float> wetEnergy { 0.0f };
    std::atomic<float> duckGainMeter { 1.0f };
    std::atomic<bool> freezeActive { false };
};

} // namespace Selene
