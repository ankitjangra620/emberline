#include "Resample.h"
#include <juce_dsp/juce_dsp.h>

namespace
{
    constexpr int zeroCrossings = 32; // length of the filter on each side
    constexpr int tableStepsPerSample = 512;
    constexpr double kaiserBeta = 9.0; // about 90 dB of rejection
}

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& input,
    double fromRate,
    double toRate,
    const std::function<bool()>& shouldStop)
{
    if (juce::approximatelyEqual (fromRate, toRate))
        return input;

    const auto step = fromRate / toRate; // input samples per output sample
    // Relative to the input's Nyquist frequency, a little below the lower of the two rates.
    const auto cutoff = 0.95 * juce::jmin (1.0, toRate / fromRate);
    const auto halfWidth = static_cast<int> (std::ceil (zeroCrossings / cutoff));

    // One side of the filter, worked out once.
    std::vector<float> kernel (static_cast<size_t> (halfWidth * tableStepsPerSample + 2), 0.0f);

    for (int i = 0; i <= halfWidth * tableStepsPerSample; ++i)
    {
        const auto distance = static_cast<double> (i) / tableStepsPerSample;
        const auto x = juce::MathConstants<double>::pi * cutoff * distance;
        const auto sinc = i == 0 ? 1.0 : std::sin (x) / x;
        const auto edge = distance / halfWidth;
        const auto window = juce::dsp::SpecialFunctions::besselI0 (kaiserBeta * std::sqrt (juce::jmax (0.0, 1.0 - edge * edge)))
                            / juce::dsp::SpecialFunctions::besselI0 (kaiserBeta);

        kernel[static_cast<size_t> (i)] = static_cast<float> (cutoff * sinc * window);
    }

    const auto inputLength = input.getNumSamples();
    const auto outputLength = static_cast<int> (std::floor (inputLength / step));
    juce::AudioBuffer<float> output (input.getNumChannels(), outputLength);

    for (int channel = 0; channel < input.getNumChannels(); ++channel)
    {
        const auto* in = input.getReadPointer (channel);
        auto* out = output.getWritePointer (channel);

        for (int n = 0; n < outputLength; ++n)
        {
            if ((n & 4095) == 0 && shouldStop())
                return {};

            const auto time = n * step;
            const auto centre = static_cast<int> (time);
            const auto first = juce::jmax (0, centre - halfWidth + 1);
            const auto last = juce::jmin (inputLength - 1, centre + halfWidth);
            auto sum = 0.0f;

            for (int i = first; i <= last; ++i)
            {
                const auto position = static_cast<float> (std::abs (time - i)) * tableStepsPerSample;
                const auto index = static_cast<size_t> (position);
                const auto fraction = position - static_cast<float> (index);

                if (index + 1 < kernel.size())
                    sum += in[i] * (kernel[index] + fraction * (kernel[index + 1] - kernel[index]));
            }

            out[n] = sum;
        }
    }

    return output;
}
