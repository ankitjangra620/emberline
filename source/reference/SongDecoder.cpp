#include "SongDecoder.h"
#include "Resample.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
    // Longer files would take gigabytes of memory.
    constexpr double maxSeconds = 20.0 * 60.0;

    std::vector<float> findPeaks (const juce::AudioBuffer<float>& audio)
    {
        std::vector<float> peaks (Song::numPeaks, 0.0f);
        const auto length = static_cast<juce::int64> (audio.getNumSamples());

        for (int bar = 0; bar < Song::numPeaks; ++bar)
        {
            const auto start = static_cast<int> (length * bar / Song::numPeaks);
            const auto end = static_cast<int> (length * (bar + 1) / Song::numPeaks);
            peaks[static_cast<size_t> (bar)] = audio.getMagnitude (start, end - start);
        }

        const auto loudest = *std::max_element (peaks.begin(), peaks.end());

        if (loudest > 0.0f)
            for (auto& peak : peaks)
                peak /= loudest;

        return peaks;
    }
}

std::shared_ptr<const Song> decodeSong (const juce::File& file,
    double sampleRate,
    juce::String& error,
    const std::function<bool()>& shouldStop)
{
    const auto fail = [&error, &file] (const juce::String& reason) {
        error = file.getFileName() + ": " + reason;
        return nullptr;
    };

    if (! file.existsAsFile())
        return fail ("the file was not found");

    juce::AudioFormatManager formats;
    formats.registerFormat (new juce::WavAudioFormat(), true);
    formats.registerFormat (new juce::AiffAudioFormat(), false);
    formats.registerFormat (new juce::FlacAudioFormat(), false);

    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->numChannels == 0)
        return fail ("this is not a WAV, AIFF or FLAC file that can be read");

    if (reader->lengthInSamples <= 0)
        return fail ("the file is empty");

    if (static_cast<double> (reader->lengthInSamples) / reader->sampleRate > maxSeconds)
        return fail ("the file is longer than 20 minutes");

    const auto length = static_cast<int> (reader->lengthInSamples);
    juce::AudioBuffer<float> decoded (juce::jmin (2, static_cast<int> (reader->numChannels)), length);

    for (int position = 0; position < length; position += 65536)
    {
        if (shouldStop())
            return nullptr;

        if (! reader->read (&decoded, position, juce::jmin (65536, length - position), position, true, true))
            return fail ("the file is damaged");
    }

    auto song = std::make_shared<Song>();
    song->file = file;
    song->sampleRate = sampleRate;
    song->audio = resample (decoded, reader->sampleRate, sampleRate, shouldStop);

    if (shouldStop())
        return nullptr;

    if (song->audio.getNumSamples() == 0)
        return fail ("the file is too short");

    song->peaks = findPeaks (song->audio);
    return song;
}
