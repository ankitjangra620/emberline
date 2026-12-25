#pragma once

#include <functional>
#include <juce_audio_basics/juce_audio_basics.h>

// Converts audio to another sample rate with a filtered (windowed sinc) interpolator, so that
// converting down does not fold high frequencies back as false tones. JUCE's interpolators do
// not filter. Slow enough that it belongs on a background thread.
// Returns an empty buffer if shouldStop() became true.
juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& input,
    double fromRate,
    double toRate,
    const std::function<bool()>& shouldStop = [] { return false; });
