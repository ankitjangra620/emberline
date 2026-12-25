#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>

TEST_CASE ("Plugin instance", "[instance]")
{
    PluginProcessor plugin;

    SECTION ("name")
    {
        CHECK (plugin.getName() == "Emberline");
    }

    SECTION ("program name")
    {
        // Steinberg's VST3 validator fails plugins whose programs have no name
        CHECK (plugin.getProgramName (0).isNotEmpty());
    }
}

TEST_CASE ("NaN checks survive fast math", "[fast math]")
{
    // volatile so this tests the NaN check, not constant folding
    volatile float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK (std::isnan (nan));
}
