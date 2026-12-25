#include <PluginProcessor.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <juce_audio_formats/juce_audio_formats.h>

using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 480;

    float fromDb (float db) { return juce::Decibels::decibelsToGain (db); }

    // A stereo 1 kHz tone. The same on both sides unless a right level is given.
    juce::AudioBuffer<float> makeTone (double seconds, float level, float rightLevel = -1.0f, double sampleRate = rate)
    {
        juce::AudioBuffer<float> buffer (2, static_cast<int> (sampleRate * seconds));

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto value = static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / sampleRate));
            buffer.setSample (0, i, level * value);
            buffer.setSample (1, i, (rightLevel < 0.0f ? level : rightLevel) * value);
        }

        return buffer;
    }

    struct WavFile
    {
        explicit WavFile (const juce::AudioBuffer<float>& audio)
        {
            std::unique_ptr<juce::OutputStream> stream = file.getFile().createOutputStream();
            const auto writer = juce::WavAudioFormat().createWriterFor (stream,
                juce::AudioFormatWriterOptions {}.withSampleRate (rate).withNumChannels (audio.getNumChannels()).withBitsPerSample (24));
            REQUIRE (writer != nullptr);
            REQUIRE (writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()));
        }

        const juce::TemporaryFile file { ".wav" };
    };

    void waitUntilLoaded (const Session& session)
    {
        const auto loading = [&session] {
            for (const auto& slot : session.getStatus().slots)
                if (slot.loading)
                    return true;

            return false;
        };

        for (int i = 0; i < 2000 && loading(); ++i)
            juce::Thread::sleep (5);

        REQUIRE_FALSE (loading());
    }

    // Sends `mix` through the plugin block by block and returns what came out.
    juce::AudioBuffer<float> run (PluginProcessor& plugin, const juce::AudioBuffer<float>& mix)
    {
        juce::AudioBuffer<float> output (mix);
        juce::MidiBuffer midi;

        for (int start = 0; start < output.getNumSamples(); start += blockSize)
        {
            const auto length = juce::jmin (blockSize, output.getNumSamples() - start);
            juce::AudioBuffer<float> block (output.getArrayOfWritePointers(), 2, start, length);
            plugin.processBlock (block, midi);
        }

        return output;
    }

    bool identical (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        for (int channel = 0; channel < a.getNumChannels(); ++channel)
            for (int i = 0; i < a.getNumSamples(); ++i)
                if (! juce::exactlyEqual (a.getSample (channel, i), b.getSample (channel, i)))
                    return false;

        return true;
    }
}

TEST_CASE ("Loudness of known test signals", "[loudness]")
{
    // EBU Tech 3341: a stereo 1 kHz tone at -23 dBFS reads -23 LUFS.
    const auto sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const auto tone = makeTone (10.0, fromDb (-23.0f), -1.0f, sampleRate);

    CHECK (Loudness::measure (tone, 0, tone.getNumSamples(), 2, sampleRate) == Approx (-23.0f).margin (0.1));

    // Silence afterwards is gated out.
    auto padded = tone;
    padded.setSize (2, tone.getNumSamples() * 2, true, true);
    CHECK (Loudness::measure (padded, 0, padded.getNumSamples(), 2, sampleRate) == Approx (-23.0f).margin (0.1));
}

TEST_CASE ("The mix meter needs ten seconds of sound", "[loudness]")
{
    Loudness::Meter meter;
    meter.prepare (rate);

    const auto tone = makeTone (6.0, fromDb (-20.0f));
    juce::AudioBuffer<float> quiet (2, static_cast<int> (rate * 30.0));
    quiet.clear();

    meter.process (tone, 2);
    meter.process (quiet, 2);
    CHECK_FALSE (meter.isReady());
    CHECK (meter.secondsMeasured() == Approx (6.0f).margin (0.2));

    meter.process (tone, 2);
    CHECK (meter.isReady());
    CHECK (meter.loudness() == Approx (-20.0f).margin (0.2));
}

TEST_CASE ("Match makes both sides equally loud", "[match]")
{
    // The song is 14 dB louder than the mix, or 14 dB quieter.
    const auto songDb = GENERATE (-6.0f, -34.0f);
    CAPTURE (songDb);

    const WavFile song (makeTone (3.0, fromDb (songDb)));
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, blockSize);
    auto& session = plugin.reference;
    session.load (0, song.file.getFile());
    waitUntilLoaded (session);

    CHECK_FALSE (session.match()); // nothing heard yet

    const auto mix = makeTone (11.0, fromDb (-20.0f));
    CHECK (identical (run (plugin, mix), mix));
    REQUIRE (session.match());
    CHECK (session.getStatus().gainDb == Approx (-20.0f - songDb).margin (0.2));

    session.setHearingReference (true);
    const auto heard = run (plugin, mix);
    CHECK (Loudness::measure (heard, blockSize * 10, heard.getNumSamples() - blockSize * 10, 2, rate) == Approx (-20.0f).margin (0.5));
}

TEST_CASE ("A boost is limited, and Lock holds the setting", "[match]")
{
    // Quiet overall but with one loud click, so there is little room to turn it up.
    auto audio = makeTone (3.0, fromDb (-40.0f));
    audio.setSample (0, 24000, 0.5f);
    const WavFile song (audio);

    PluginProcessor plugin;
    plugin.prepareToPlay (rate, blockSize);
    auto& session = plugin.reference;
    session.load (0, song.file.getFile());
    waitUntilLoaded (session);
    run (plugin, makeTone (11.0, fromDb (-10.0f)));
    REQUIRE (session.match());

    CHECK (session.getStatus().limited);
    session.setHearingReference (true);
    const auto heard = run (plugin, makeTone (4.0, fromDb (-10.0f)));
    CHECK (heard.getMagnitude (blockSize * 10, heard.getNumSamples() - blockSize * 10) <= fromDb (-1.0f) + 0.001f);

    session.setLocked (true);
    CHECK_FALSE (session.match());

    // Away from the click there is more room, but the locked gain stays what Match chose.
    session.setLoop (1.0, 2.0);
    CHECK (session.getStatus().gainDb == Approx (30.0f).margin (0.3));
}

TEST_CASE ("Switching a hundred times makes no clicks", "[switch]")
{
    const WavFile song (makeTone (2.0, 0.5f));
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, blockSize);
    plugin.reference.load (0, song.file.getFile());
    waitUntilLoaded (plugin.reference);

    juce::AudioBuffer<float> mix (2, blockSize);
    juce::MidiBuffer midi;
    auto previous = 0.3f;
    auto biggestStep = 0.0f;

    for (int i = 0; i < 100; ++i)
    {
        plugin.reference.setHearingReference (i % 2 == 0);
        juce::FloatVectorOperations::fill (mix.getWritePointer (0), 0.3f, blockSize);
        juce::FloatVectorOperations::fill (mix.getWritePointer (1), 0.3f, blockSize);
        plugin.processBlock (mix, midi);

        for (int sample = 0; sample < blockSize; ++sample)
        {
            biggestStep = juce::jmax (biggestStep, std::abs (mix.getSample (0, sample) - previous));
            previous = mix.getSample (0, sample);
        }
    }

    // The tone itself moves 0.066 per sample. A hard switch would jump by up to 0.8.
    CHECK (biggestStep < 0.08f);
}

TEST_CASE ("Listening modes apply to what you hear", "[listen]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, blockSize);
    const auto mix = makeTone (0.1, 0.5f, 0.1f);
    const auto last = mix.getNumSamples() - 12; // a sample at the tone's peak

    const auto check = [&] (ListenMode mode, float left, float right) {
        plugin.reference.setListenMode (mode);
        const auto heard = run (plugin, mix);
        CHECK (heard.getSample (0, last) == Approx (left * mix.getSample (0, last) / 0.5f).margin (0.001));
        CHECK (heard.getSample (1, last) == Approx (right * mix.getSample (0, last) / 0.5f).margin (0.001));
    };

    check (ListenMode::mono, 0.3f, 0.3f);
    check (ListenMode::mid, 0.3f, 0.3f);
    check (ListenMode::side, 0.2f, 0.2f);

    plugin.reference.setListenMode (ListenMode::stereo);
    run (plugin, mix);
    CHECK (identical (run (plugin, mix), mix));
}

TEST_CASE ("An offline export holds only your mix", "[pass-through]")
{
    const WavFile song (makeTone (1.0, 0.8f));
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, blockSize);
    plugin.reference.load (0, song.file.getFile());
    waitUntilLoaded (plugin.reference);

    plugin.reference.setHearingReference (true);
    plugin.reference.setListenMode (ListenMode::side);
    plugin.setNonRealtime (true);

    const auto mix = makeTone (0.5, 0.2f, 0.1f);
    CHECK (identical (run (plugin, mix), mix));
}

TEST_CASE ("A project reopens with its songs, on your mix", "[state]")
{
    const WavFile first (makeTone (3.0, 0.5f)), second (makeTone (3.0, 0.1f));
    juce::MemoryBlock saved;

    {
        PluginProcessor plugin;
        plugin.prepareToPlay (rate, blockSize);
        auto& session = plugin.reference;
        session.load (0, first.file.getFile());
        session.load (2, second.file.getFile());
        waitUntilLoaded (session);
        run (plugin, makeTone (11.0, fromDb (-20.0f)));
        REQUIRE (session.match());
        session.setLoop (0.5, 2.0);
        session.setLocked (true);
        session.setFollow (true);
        session.setNudgeMs (-30);
        session.setHearingReference (true);
        session.setListenMode (ListenMode::mono);
        plugin.getStateInformation (saved);
    }

    second.file.getFile().deleteFile(); // as if it had been moved

    PluginProcessor plugin;
    plugin.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    plugin.prepareToPlay (rate, blockSize);
    auto& session = plugin.reference;
    waitUntilLoaded (session);
    const auto status = session.getStatus();

    CHECK (status.active == 2);
    CHECK (status.slots[2].missing);
    CHECK (status.slots[2].error.isNotEmpty());
    CHECK (status.slots[0].name == first.file.getFile().getFileNameWithoutExtension());
    CHECK (status.locked);
    CHECK (status.follow);
    CHECK (status.nudgeMs == -30);
    CHECK_FALSE (status.hearingReference);
    CHECK (status.listen == ListenMode::stereo);

    session.selectSlot (0);
    CHECK (session.getStatus().matched);

    // Finding the moved file keeps the loop.
    const WavFile found (makeTone (3.0, 0.1f));
    session.load (2, found.file.getFile(), true);
    waitUntilLoaded (session);
    CHECK_FALSE (session.getStatus().slots[2].missing);
    CHECK (session.getStatus().loopStart == Approx (0.5));
    CHECK (session.getStatus().loopEnd == Approx (2.0));
}

TEST_CASE ("Songs survive a sample rate change and bad files", "[session]")
{
    const WavFile song (makeTone (2.0, 0.5f));
    const juce::TemporaryFile junk (".wav");
    junk.getFile().replaceWithText ("not audio");

    Session session;
    session.prepare (rate, blockSize, 2);
    session.load (0, song.file.getFile());
    waitUntilLoaded (session);
    session.setLoop (0.5, 1.5);

    session.load (0, junk.getFile());
    session.prepare (96000.0, blockSize, 2);
    waitUntilLoaded (session);

    CHECK (session.getStatus().slots[0].error.isNotEmpty());
    CHECK_FALSE (session.getStatus().slots[0].missing);
    CHECK (session.getStatus().loopStart == Approx (0.5));

    juce::AudioBuffer<float> buffer (2, blockSize);
    buffer.clear();
    session.setHearingReference (true);

    for (int i = 0; i < 4; ++i)
        session.process (buffer, false, 0);

    CHECK (buffer.getMagnitude (0, blockSize) > 0.4f);
}
