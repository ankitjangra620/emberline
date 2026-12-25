#include "Haptics.h"
#import <AppKit/AppKit.h>

void Haptics::perform (Pattern pattern)
{
    const auto native = pattern == Pattern::alignment     ? NSHapticFeedbackPatternAlignment
                        : pattern == Pattern::levelChange ? NSHapticFeedbackPatternLevelChange
                                                          : NSHapticFeedbackPatternGeneric;

    [[NSHapticFeedbackManager defaultPerformer] performFeedbackPattern: native
                                                       performanceTime: NSHapticFeedbackPerformanceTimeNow];
}
