#pragma once

#include "Loudness.h"
#include "OutputStage.h"
#include "ReferencePlayer.h"
#include <atomic>
#include <juce_data_structures/juce_data_structures.h>

// Everything about comparing with reference songs: the four slots, loading, loudness matching,
// the switches, saving, and the audio itself. Only process() may be called on the audio thread.
class Session : private juce::Thread
{
public:
    static constexpr int numSlots = 4;
    static constexpr float boostCeilingDb = -1.0f; // a boost never takes a song's peak above this

    struct SlotStatus
    {
        juce::String name; // empty if the slot is empty
        bool loading = false;
        bool missing = false; // the saved file could not be read
        juce::String error;
    };

    struct Status
    {
        std::array<SlotStatus, numSlots> slots;
        int active = 0;
        // About the song in the active slot.
        double lengthSeconds = 0.0;
        double loopStart = 0.0;
        double loopEnd = 0.0;
        std::vector<float> peaks;
        bool matched = false;
        float gainDb = 0.0f;
        bool limited = false; // the boost was cut to stay under the ceiling

        bool locked = false;
        bool hearingReference = false;
        ListenMode listen = ListenMode::stereo;
        bool follow = false;
        int nudgeMs = 0;
        float mixSeconds = 0.0f; // of the 10 needed before Match works
    };

    Session();
    ~Session() override;

    //==============================================================================
    // Audio. `samplePosition` is the project's position, used when following.
    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void process (juce::AudioBuffer<float>& buffer, bool playing, juce::int64 samplePosition) noexcept;

    //==============================================================================
    // Loads in the background. keepLoop is for finding a moved file again.
    void load (int slot, const juce::File& file, bool keepLoop = false);
    void selectSlot (int slot);
    void setLoop (double startSeconds, double endSeconds); // of the active song
    bool match(); // false if there is not yet 10 seconds of mix, or it is locked
    void setLocked (bool shouldBeLocked);
    void setHearingReference (bool shouldHear) { hearingReference = shouldHear; changed(); }
    void setListenMode (ListenMode mode) { listenMode = static_cast<int> (mode); changed(); }
    void setFollow (bool shouldFollow) { follow = shouldFollow; changed(); }
    void setNudgeMs (int ms) { nudgeMs = juce::jlimit (-10000, 10000, ms); changed(); }

    // What is stored in the project. Not which side or listening mode you had on:
    // a project always reopens on your mix in Stereo, so nobody exports the wrong thing.
    juce::ValueTree save() const;
    void restore (const juce::ValueTree& tree);

    Status getStatus() const;
    // Goes up every time something in getStatus(), other than mixSeconds, changes.
    int getRevision() const noexcept { return revision.load(); }

private:
    struct Slot
    {
        juce::File file; // what the slot holds
        juce::File incoming; // a new file being loaded into it
        bool incomingKeepsLoop = false;
        bool needsReload = false; // `file` has to be read (again)
        std::shared_ptr<const Song> song;
        juce::String error;
        double loopStart = 0.0;
        double loopEnd = 0.0;
        float loudness = Loudness::silence; // of the loop
        float peakDb = Loudness::silence; // of the loop
        float matchGainDb = 0.0f;
        bool hasMatchGain = false;
        int generation = 0; // goes up when a load in progress becomes pointless
    };

    void run() override;
    void changed() noexcept { ++revision; }
    void startLoading();
    // These need `state` to be locked.
    void clampLoop (Slot& slot) const;
    void measure (Slot& slot) const;
    void updateGain (Slot& slot) const;
    float effectiveGainDb (const Slot& slot) const;
    void sendToPlayer();
    void sendGain();

    ReferencePlayer player;
    OutputStage output;
    Loudness::Meter meter;
    juce::AudioBuffer<float> referenceBlock; // audio thread scratch

    mutable juce::CriticalSection state; // guards everything down to revision
    std::array<Slot, numSlots> slots;
    int active = 0;
    double projectRate = 44100.0;
    int outputChannels = 2;
    float mixTarget = Loudness::silence; // the mix loudness that Match stored
    bool locked = false;

    std::atomic<int> revision { 0 };
    std::atomic<bool> hearingReference { false };
    std::atomic<int> listenMode { 0 };
    std::atomic<bool> follow { false };
    std::atomic<int> nudgeMs { 0 };
    std::atomic<float> referenceGain { 1.0f };
    std::atomic<double> audioRate { 44100.0 };
};
