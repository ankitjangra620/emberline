#include "Loudness.h"

namespace
{
    constexpr float absoluteGate = -70.0f;
    constexpr float relativeGate = -10.0f;

    float toLufs (double energy) { return energy > 0.0 ? static_cast<float> (-0.691 + 10.0 * std::log10 (energy)) : Loudness::silence; }
}

namespace Loudness
{
    void KWeighting::prepare (double sampleRate)
    {
        const auto pi = juce::MathConstants<double>::pi;

        // A high shelf for the effect of the head.
        {
            const auto k = std::tan (pi * 1681.974450955533 / sampleRate);
            const auto q = 0.7071752369554196;
            const auto high = std::pow (10.0, 3.999843853973347 / 20.0);
            const auto band = std::pow (high, 0.4996667741545416);
            const auto a0 = 1.0 + k / q + k * k;

            shelf = { (high + band * k / q + k * k) / a0, 2.0 * (k * k - high) / a0, (high - band * k / q + k * k) / a0,
                      2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        }

        // A high-pass: very low notes count for little.
        {
            const auto k = std::tan (pi * 38.13547087602444 / sampleRate);
            const auto q = 0.5003270373238773;
            const auto a0 = 1.0 + k / q + k * k;

            highPass = { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        }
    }

    double KWeighting::Biquad::process (double input) noexcept
    {
        const auto output = b0 * input + z1;
        z1 = b1 * input - a1 * output + z2;
        z2 = b2 * input - a2 * output;
        return output;
    }

    float KWeighting::process (float input) noexcept
    {
        return static_cast<float> (highPass.process (shelf.process (input)));
    }

    float fromEnergies (const std::vector<float>& energies)
    {
        if (energies.empty())
            return silence;

        // 400 ms blocks, each starting 100 ms after the one before.
        const auto width = juce::jmin (energies.size(), size_t (4));
        std::vector<double> blocks;

        for (size_t first = 0; first + width <= energies.size(); ++first)
        {
            auto sum = 0.0;

            for (size_t i = 0; i < width; ++i)
                sum += energies[first + i];

            blocks.push_back (sum / static_cast<double> (width));
        }

        const auto meanAbove = [&blocks] (float threshold) {
            auto sum = 0.0;
            auto count = 0;

            for (const auto block : blocks)
            {
                if (toLufs (block) > threshold)
                {
                    sum += block;
                    ++count;
                }
            }

            return count > 0 ? sum / count : 0.0;
        };

        const auto ungated = toLufs (meanAbove (absoluteGate));
        return toLufs (meanAbove (juce::jmax (absoluteGate, ungated + relativeGate)));
    }

    float measure (const juce::AudioBuffer<float>& audio, int start, int numSamples, int numOutputChannels, double sampleRate)
    {
        const auto blockLength = juce::jmax (1, juce::roundToInt (sampleRate * 0.1));
        std::array<KWeighting, 2> filters;

        for (auto& filter : filters)
            filter.prepare (sampleRate);

        const auto* left = audio.getReadPointer (0);
        const auto* right = audio.getReadPointer (audio.getNumChannels() - 1);

        std::vector<float> energies;
        auto sum = 0.0;
        auto counted = 0;

        for (int i = start; i < start + numSamples; ++i)
        {
            if (numOutputChannels == 1)
            {
                const auto value = filters[0].process (0.5f * (left[i] + right[i]));
                sum += value * value;
            }
            else
            {
                const auto l = filters[0].process (left[i]);
                const auto r = filters[1].process (right[i]);
                sum += l * l + r * r;
            }

            if (++counted == blockLength)
            {
                energies.push_back (static_cast<float> (sum / counted));
                sum = 0.0;
                counted = 0;
            }
        }

        // Shorter than 100 ms: use what there is.
        if (energies.empty() && counted > 0)
            energies.push_back (static_cast<float> (sum / counted));

        return fromEnergies (energies);
    }

    void Meter::prepare (double sampleRate)
    {
        blockLength = juce::jmax (1, juce::roundToInt (sampleRate * 0.1));

        for (auto& filter : filters)
            filter.prepare (sampleRate);

        written = 0;
        sum = 0.0;
        counted = 0;
    }

    void Meter::process (const juce::AudioBuffer<float>& buffer, int numChannels) noexcept
    {
        numChannels = juce::jmin (2, numChannels, buffer.getNumChannels());

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto value = filters[static_cast<size_t> (channel)].process (buffer.getSample (channel, i));
                sum += value * value;
            }

            if (++counted < blockLength)
                continue;

            const auto energy = sum / counted;
            sum = 0.0;
            counted = 0;

            // Silence does not count, so stopping the project keeps the measurement.
            if (toLufs (energy) > absoluteGate)
            {
                const auto index = written.load();
                ring[static_cast<size_t> (index % capacity)] = static_cast<float> (energy);
                // Stays within 100 to 199 once full, so it never overflows.
                written = index + 1 >= 2 * capacity ? capacity : index + 1;
            }
        }
    }

    float Meter::loudness() const
    {
        const auto total = written.load();
        const auto count = juce::jmin (total, capacity);
        std::vector<float> energies;

        for (int i = 0; i < count; ++i)
            energies.push_back (ring[static_cast<size_t> ((total - count + i) % capacity)].load());

        return fromEnergies (energies);
    }
}
