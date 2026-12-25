#pragma once

// A short tap felt through a Force Touch trackpad. It does nothing on Windows and Linux,
// and nothing is felt when the user is on a mouse.
namespace Haptics
{
    enum class Pattern
    {
        generic, // a switch being flipped
        alignment, // something snapping into place
        levelChange // a step or an end stop
    };

   #if defined(__APPLE__)
    void perform (Pattern pattern);
   #else
    inline void perform (Pattern) {}
   #endif
}
