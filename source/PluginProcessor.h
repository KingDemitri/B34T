#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Params.h"

// options that apply to every instance (the logo menu), kept in Documents/B34T/settings.xml
namespace BtSettings
{
juce::File folder();
juce::File presetsFolder();
juce::File midiFolder();
bool helpTips();
void setHelpTips (bool);
bool hasDefaultScale();
float defaultScale();
void setDefaultScale (float);
}

// what the editor shows of the bar that's playing
struct UiBar
{
    static constexpr int kMax = 192;
    int64_t index = -1;
    double length = 4.0;
    bool isB = false, fill = false;
    int num = 4, den = 4;
    std::array<int, bt::kRoles> n {};
    std::array<std::array<float, kMax>, bt::kRoles> pos {}, vel {};
};

class BtProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    BtProcessor();
    ~BtProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "B34T"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return tailSec.load(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    void setParam (const juce::String& id, float plainValue);
    float getParam (const juce::String& id) const;
    int getInt (const juce::String& id) const { return (int) std::lround (getParam (id)); }

    // ---- style choice (the UI's style and sister buttons: also sets the style's tempo and swing)
    void selectStyle (int style, int sister);
    juce::StringArray sisterNames() const;

    // ---- patterns: the role's base pattern, and your edits (message thread)
    bt::RolePattern basePattern (int role) const;
    bool hasCustom (int role) const;
    void setCustom (int role, const bt::RolePattern&);
    void clearCustom (int role);
    void clearAllCustom();

    // ---- meter groupings ("3+2+2"), per time signature
    juce::String getGroups (bool b) const;
    bool setGroups (bool b, const juce::String&); // false: doesn't add up (kept as typed, but automatic grouping is used)
    bool groupsValid (bool b) const;

    // ---- sounds (message thread)
    juce::String addFiles (int role, const juce::Array<juce::File>& filesOrFolders);
    void clearRole (int role);
    bt::PoolPtr currentPools() const;
    juce::StringArray poolNames (int role) const;
    void collectGarbage();
    static bool isAudioFile (const juce::File&);

    // ---- presets
    struct FactoryPreset
    {
        juce::String category, name;
        std::vector<std::pair<const char*, float>> values;
        juce::String groupsA, groupsB;
    };
    static const std::vector<FactoryPreset>& factoryPresets();
    void applyFactoryPreset (int i);
    void resetGroove();
    void resetToDefaults();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File&);
    juce::String getPresetName() const { const juce::ScopedLock l (stateLock); return presetName; }
    void setPresetInfo (const juce::String& name, int factory) { { const juce::ScopedLock l (stateLock); presetName = name; factoryIndex = factory; } ++stateVersion; }
    std::atomic<int> factoryIndex { -1 };

    // ---- one-click changes
    void mutate();
    void randomizeAll();

    // ---- MIDI export: writes the next `bars` bars (from bar 1) to a file
    juce::File writeMidi (int bars, const juce::File& dest = {}) const;
    int midiBars = 8;

    // ---- what the editor shows
    std::atomic<float> editorScale { 1.0f };
    bool scaleFromProject = false;
    std::atomic<int> stateVersion { 0 };
    std::atomic<int64_t> playingBar { -1 };
    std::atomic<float> barPhase { -1.0f };
    std::atomic<bool> playingB { false };
    std::atomic<int> roleFlash[bt::kRoles] {};
    bool readUiBar (UiBar& out) const;
    juce::String takeMessage();
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    void playUiHit (int role);
    std::atomic<float> hostBpm { 140.0f };

    // ---- undo / redo (message thread). Every edit you make in the plugin becomes one step; ~1000 are kept.
    bool undo();
    bool redo();
    bool canUndo() const { return historyPos > 0; }
    bool canRedo() const { return historyPos >= 0 && historyPos + 1 < (int) history.size(); }
    void noteUserActivity() { userTouched = true; }
    void checkpoint (bool userEdit = true) { const juce::ScopedLock l (stateLock); captureIfChanged (userEdit); }
    int historySize() const { return (int) history.size(); }
    static constexpr int maxHistory = 1000;

    PlugParams snapshotParams() const;
    bt::TimeSpec timeSpecFor (const PlugParams&) const;
    bt::GenSettings genSettingsFor (const PlugParams&) const;

private:
    static BusesProperties makeBuses();
    struct Extra
    {
        std::array<bt::RolePattern, bt::kRoles> custom {};
        std::array<bool, bt::kRoles> hasCustom {};
        juce::String groupsA, groupsB;
        bt::Meter metA, metB; // only the groups are used from these
    };
    void pushExtra();
    void setPools (std::shared_ptr<bt::PoolSet>);
    std::shared_ptr<bt::Sample> readFile (const juce::File&, juce::String& error) const;
    juce::ValueTree stateTree (bool withPools) const;
    void applyStateTree (const juce::ValueTree&, bool withPools);
    void postMessage (const juce::String&);

    void timerCallback() override;
    struct Snapshot { juce::MemoryBlock packed; bt::PoolPtr pools; };
    Snapshot makeSnapshot() const;
    void applySnapshot (const Snapshot&);
    void captureIfChanged (bool userEdit);
    uint64_t fullHash() const;
    std::vector<Snapshot> history;
    int historyPos = -1;
    uint64_t baselineHash = 0, pendingHash = 0;
    int pendingTicks = 0;
    std::atomic<bool> userTouched { false }, historyResetPending { true };

    // state owned by the message thread (under stateLock)
    Extra extra;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection stateLock; // hosts call get/setStateInformation from any thread
    juce::CriticalSection messageLock;
    juce::String pendingMessage;
    juce::AudioFormatManager formats;

    // handed to the audio thread
    juce::SpinLock extraLock;
    Extra pendingExtra;
    std::atomic<bool> extraDirty { true };

    // pools: the message thread keeps every set that might still be playing; the audio thread gets raw pointers
    bt::PoolPtr pools;
    std::vector<bt::PoolPtr> keep;
    uint64_t nextGeneration = 1;
    juce::SpinLock poolLock;
    const bt::PoolSet* pendingPools = nullptr;
    std::atomic<bool> poolsDirty { false };

    // ui bar snapshot (audio thread writes with a try-lock)
    mutable juce::SpinLock uiLock;
    UiBar uiBar;
    uint32_t uiGen = 0;

    // audio thread
    std::vector<const ParamDef*> defs;
    std::vector<std::atomic<float>*> raw;
    bt::Engine engine;
    bt::Sequencer sequencer;
    Extra audioExtra;
    std::array<bt::SeqEvent, bt::Sequencer::kMaxEvents> events {};
    juce::AudioBuffer<float> roleBuf;
    std::vector<float*> rolePtrs;
    double sr = 48000.0;
    double freeQ = 0.0;
    bool wasFreePlaying = false;
    PlugParams params;
    juce::AbstractFifo uiHitFifo { 32 };
    std::array<int, 32> uiHits {};
    std::atomic<double> tailSec { 2.0 };
    static constexpr int kChunk = 256;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BtProcessor)
};
