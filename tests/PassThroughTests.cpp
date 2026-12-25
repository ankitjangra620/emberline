#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstring>
#include <helpers/AudioTestHelpers.h>

TEST_CASE ("The mix comes out exactly as it went in", "[pass-through]")
{
    const auto channels = GENERATE (1, 2);
    const auto offline = GENERATE (false, true);
    CAPTURE (channels, offline);

    PluginProcessor plugin;
    const auto set = juce::AudioChannelSet::canonicalChannelSet (channels);
    REQUIRE (plugin.setBusesLayout ({ { set }, { set } }));
    plugin.setNonRealtime (offline);
    plugin.prepareToPlay (TestHelpers::sampleRate, TestHelpers::blockSize);

    juce::Random random (1);
    juce::MidiBuffer midi;

    for (int block = 0; block < 10; ++block)
    {
        auto buffer = TestHelpers::makeNoise (channels, random);
        const auto input = buffer;

        plugin.processBlock (buffer, midi);

        for (int channel = 0; channel < channels; ++channel)
            REQUIRE (std::memcmp (buffer.getReadPointer (channel), input.getReadPointer (channel), sizeof (float) * (size_t) TestHelpers::blockSize) == 0);
    }
}

TEST_CASE ("The plugin adds no delay", "[pass-through]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (TestHelpers::sampleRate, TestHelpers::blockSize);

    CHECK (plugin.getLatencySamples() == 0);
}
