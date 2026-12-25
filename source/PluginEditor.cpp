#include "PluginEditor.h"
#include "Haptics.h"
#include "editor/UiResources.h"

namespace
{
    // Only Debug builds may load a page from a dev server. A shipped plugin never does.
    // This must be #if, not a plain if: JUCE defines JUCE_DEBUG only in Debug builds, so in a
    // Release build the name does not exist and the code would not compile.
    juce::String getDevServerUrl()
    {
       #if JUCE_DEBUG
        return juce::SystemStats::getEnvironmentVariable ("PLUGIN_UI_URL", {});
       #else
        return {};
       #endif
    }

    // Called by the page as haptic("generic" | "alignment" | "levelChange").
    void performHaptic (const juce::Array<juce::var>& arguments, juce::WebBrowserComponent::NativeFunctionCompletion complete)
    {
        const auto name = arguments.isEmpty() ? juce::String() : arguments[0].toString();

        Haptics::perform (name == "alignment"     ? Haptics::Pattern::alignment
                          : name == "levelChange" ? Haptics::Pattern::levelChange
                                                  : Haptics::Pattern::generic);
        complete ({});
    }
}

//==============================================================================
juce::WebBrowserComponent::Options PluginEditor::makeBrowserOptions()
{
    using Arguments = juce::Array<juce::var>;
    using Completion = juce::WebBrowserComponent::NativeFunctionCompletion;

    auto options = juce::WebBrowserComponent::Options {};

   #if JUCE_WINDOWS
    // The default Windows backend is Internet Explorer, which cannot run a modern UI.
    options = options.withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                     .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
                                                  .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory)));
   #endif

    // Allowing the dev server to reach our resources is a development convenience only.
    std::optional<juce::String> allowedOrigin;

    if (devServerUrl.isNotEmpty())
        allowedOrigin = juce::URL (devServerUrl).getOrigin();

    return options.withNativeIntegrationEnabled()
        .withNativeFunction ("haptic", performHaptic)
        .withNativeFunction ("getState", [this] (const Arguments&, Completion complete) {
            pageReady = true;
            complete (describeSession());
        })
        .withNativeFunction ("chooseSong", [this] (const Arguments& arguments, Completion complete) {
            if (arguments.size() == 2)
                chooseSong (arguments[0], arguments[1]);

            complete ({});
        })
        .withNativeFunction ("command", [this] (const Arguments& arguments, Completion complete) {
            auto& session = processorRef.reference;
            const auto name = arguments.isEmpty() ? juce::String() : arguments[0].toString();
            const auto value = arguments.size() > 1 ? arguments[1] : juce::var();

            if (name == "selectSlot")
                session.selectSlot (value);
            else if (name == "setLoop" && arguments.size() == 3)
                session.setLoop (arguments[1], arguments[2]);
            else if (name == "match")
                session.match();
            else if (name == "setLocked")
                session.setLocked (value);
            else if (name == "setReference")
                session.setHearingReference (value);
            else if (name == "setListen")
                session.setListenMode (static_cast<ListenMode> (juce::jlimit (0, 3, static_cast<int> (value))));
            else if (name == "setFollow")
                session.setFollow (value);
            else if (name == "setNudge")
                session.setNudgeMs (value);

            // Which side and listening mode are not stored in the project.
            if (name != "setReference" && name != "setListen")
                markProjectChanged();

            complete ({});
        })
        .withResourceProvider ([] (const auto& url) { return getUiResource (url); }, allowedOrigin);
}

juce::var PluginEditor::describeSession() const
{
    const auto status = processorRef.reference.getStatus();

    juce::Array<juce::var> slots;

    for (const auto& slot : status.slots)
    {
        auto* object = new juce::DynamicObject();
        object->setProperty ("name", slot.name);
        object->setProperty ("loading", slot.loading);
        object->setProperty ("missing", slot.missing);
        object->setProperty ("error", slot.error);
        slots.add (juce::var (object));
    }

    juce::Array<juce::var> peaks;

    for (const auto peak : status.peaks)
        peaks.add (peak);

    auto* object = new juce::DynamicObject();
    object->setProperty ("slots", slots);
    object->setProperty ("active", status.active);
    object->setProperty ("lengthSeconds", status.lengthSeconds);
    object->setProperty ("loopStart", status.loopStart);
    object->setProperty ("loopEnd", status.loopEnd);
    object->setProperty ("peaks", peaks);
    object->setProperty ("matched", status.matched);
    object->setProperty ("gainDb", status.gainDb);
    object->setProperty ("limited", status.limited);
    object->setProperty ("locked", status.locked);
    object->setProperty ("reference", status.hearingReference);
    object->setProperty ("listen", static_cast<int> (status.listen));
    object->setProperty ("follow", status.follow);
    object->setProperty ("nudgeMs", status.nudgeMs);
    object->setProperty ("mixSeconds", status.mixSeconds);
    return juce::var (object);
}

void PluginEditor::chooseSong (int slot, bool keepLoop)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a reference song",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac");

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, slot, keepLoop] (const juce::FileChooser& result) {
            if (const auto file = result.getResult(); file != juce::File())
            {
                processorRef.reference.load (slot, file, keepLoop);
                markProjectChanged();
            }
        });
}

// Tells the host there is something new to save.
void PluginEditor::markProjectChanged()
{
    processorRef.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails {}.withNonParameterStateChanged (true));
}

//==============================================================================
bool PluginEditor::SinglePageBrowser::pageAboutToLoad (const juce::String& newURL)
{
    if (newURL.startsWith (getResourceProviderRoot()))
        return true;

    return devServerUrl.isNotEmpty() && newURL.startsWith (devServerUrl);
}

//==============================================================================
PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      devServerUrl (getDevServerUrl()),
      webView (makeBrowserOptions(), devServerUrl)
{
    addAndMakeVisible (webView);

    webView.goToURL (devServerUrl.isNotEmpty() ? devServerUrl
                                               : juce::WebBrowserComponent::getResourceProviderRoot());

    setSize (760, 540);
    startTimerHz (10);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
}

void PluginEditor::timerCallback()
{
    const auto revision = processorRef.reference.getRevision();
    const auto mixSeconds = processorRef.reference.getStatus().mixSeconds;

    // The page only hears events once it has loaded and while it is on screen, so wait until then.
    if ((revision == sentRevision && juce::exactlyEqual (mixSeconds, sentMixSeconds)) || ! pageReady || ! isShowing())
        return;

    sentRevision = revision;
    sentMixSeconds = mixSeconds;
    webView.emitEventIfBrowserIsVisible ("session", describeSession());
}

void PluginEditor::paint (juce::Graphics& g)
{
    // Visible only for a moment while the web view loads. Matches the UI's background.
    g.fillAll (juce::Colour (0xff17132b));
}

void PluginEditor::resized()
{
    webView.setBounds (getLocalBounds());
}
