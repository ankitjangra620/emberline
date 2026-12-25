#include "ReferencePlayer.h"

void ReferencePlayer::setSong (std::shared_ptr<const Song> newSong, double loopStartSeconds, double loopEndSeconds)
{
    {
        const juce::SpinLock::ScopedLockType guard (lock);
        song.swap (newSong);
        loopStart = loopStartSeconds;
        loopEnd = loopEndSeconds;
        swapped = true;
    }

    // newSong now holds the old song, which is freed here, outside the lock.
}

void ReferencePlayer::setLoop (double startSeconds, double endSeconds)
{
    const juce::SpinLock::ScopedLockType guard (lock);
    loopStart = startSeconds;
    loopEnd = endSeconds;
}

void ReferencePlayer::process (juce::AudioBuffer<float>& buffer, int numSamples, const Transport& transport) noexcept
{
    buffer.clear (0, numSamples);

    const juce::SpinLock::ScopedTryLockType guard (lock);

    if (! guard.isLocked())
    {
        last = {};
        return;
    }

    auto jumped = false;
    juce::int64 length = 0, start = 0, end = 0, fade = 1;

    if (song != nullptr)
    {
        const auto rate = song->sampleRate;
        length = song->audio.getNumSamples();
        glideLength = juce::jmax (1, static_cast<int> (fadeSeconds * rate));

        if (transport.follow)
        {
            end = length;
        }
        else
        {
            // The loop in samples, kept inside the song.
            const auto minLength = juce::jmin (length, static_cast<juce::int64> (minLoopSeconds * rate));
            start = juce::jlimit (juce::int64 (0), length - minLength, static_cast<juce::int64> (std::llround (loopStart * rate)));
            end = loopEnd > 0.0 ? juce::jlimit (start + minLength, length, static_cast<juce::int64> (std::llround (loopEnd * rate))) : length;
        }

        fade = juce::jmax (juce::int64 (1), juce::jmin (static_cast<juce::int64> (glideLength), (end - start) / 2));
    }

    if (swapped)
    {
        swapped = false;
        position = start;
        jumped = true;
    }

    if (transport.follow)
    {
        jumped = jumped || ! wasFollowing || sounding != transport.playing || (transport.playing && position != transport.samplePosition);
        position = transport.samplePosition;
    }
    else if (song != nullptr && (wasFollowing || position < start || position >= end))
    {
        position = start;
        jumped = true;
    }

    wasFollowing = transport.follow;
    sounding = ! transport.follow || transport.playing;

    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    for (int i = 0; i < numSamples; ++i)
    {
        std::array<float, 2> sample {};

        if (song != nullptr && sounding)
        {
            if (! transport.follow && position >= end)
                position = start;

            if (position >= start && position < end)
            {
                const auto index = static_cast<int> (position);
                const auto gain = juce::jmin (1.0f, static_cast<float> (juce::jmin (position - start, end - position)) / static_cast<float> (fade));
                const auto left = song->audio.getSample (0, index);
                const auto right = song->audio.getSample (song->audio.getNumChannels() - 1, index);

                sample = numChannels == 1 ? std::array<float, 2> { gain * 0.5f * (left + right), 0.0f }
                                          : std::array<float, 2> { gain * left, gain * right };
            }

            ++position;
        }

        if (jumped)
        {
            jumped = false;
            offset = { last[0] - sample[0], last[1] - sample[1] };
            glideLeft = glideLength;
        }

        if (glideLeft > 0)
        {
            const auto amount = static_cast<float> (glideLeft--) / static_cast<float> (glideLength);
            sample[0] += offset[0] * amount;
            sample[1] += offset[1] * amount;
        }

        for (int channel = 0; channel < numChannels; ++channel)
            buffer.setSample (channel, i, sample[static_cast<size_t> (channel)]);

        last = sample;
    }
}
