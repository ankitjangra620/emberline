#include "Session.h"
#include "SongDecoder.h"

namespace
{
    bool isSlot (int slot) { return slot >= 0 && slot < Session::numSlots; }
}

Session::Session() : juce::Thread ("Reference loader")
{
}

Session::~Session()
{
    stopThread (10000);
}

//==============================================================================
void Session::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    referenceBlock.setSize (2, juce::jmax (1, maxBlockSize));
    output.prepare (sampleRate);
    meter.prepare (sampleRate);
    audioRate = sampleRate;

    const juce::ScopedLock guard (state);
    const auto channelsChanged = outputChannels != numChannels;
    outputChannels = numChannels;

    if (! juce::approximatelyEqual (sampleRate, projectRate))
    {
        projectRate = sampleRate;

        // Songs at the old rate would play at the wrong speed: read them again.
        for (auto& slot : slots)
        {
            // A missing file gets a fresh try, so its old message goes.
            if (slot.song == nullptr && slot.incoming == juce::File())
                slot.error.clear();

            slot.song = nullptr;
            slot.needsReload = slot.file != juce::File();
            ++slot.generation;
        }

        sendToPlayer();
        startLoading();
        changed();
    }
    else if (channelsChanged)
    {
        for (auto& slot : slots)
        {
            measure (slot);
            updateGain (slot);
        }

        sendGain();
        changed();
    }
}

void Session::process (juce::AudioBuffer<float>& buffer, bool playing, juce::int64 samplePosition) noexcept
{
    // Measured first: the buffer still holds your mix.
    meter.process (buffer, buffer.getNumChannels());

    if (referenceBlock.getNumSamples() == 0)
        return;

    ReferencePlayer::Transport transport;
    transport.follow = follow.load();
    transport.playing = playing;
    const auto nudge = static_cast<juce::int64> (std::llround (nudgeMs.load() * 0.001 * audioRate.load()));

    // Hosts may send more than they promised, so work in pieces that fit.
    for (int start = 0; start < buffer.getNumSamples(); start += referenceBlock.getNumSamples())
    {
        const auto length = juce::jmin (referenceBlock.getNumSamples(), buffer.getNumSamples() - start);
        transport.samplePosition = samplePosition + start + nudge;

        juce::AudioBuffer<float> block (referenceBlock.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), length);
        player.process (block, length, transport);
        output.process (buffer, block, start, length, hearingReference.load(), referenceGain.load(), static_cast<ListenMode> (listenMode.load()));
    }
}

//==============================================================================
void Session::load (int index, const juce::File& file, bool keepLoop)
{
    if (! isSlot (index))
        return;

    const juce::ScopedLock guard (state);
    auto& slot = slots[static_cast<size_t> (index)];
    slot.incoming = file;
    slot.incomingKeepsLoop = keepLoop;
    slot.error.clear();
    ++slot.generation;
    active = index;
    sendToPlayer();
    startLoading();
    changed();
}

void Session::selectSlot (int index)
{
    if (! isSlot (index))
        return;

    const juce::ScopedLock guard (state);

    if (active == index)
        return;

    active = index;
    sendToPlayer();
    changed();
}

void Session::setLoop (double startSeconds, double endSeconds)
{
    const juce::ScopedLock guard (state);
    auto& slot = slots[static_cast<size_t> (active)];

    if (slot.song == nullptr)
        return;

    slot.loopStart = startSeconds;
    slot.loopEnd = endSeconds;
    clampLoop (slot);
    measure (slot);
    updateGain (slot);
    player.setLoop (slot.loopStart, slot.loopEnd);
    sendGain();
    changed();
}

bool Session::match()
{
    if (! meter.isReady())
        return false;

    const auto loudness = meter.loudness();
    const juce::ScopedLock guard (state);

    if (locked || loudness <= Loudness::silence)
        return false;

    mixTarget = loudness;

    for (auto& slot : slots)
        updateGain (slot);

    sendGain();
    changed();
    return true;
}

void Session::setLocked (bool shouldBeLocked)
{
    const juce::ScopedLock guard (state);
    locked = shouldBeLocked;

    if (! locked)
        for (auto& slot : slots)
            updateGain (slot);

    sendGain();
    changed();
}

//==============================================================================
juce::ValueTree Session::save() const
{
    const juce::ScopedLock guard (state);

    juce::ValueTree tree ("EMBERLINE");
    tree.setProperty ("version", 1, nullptr);
    tree.setProperty ("active", active, nullptr);
    tree.setProperty ("mixLoudness", mixTarget, nullptr);
    tree.setProperty ("locked", locked, nullptr);
    tree.setProperty ("follow", follow.load(), nullptr);
    tree.setProperty ("nudgeMs", nudgeMs.load(), nullptr);

    for (int i = 0; i < numSlots; ++i)
    {
        const auto& slot = slots[static_cast<size_t> (i)];
        const auto file = slot.incoming != juce::File() ? slot.incoming : slot.file;

        if (file == juce::File())
            continue;

        juce::ValueTree child ("SONG");
        child.setProperty ("slot", i, nullptr);
        child.setProperty ("path", file.getFullPathName(), nullptr);

        // A new file that is still loading starts with the whole song, not the old one's loop.
        if (slot.incoming == juce::File() || slot.incomingKeepsLoop)
        {
            child.setProperty ("loopStart", slot.loopStart, nullptr);
            child.setProperty ("loopEnd", slot.loopEnd, nullptr);

            if (slot.hasMatchGain)
                child.setProperty ("gainDb", slot.matchGainDb, nullptr);
        }

        tree.appendChild (child, nullptr);
    }

    return tree;
}

void Session::restore (const juce::ValueTree& tree)
{
    if (! tree.hasType ("EMBERLINE"))
        return;

    const juce::ScopedLock guard (state);

    for (auto& slot : slots)
    {
        const auto generation = slot.generation + 1;
        slot = Slot {};
        slot.generation = generation;
    }

    active = juce::jlimit (0, numSlots - 1, static_cast<int> (tree.getProperty ("active", 0)));
    mixTarget = tree.getProperty ("mixLoudness", Loudness::silence);
    locked = tree.getProperty ("locked", false);
    follow = static_cast<bool> (tree.getProperty ("follow", false));
    nudgeMs = juce::jlimit (-10000, 10000, static_cast<int> (tree.getProperty ("nudgeMs", 0)));
    hearingReference = false;
    listenMode = 0;

    for (const auto& child : tree)
    {
        const int index = child.getProperty ("slot", -1);
        const auto path = child.getProperty ("path").toString();

        if (! isSlot (index) || ! juce::File::isAbsolutePath (path))
            continue;

        auto& slot = slots[static_cast<size_t> (index)];
        slot.file = juce::File (path);
        slot.needsReload = true;
        slot.loopStart = child.getProperty ("loopStart", 0.0);
        slot.loopEnd = child.getProperty ("loopEnd", 0.0);
        slot.hasMatchGain = child.hasProperty ("gainDb");
        slot.matchGainDb = child.getProperty ("gainDb", 0.0f);
    }

    sendToPlayer();
    startLoading();
    changed();
}

Session::Status Session::getStatus() const
{
    const juce::ScopedLock guard (state);
    Status status;

    for (size_t i = 0; i < slots.size(); ++i)
    {
        const auto& slot = slots[i];
        auto& out = status.slots[i];
        const auto file = slot.incoming != juce::File() ? slot.incoming : slot.file;

        out.name = file == juce::File() ? juce::String() : file.getFileNameWithoutExtension();
        out.loading = slot.incoming != juce::File() || slot.needsReload;
        out.missing = ! out.loading && slot.file != juce::File() && slot.song == nullptr;
        out.error = slot.error;
    }

    const auto& slot = slots[static_cast<size_t> (active)];
    status.active = active;

    if (slot.song != nullptr)
    {
        status.lengthSeconds = slot.song->lengthSeconds();
        status.loopStart = slot.loopStart;
        status.loopEnd = slot.loopEnd;
        status.peaks = slot.song->peaks;
        status.matched = slot.hasMatchGain;
        status.gainDb = effectiveGainDb (slot);
        status.limited = slot.hasMatchGain && status.gainDb < slot.matchGainDb - 0.05f;
    }

    status.locked = locked;
    status.hearingReference = hearingReference.load();
    status.listen = static_cast<ListenMode> (listenMode.load());
    status.follow = follow.load();
    status.nudgeMs = nudgeMs.load();
    status.mixSeconds = meter.secondsMeasured();
    return status;
}

//==============================================================================
void Session::startLoading()
{
    startThread(); // does nothing if it is already running
    notify();
}

void Session::clampLoop (Slot& slot) const
{
    const auto length = slot.song->lengthSeconds();
    const auto minLength = juce::jmin (ReferencePlayer::minLoopSeconds, length);

    if (slot.loopEnd <= 0.0)
        slot.loopEnd = length;

    slot.loopStart = juce::jlimit (0.0, length - minLength, slot.loopStart);
    slot.loopEnd = juce::jlimit (slot.loopStart + minLength, length, slot.loopEnd);
}

void Session::measure (Slot& slot) const
{
    if (slot.song == nullptr)
        return;

    const auto& audio = slot.song->audio;
    const auto rate = slot.song->sampleRate;
    const auto start = juce::jlimit (0, audio.getNumSamples() - 1, juce::roundToInt (slot.loopStart * rate));
    const auto length = juce::jlimit (1, audio.getNumSamples() - start, juce::roundToInt ((slot.loopEnd - slot.loopStart) * rate));

    slot.loudness = Loudness::measure (audio, start, length, outputChannels, rate);
    slot.peakDb = juce::Decibels::gainToDecibels (audio.getMagnitude (start, length), Loudness::silence);
}

void Session::updateGain (Slot& slot) const
{
    if (slot.song == nullptr || mixTarget <= Loudness::silence || slot.loudness <= Loudness::silence)
        return;

    if (locked && slot.hasMatchGain)
        return;

    slot.matchGainDb = mixTarget - slot.loudness;
    slot.hasMatchGain = true;
}

float Session::effectiveGainDb (const Slot& slot) const
{
    if (! slot.hasMatchGain)
        return 0.0f;

    if (slot.matchGainDb <= 0.0f)
        return slot.matchGainDb;

    return juce::jmax (0.0f, juce::jmin (slot.matchGainDb, boostCeilingDb - slot.peakDb));
}

void Session::sendGain()
{
    referenceGain = juce::Decibels::decibelsToGain (effectiveGainDb (slots[static_cast<size_t> (active)]), Loudness::silence);
}

void Session::sendToPlayer()
{
    const auto& slot = slots[static_cast<size_t> (active)];
    sendGain();
    player.setSong (slot.song, slot.loopStart, slot.loopEnd);
}

void Session::run()
{
    while (! threadShouldExit())
    {
        int index = -1, generation = 0;
        juce::File file;
        double rate = 0.0;

        {
            const juce::ScopedLock guard (state);

            for (int i = 0; i < numSlots && index < 0; ++i)
            {
                const auto& slot = slots[static_cast<size_t> (i)];

                if (slot.incoming != juce::File() || slot.needsReload)
                {
                    index = i;
                    generation = slot.generation;
                    file = slot.incoming != juce::File() ? slot.incoming : slot.file;
                    rate = projectRate;
                }
            }
        }

        if (index < 0)
        {
            wait (-1);
            continue;
        }

        auto& slot = slots[static_cast<size_t> (index)];
        const auto outdated = [this, &slot, generation] {
            const juce::ScopedLock guard (state);
            return threadShouldExit() || slot.generation != generation;
        };

        juce::String error;
        const auto song = decodeSong (file, rate, error, outdated);

        const juce::ScopedLock guard (state);

        if (threadShouldExit() || slot.generation != generation)
            continue;

        const auto isNew = slot.incoming != juce::File();
        const auto keepLoop = ! isNew || slot.incomingKeepsLoop;
        slot.incoming = juce::File();

        if (song != nullptr)
        {
            slot.file = file;
            slot.song = song;
            slot.needsReload = false;

            // Re-reading the old song must not wipe the message about a new one that failed.
            if (isNew)
                slot.error.clear();

            if (! keepLoop)
            {
                slot.loopStart = 0.0;
                slot.loopEnd = 0.0;
                slot.hasMatchGain = false;
            }

            clampLoop (slot);
            measure (slot);
            updateGain (slot);
        }
        else
        {
            slot.error = error;

            // A new file that fails leaves the old song alone (read again if the rate changed).
            // A stored file that fails keeps its path, so it can be found again.
            if (! isNew)
                slot.needsReload = false;
        }

        if (index == active)
            sendToPlayer();

        changed();
    }
}
