#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// Helpers shared by the test files.
namespace TestHelpers
{
    inline constexpr double sampleRate = 48000.0;
    inline constexpr int blockSize = 512;

    // Noise, different on every channel, that also goes past full scale.
    inline juce::AudioBuffer<float> makeNoise (int numChannels, juce::Random& random)
    {
        juce::AudioBuffer<float> buffer (numChannels, blockSize);

        for (int channel = 0; channel < numChannels; ++channel)
            for (int i = 0; i < blockSize; ++i)
                buffer.setSample (channel, i, random.nextFloat() * 4.0f - 2.0f);

        return buffer;
    }
}
