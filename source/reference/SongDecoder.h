#pragma once

#include "Song.h"
#include <functional>
#include <memory>

// Reads a WAV, AIFF or FLAC file and converts it to `sampleRate`.
// Returns nullptr and fills `error` if that fails, or if shouldStop() became true.
// Reads files and allocates: never call it on the audio thread.
std::shared_ptr<const Song> decodeSong (const juce::File& file,
    double sampleRate,
    juce::String& error,
    const std::function<bool()>& shouldStop = [] { return false; });
