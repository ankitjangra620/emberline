#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <vector>

// A reference song, decoded and converted to the project's sample rate. It never changes once made.
struct Song
{
    static constexpr int numPeaks = 140; // bars in the window's waveform

    juce::File file;
    juce::AudioBuffer<float> audio; // 1 or 2 channels
    double sampleRate = 0.0;
    std::vector<float> peaks; // 0 to 1, the loudest bar is 1

    double lengthSeconds() const { return audio.getNumSamples() / sampleRate; }
};
