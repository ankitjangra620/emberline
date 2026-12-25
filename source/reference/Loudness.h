#pragma once

#include <array>
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Loudness as defined by ITU-R BS.1770: the K-weighting filter, 400 ms blocks and two gates.
namespace Loudness
{
    constexpr float silence = -100.0f; // the answer when there is nothing to measure

    // The two filters that make the measurement follow what ears hear, for one channel.
    class KWeighting
    {
    public:
        void prepare (double sampleRate);
        float process (float input) noexcept;

    private:
        struct Biquad
        {
            double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
            double process (double input) noexcept;
        };

        Biquad shelf, highPass;
    };

    // The loudness, in LUFS, of consecutive 100 ms energies (summed over the channels).
    float fromEnergies (const std::vector<float>& energies);

    // The loudness of part of a buffer, as it would sound on `numOutputChannels` (1 or 2).
    float measure (const juce::AudioBuffer<float>& audio, int start, int numSamples, int numOutputChannels, double sampleRate);

    // The loudness of the last 10 seconds of audio that had signal in it.
    // process() is for the audio thread and never allocates or locks. The rest can be called anywhere.
    class Meter
    {
    public:
        static constexpr int capacity = 100; // of 100 ms each

        void prepare (double sampleRate);
        void process (const juce::AudioBuffer<float>& buffer, int numChannels) noexcept;

        float secondsMeasured() const noexcept { return static_cast<float> (juce::jmin (capacity, written.load())) * 0.1f; }
        bool isReady() const noexcept { return written.load() >= capacity; }
        float loudness() const;

    private:
        std::array<KWeighting, 2> filters;
        std::array<std::atomic<float>, capacity> ring {};
        std::atomic<int> written { 0 };
        double sum = 0.0;
        int counted = 0;
        int blockLength = 4800;
    };
}
