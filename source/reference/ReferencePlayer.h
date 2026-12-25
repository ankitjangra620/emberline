#pragma once

#include "Song.h"
#include <array>
#include <memory>

// Plays the reference song: either looping a part of it, or following the project's position.
// Whenever the sound would jump (new song, new loop, the project jumping or stopping) it glides
// from the last sample it played, so there is no click.
//
// The audio thread calls process(). The other methods are for other threads. The audio thread
// never waits and never frees a song: if a song is being swapped at that moment it plays one
// block of silence, and the old song is released by whoever swapped it.
class ReferencePlayer
{
public:
    static constexpr double fadeSeconds = 0.005;
    static constexpr double minLoopSeconds = 0.5;

    struct Transport
    {
        bool follow = false; // false: free loop, and the rest is ignored
        bool playing = false;
        juce::int64 samplePosition = 0; // project position, nudge included
    };

    // Swaps the song (nullptr for none) and starts at the beginning of the loop.
    void setSong (std::shared_ptr<const Song> newSong, double loopStartSeconds, double loopEndSeconds);

    // An end of 0 or less means "to the end of the song".
    void setLoop (double startSeconds, double endSeconds);

    // Overwrites the first numSamples of the buffer (1 or 2 channels).
    void process (juce::AudioBuffer<float>& buffer, int numSamples, const Transport& transport) noexcept;

private:
    juce::SpinLock lock; // guards the song and the loop
    std::shared_ptr<const Song> song;
    double loopStart = 0.0;
    double loopEnd = 0.0;
    bool swapped = false;

    // Audio thread only.
    juce::int64 position = 0;
    bool sounding = false;
    bool wasFollowing = false;
    std::array<float, 2> last {};
    std::array<float, 2> offset {};
    int glideLeft = 0;
    int glideLength = 240;
};
