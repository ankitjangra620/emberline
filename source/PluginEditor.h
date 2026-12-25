#pragma once

#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

//==============================================================================
// The editor is a single web view. The UI itself lives in /ui (React + Vite).
//
// Two ways to get the page:
//   - Release (and Debug by default): the built UI embedded in the plugin as BinaryData.
//   - Debug only: if the PLUGIN_UI_URL environment variable is set (for example
//     http://localhost:5173), the editor loads the Vite dev server instead, so UI edits
//     show up live without rebuilding the C++.
class PluginEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor&);

    ~PluginEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Keeps the web view on our own page, so a link in the UI cannot navigate it away.
    class SinglePageBrowser final : public juce::WebBrowserComponent
    {
    public:
        SinglePageBrowser (const Options& options, juce::String devServerUrlIn)
            : WebBrowserComponent (options), devServerUrl (std::move (devServerUrlIn))
        {
        }

        bool pageAboutToLoad (const juce::String& newURL) override;

    private:
        juce::String devServerUrl;
    };

    // Tells the page about the session when something changed.
    void timerCallback() override;

    // What the page can ask for, by name (see makeBrowserOptions).
    juce::WebBrowserComponent::Options makeBrowserOptions();
    juce::var describeSession() const;
    void chooseSong (int slot, bool keepLoop);
    void markProjectChanged();

    PluginProcessor& processorRef;
    const juce::String devServerUrl;
    int sentRevision = -1;
    float sentMixSeconds = -1.0f;
    bool pageReady = false; // the page has asked for the state, so it can hear events
    std::unique_ptr<juce::FileChooser> chooser;
    SinglePageBrowser webView; // last, so it goes first: its functions use the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
