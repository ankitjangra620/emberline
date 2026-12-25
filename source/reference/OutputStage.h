#pragma once

#include <array>
#include <juce_audio_basics/juce_audio_basics.h>

enum class ListenMode
{
    stereo,
    mono,
    mid,
    side
};

// The last thing before the speakers: crossfades between your mix and the reference, then
// applies the listening mode to whichever you hear. When that is your mix in Stereo and the
// fades have finished, it does not write to the buffer at all.
class OutputStage
{
public:
    static constexpr double switchSeconds = 0.01;

    void prepare (double sampleRate);

    // `buffer` holds your mix. `reference` holds numSamples of the reference, which belong at
    // buffer position `start`.
    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& reference, int start, int numSamples, bool wantReference, float referenceGain, ListenMode mode) noexcept;

private:
    juce::SmoothedValue<float> blend; // 0 = mix, 1 = reference
    juce::SmoothedValue<float> gain { 1.0f };
    std::array<juce::SmoothedValue<float>, 4> matrix; // left from left, left from right, right from left, right from right
};
