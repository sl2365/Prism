#pragma once
#include <algorithm>
#include <cmath>

namespace prismEq
{
// Slow, stereo-linked energy matching of the wet EQ path to its own input.
// Independent of host block length, analyser, editor, MIX, OUT and output gating.
class AutoGain
{
public:
    void prepare(double sampleRate) noexcept
    {
        const double rate = std::max(1.0, sampleRate);
        windowLength = std::max(1, static_cast<int>(std::lround(rate * 0.1)));
        releaseLength = std::max(1, static_cast<int>(std::lround(rate * 0.020)));
        powerAlpha = 1.0 - std::exp(-windowLength / (rate * 0.4));
        gainAlpha = 1.0 - std::exp(-1.0 / (rate * 0.75));
        reset();
    }
    void reset() noexcept
    {
        enabled = held = false;
        gain = target = 1.0;
        releaseRemaining = 0;
        clearMeasurement();
    }
    void configure(bool wanted, bool hold) noexcept
    {
        if (!wanted)
        {
            if (enabled)
            {
                enabled = held = false;
                target = 1.0;
                releaseRemaining = gain == 1.0 ? 0 : releaseLength;
                clearMeasurement();
            }
            return;
        }
        if (!enabled || held != hold)
        {
            clearMeasurement();
            target = gain; // retain correction, not the old measurement
        }
        enabled = true;
        held = hold;
        releaseRemaining = 0;
    }
    bool running() const noexcept { return enabled || releaseRemaining != 0; }
    float correctionDb() const noexcept { return static_cast<float>(20.0 * std::log10(gain)); }
    void process(float inputL, float inputR, float& wetL, float& wetR, bool measure = true) noexcept
    {
        if (enabled)
        {
            if (!held && measure)
            {
                const double in = power(inputL, inputR), out = power(wetL, wetR);
                if (std::isfinite(in) && std::isfinite(out))
                {
                    inputSum += in; outputSum += out;
                    if (++samples >= windowLength) finishWindow();
                }
            }
            gain += (target - gain) * gainAlpha;
        }
        else if (releaseRemaining > 0)
        {
            gain += (1.0 - gain) / releaseRemaining;
            if (--releaseRemaining == 0) gain = 1.0;
        }
        if (gain != 1.0)
        {
            wetL = static_cast<float>(wetL * gain);
            wetR = static_cast<float>(wetR * gain);
        }
    }
private:
    static double power(float l, float r) noexcept
    {
        return (static_cast<double>(l) * l + static_cast<double>(r) * r) * 0.5;
    }
    void clearMeasurement() noexcept
    {
        inputSum = outputSum = inputMean = outputMean = 0.0;
        samples = 0; validMean = false;
    }
    void finishWindow() noexcept
    {
        const double in = inputSum / samples, out = outputSum / samples;
        inputSum = outputSum = 0.0; samples = 0;
        // Below -60 dBFS input RMS, hold rather than amplify silence/tails.
        // Near-total wet rejection is not a useful loudness reference either.
        if (in < 1.0e-6 || out < 1.0e-12)
        {
            target = gain;
            validMean = false;
            return;
        }
        if (!validMean) { inputMean = in; outputMean = out; validMean = true; }
        else
        {
            inputMean += (in - inputMean) * powerAlpha;
            outputMean += (out - outputMean) * powerAlpha;
        }
        constexpr double minCompensationGain = 0.251188643150958, maxCompensationGain = 3.981071705534972;
        target = std::clamp(std::sqrt(inputMean / outputMean), minCompensationGain, maxCompensationGain);
    }
    bool enabled = false, held = false, validMean = false;
    int windowLength = 4410, releaseLength = 882, releaseRemaining = 0, samples = 0;
    double powerAlpha = 0.221199216928595, gainAlpha = 0.000030233856;
    double gain = 1.0, target = 1.0, inputSum = 0.0, outputSum = 0.0, inputMean = 0.0, outputMean = 0.0;
};
}
