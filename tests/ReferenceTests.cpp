#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <helpers/AudioTestHelpers.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <reference/Resample.h>
#include <reference/ReferencePlayer.h>
#include <reference/SongDecoder.h>

using Catch::Approx;

namespace
{
    juce::AudioBuffer<float> makeSine (double frequency, double rate, double seconds, int numChannels = 2)
    {
        juce::AudioBuffer<float> buffer (numChannels, static_cast<int> (rate * seconds));

        for (int channel = 0; channel < numChannels; ++channel)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (channel, i, 0.5f * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate)));

        return buffer;
    }

    template <typename Format>
    void writeFile (const juce::File& file, const juce::AudioBuffer<float>& audio, double rate)
    {
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        const auto writer = Format().createWriterFor (stream,
            juce::AudioFormatWriterOptions {}.withSampleRate (rate).withNumChannels (audio.getNumChannels()).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        REQUIRE (writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()));
    }

    // A song whose every sample is 0.5 on the left and 0.25 on the right, at 1000 Hz.
    std::shared_ptr<const Song> makeFlatSong (int length)
    {
        auto song = std::make_shared<Song>();
        song->sampleRate = 1000.0;
        song->audio.setSize (2, length);
        juce::FloatVectorOperations::fill (song->audio.getWritePointer (0), 0.5f, length);
        juce::FloatVectorOperations::fill (song->audio.getWritePointer (1), 0.25f, length);
        return song;
    }
}

TEST_CASE ("Converting the sample rate keeps pitch and level", "[resample]")
{
    const auto from = GENERATE (44100.0, 48000.0, 96000.0);
    const auto to = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (from, to);

    const auto output = resample (makeSine (1000.0, from, 0.5), from, to);
    const auto expected = makeSine (1000.0, to, 0.5);

    REQUIRE (std::abs (output.getNumSamples() - expected.getNumSamples()) <= 1);

    // Away from the ends, where the filter has no neighbours to work with.
    float worst = 0.0f;

    for (int i = 500; i < output.getNumSamples() - 500; ++i)
        worst = juce::jmax (worst, std::abs (output.getSample (0, i) - expected.getSample (0, i)));

    CHECK (worst < 0.001f);
}

TEST_CASE ("Converting down removes what the new rate cannot hold", "[resample]")
{
    // Without a filter, 30 kHz at 96 kHz would come back as a 14.1 kHz tone at 44.1 kHz.
    const auto output = resample (makeSine (30000.0, 96000.0, 0.5), 96000.0, 44100.0);

    CHECK (output.getMagnitude (0, 500, output.getNumSamples() - 1000) < 0.0005f);
}

TEST_CASE ("Songs are read from WAV, AIFF and FLAC", "[decoder]")
{
    const juce::TemporaryFile wav (".wav"), aiff (".aiff"), flac (".flac");
    const auto audio = makeSine (440.0, 44100.0, 1.0);
    writeFile<juce::WavAudioFormat> (wav.getFile(), audio, 44100.0);
    writeFile<juce::AiffAudioFormat> (aiff.getFile(), audio, 44100.0);
    writeFile<juce::FlacAudioFormat> (flac.getFile(), audio, 44100.0);

    for (const auto& file : { wav.getFile(), aiff.getFile(), flac.getFile() })
    {
        CAPTURE (file.getFileExtension());
        juce::String error;
        const auto song = decodeSong (file, 48000.0, error);

        REQUIRE (song != nullptr);
        CHECK (error.isEmpty());
        CHECK (song->lengthSeconds() == Approx (1.0).margin (0.001));
        CHECK (song->audio.getNumChannels() == 2);
        CHECK (static_cast<int> (song->peaks.size()) == Song::numPeaks);
    }
}

TEST_CASE ("A file that cannot be read is reported", "[decoder]")
{
    const juce::TemporaryFile junk (".wav");
    junk.getFile().replaceWithText ("not audio");

    for (const auto& file : { junk.getFile(), juce::File::createTempFile (".wav") })
    {
        juce::String error;
        CHECK (decodeSong (file, 48000.0, error) == nullptr);
        CHECK (error.isNotEmpty());
    }
}

TEST_CASE ("The player loops the chosen part, fading at the join", "[player]")
{
    ReferencePlayer player;
    player.setSong (makeFlatSong (4000), 1.0, 2.0); // 1000 samples, with a 5 sample fade at 1000 Hz

    juce::AudioBuffer<float> output (2, 2500);
    player.process (output, 2500, {});

    for (const auto join : { 0, 1000, 2000 })
        CHECK (output.getSample (0, join) == 0.0f);

    CHECK (output.getSample (0, 999) == Approx (0.1f)); // one step from silence
    CHECK (output.getSample (0, 500) == 0.5f);
    CHECK (output.getSample (1, 1500) == 0.25f);
}

TEST_CASE ("The player with a mono output or no song", "[player]")
{
    ReferencePlayer player;
    juce::AudioBuffer<float> output (1, 100);
    output.setSample (0, 50, 1.0f);

    player.process (output, 100, {});
    CHECK (output.getMagnitude (0, 100) == 0.0f);

    player.setSong (makeFlatSong (4000), 0.0, 0.0);
    player.process (output, 100, {});
    CHECK (output.getSample (0, 50) == Approx (0.375f));
}

TEST_CASE ("Following the project", "[player]")
{
    auto song = std::make_shared<Song>();
    song->sampleRate = 1000.0;
    song->audio.setSize (1, 4000);

    for (int i = 0; i < 4000; ++i)
        song->audio.setSample (0, i, static_cast<float> (i) / 4000.0f);

    ReferencePlayer player;
    player.setSong (song, 1.0, 2.0); // the loop is not used when following
    juce::AudioBuffer<float> output (1, 100);

    player.process (output, 100, { true, true, 3000 });
    CHECK (output.getSample (0, 50) == Approx (3050.0f / 4000.0f));

    // Stopped: silence, reached by gliding rather than cutting.
    player.process (output, 100, { true, false, 3100 });
    CHECK (output.getSample (0, 0) > 0.5f);
    CHECK (output.getSample (0, 50) == 0.0f);

    // Past the end of the song, and before its start.
    for (const auto position : { 10000, -5000 })
    {
        player.process (output, 100, { true, true, position });
        CHECK (output.getSample (0, 50) == 0.0f);
    }
}
