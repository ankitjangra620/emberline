import * as Juce from "@juce-framework/webview";
import { isBrowserPreview } from "./juce/mockJuce";

export type HapticPattern = "generic" | "alignment" | "levelChange";

const native = isBrowserPreview ? null : Juce.getNativeFunction("haptic");

// Asks the plugin to tap the trackpad (macOS only, see source/Haptics.h).
export function haptic(pattern: HapticPattern) {
  void native?.(pattern);
}
