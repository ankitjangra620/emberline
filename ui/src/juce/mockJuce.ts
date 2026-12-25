// Lets the UI run in a normal browser tab (npm run dev, then open the URL in Chrome or Safari).
//
// Inside the plugin, JUCE defines window.__JUCE__ before the page loads and this file does nothing.
// In a plain browser it is undefined, so we install an empty stand-in. Import this file before
// anything that imports @juce-framework/webview, because that package reads window.__JUCE__ as
// soon as it loads.

export const isBrowserPreview = typeof (window as Window & { __JUCE__?: unknown }).__JUCE__ === "undefined";

if (isBrowserPreview) {
  Object.assign(window, {
    __JUCE__: {
      initialisationData: {
        __juce__platform: ["browser"],
        __juce__functions: [],
        __juce__registeredGlobalEventIds: [],
        __juce__sliders: [],
        __juce__toggles: [],
        __juce__comboBoxes: [],
      },
      postMessage() {},
    },
  });
}
