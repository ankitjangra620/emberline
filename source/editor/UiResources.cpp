#include "UiResources.h"
#include "BinaryData.h"

namespace
{
    const char* getMimeType (const juce::String& path)
    {
        const auto extension = path.fromLastOccurrenceOf (".", false, false).toLowerCase();

        if (extension == "html")
            return "text/html";
        if (extension == "js")
            return "text/javascript";
        if (extension == "css")
            return "text/css";
        if (extension == "json" || extension == "map")
            return "application/json";
        if (extension == "svg")
            return "image/svg+xml";
        if (extension == "png")
            return "image/png";
        if (extension == "woff2")
            return "font/woff2";
        if (extension == "ico")
            return "image/vnd.microsoft.icon";

        return "application/octet-stream";
    }

    std::vector<std::byte> toBytes (const void* data, size_t size)
    {
        std::vector<std::byte> bytes (size);
        std::memcpy (bytes.data(), data, size);
        return bytes;
    }

    // Shown when the UI has not been built yet.
    std::optional<juce::WebBrowserComponent::Resource> getMissingUiPage()
    {
        static constexpr char html[] =
            "<!doctype html><meta charset=utf-8><title>UI not built</title>"
            "<body style=\"font:15px system-ui;background:#16181d;color:#e8eaed;padding:24px\">"
            "<h3>The web UI has not been built</h3>"
            "<p>In a terminal, from the project folder:</p>"
            "<pre>cd ui\nnpm install\nnpm run build</pre>"
            "<p>Then rebuild the plugin.</p>";

        return juce::WebBrowserComponent::Resource { toBytes (html, sizeof (html) - 1), "text/html" };
    }
}

// The UI build writes a flat folder (index.html, index.js, index.css), because BinaryData
// remembers file names but not folders.
std::optional<juce::WebBrowserComponent::Resource> getUiResource (const juce::String& url)
{
    const auto path = url == "/" ? juce::String ("index.html")
                                 : url.fromFirstOccurrenceOf ("/", false, false)
                                       .upToFirstOccurrenceOf ("?", false, false);

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (juce::String (BinaryData::originalFilenames[i]) != path)
            continue;

        int size = 0;

        if (const auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            return juce::WebBrowserComponent::Resource { toBytes (data, (size_t) size), getMimeType (path) };
    }

    if (path == "index.html")
        return getMissingUiPage();

    return std::nullopt;
}
