#pragma once

#include <JuceHeader.h>
#include "PrismSequencer.h"
#include "PrismEnvelope.h"
#include "SequencerTrigger.h"
#include "PrismEQ.h"
#include "PrismKillBands.h"
#include "PrismDynamicEQ.h"
#include "PrismBandSolo.h"
#include "PrismAutoGain.h"
#include "PrismSpectrum.h"
#include "SharedThemeStore.h"
#include "PrismDisplayLayout.h"
#include <array>
#include <cstdint>
#include <optional>

class PrismAudioProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    PrismAudioProcessor();
    ~PrismAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Internal power is an ordinary automatable parameter, not the VST3
    // host bypass flag. JUCE supplies the separate native bypass parameter.
    // Keep CC capture in both audio callbacks, including host bypass.
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // MIDI learn is independent of preset state. All mapping edits and host
    // notifications run on the message thread; audio only captures CC bytes.
    int getInstanceZoom() const noexcept { return instanceZoom.load(); }
    void setInstanceZoom(int value) noexcept { instanceZoom.store(juce::jlimit(75, 300, value)); }
    void saveDefaultZoom() const;
    // Message-thread-only presentation state, surviving editor recreation.
    prismUi::DisplayLayout restoreEditorDisplayLayout(prismUi::DisplayLayout defaults) noexcept
    {
        return editorDisplayMemory.restore(defaults);
    }
    void rememberEditorDisplayLayout(prismUi::DisplayLayout current) noexcept
    {
        editorDisplayMemory.remember(current);
    }
    // Global live theme, shared by every editor, independent of host/preset state.
    prismTheme::Palette& componentPalette() noexcept { return sharedTheme().palette; }
    juce::File& componentThemeFile() noexcept { return sharedTheme().association; }
    const juce::File& componentThemeSettings() const noexcept { return sharedTheme().settings; }
    void componentThemeChanged() { sharedTheme().changed(); }
    void flushComponentTheme() { sharedTheme().flush(); }
    void serviceComponentTheme(bool forcePoll=false) { sharedTheme().service(forcePoll); }
    std::uint64_t componentThemeRevision() const noexcept { return sharedTheme().revision(); }
    bool isMidiLearnTarget(const juce::String& id) const;
    void nudgeSequencerPattern(bool gates, int displacement, int bank = 0);
    static juce::Array<juce::File> listUserSequences();
    int getSelectedWaveform(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedWaveforms[static_cast<size_t>(bank)]; }
    juce::File getSelectedUserSequence(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedUserSequences[static_cast<size_t>(bank)]; }
    void selectWaveform(int index, bool force = false, int bank = 0);
    bool selectUserSequence(const juce::File&, bool force = false, int bank = 0);
    void armMidiLearn(const juce::String& id);
    void cancelMidiLearn();
    void clearMidiLearn(const juce::String& id);
    int getMidiLearnCC(const juce::String& id) const;
    juce::String getArmedMidiLearn() const
    {
        const juce::ScopedLock lock(midiStateLock);
        return midiArmedId;
    }
    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();
    static juce::File getDataDirectory();
    static juce::File getSettingsDirectory();
    static juce::File getPresetsDirectory();
    static juce::File getSequencesDirectory();
    juce::Result savePresetToFile(const juce::File&);
    juce::Result loadPresetFromFile(const juce::File&);
    juce::File getCurrentPresetFile() const;
    std::optional<float> getSavedParameterValue(
        const juce::String& parameterId) const;
    struct SequencerDisplaySteps { int sequence; int gate; };
    SequencerDisplaySteps getSequencerDisplaySteps(int bank) const noexcept
    {
        const auto snapshot = sequencerDisplaySteps.load(std::memory_order_relaxed);
        return { static_cast<int>((snapshot >> (6 * bank)) & 63u) - 1,
                 static_cast<int>((snapshot >> 18) & 63u) - 1 };
    }
    int assignedSequencerBank(int targetChoice) const noexcept;
    dca::targetOwnership::DropPlan planSequencerTargetDrop(int targetChoice, int bank) const noexcept;
    bool commitSequencerTargetDrop(int targetChoice, int bank, dca::targetOwnership::Location expectedOwner);
    void randomiseSequencerTargets(int bank);
    void removeSequencerTarget(int bank, int slot);
    bool addEnvelopeTarget(int choice);
    void removeEnvelopeTarget(int slot);
    bool isEnvelopeTargetAssigned(int choice) const noexcept;
    juce::Colour envelopeColour() const noexcept { return prismTheme::colour(sharedTheme().palette, prismTheme::envelopeTrace); }
    std::array<std::uint32_t, prismfx::envelope::historySize> envelopeDisplay() const noexcept;
    bool isEnvelopeEffective() const noexcept
    {
        const auto stamp=lastProcessBlockMs.load(std::memory_order_relaxed);
        return !lastCallbackWasBypassed.load(std::memory_order_relaxed) && envEffective.load(std::memory_order_relaxed) && stamp!=0
            && juce::Time::getMillisecondCounter()-stamp<=250u;
    }
    bool isEnvelopeExternalSelected() const noexcept
    {
        const auto stamp = lastProcessBlockMs.load(std::memory_order_relaxed);
        if (stamp == 0 || juce::Time::getMillisecondCounter() - stamp > 250u
            || lastCallbackWasBypassed.load(std::memory_order_relaxed))
            return load(envControls[7]) >= 0.5f;
        return envExternalSelected.load(std::memory_order_relaxed);
    }
    bool isEnvelopeExternalAvailable() const noexcept { return envExternalAvailable.load(std::memory_order_relaxed); }
    juce::Colour sequencerColour(int bank) const noexcept
    { return prismTheme::colour(sharedTheme().palette, prismTheme::sequencerRole(bank)); }
    std::optional<float> getSequencerAnimatedNormalised(
        const juce::String& parameterId) const noexcept;

    std::optional<float> getSequencerAnimatedNormalised(int choice) const noexcept;
    struct TargetHighlights
    {
        prismfx::sequencer::TargetLayout::Owners sequencerOwners {};
        std::array<bool, prismfx::sequencer::targets.size()+1> envelopeOwners {};
    };
    TargetHighlights getTargetHighlights() const noexcept;

    int getEditorLowerPanelState() const noexcept { return editorLowerPanelState.load(std::memory_order_relaxed); }
    void setEditorLowerPanelState(int state) noexcept { editorLowerPanelState.store(juce::jlimit(-1,11,state),std::memory_order_relaxed); }
    static juce::String pointId(int index, const char* field)
    { return "eq" + juce::String(index + 1) + field; }
    static juce::String killId(int slot, const char* field)
    { return "kill" + juce::String(slot + 1) + field; }
    prismSpectrum::Capture& spectrumCapture() noexcept { return spectrum; }
    prismSpectrum::Settings getSpectrumSettings() const noexcept { return prismSpectrum::Settings::unpack(spectrumDisplaySettings.load(std::memory_order_relaxed)); }
    void setSpectrumSettings(prismSpectrum::Settings);
    double getEqSampleRate() const noexcept { return eqDisplayRate.load(std::memory_order_relaxed); }
    bool isEqMono() const noexcept { return eqDisplayMono.load(std::memory_order_relaxed); }
    float getTimingWeight(int index) const noexcept { return timingWeights[static_cast<size_t>(index)].load(std::memory_order_relaxed); }
    float getDynamicOffset(int index) const noexcept { return dynamicOffsets[static_cast<size_t>(index)].load(std::memory_order_relaxed); }
    float getAutoGainDb() const noexcept { return autoGainDb.load(std::memory_order_relaxed); }
    unsigned int getSoloMask() const noexcept { return soloMask.load(std::memory_order_relaxed); }
    bool isSoloPoint(int index) const noexcept { return index >= 0 && index < prismEq::pointCount && (getSoloMask() & (1u << index)) != 0; }
    void setSoloPoint(int index) noexcept { soloMask.store(index >= 0 && index < prismEq::pointCount ? 1u << index : 0u, std::memory_order_relaxed); }
    void toggleSoloPoint(int index) noexcept { if (index >= 0 && index < prismEq::pointCount) soloMask.fetch_xor(1u << index,std::memory_order_relaxed); }
    void clearSoloPoint(int index) noexcept { if (index >= 0 && index < prismEq::pointCount) soloMask.fetch_and(~(1u << index),std::memory_order_relaxed); }
    enum GraphDisplay : unsigned int { keyboard = 1u, spectrumIn = 2u, spectrumOut = 4u,
        individualCurves = 8u, combinedCurve = 16u, frequencyGrid = 32u, gainGrid = 64u,
        pointLabels = 128u, soloRegion = 256u };
    static constexpr unsigned int defaultGraphDisplay = 511u, allGraphDisplay = 511u;
    unsigned int graphDisplay() const noexcept { return graphDisplayMask.load(std::memory_order_relaxed); }
    void setGraphDisplay(unsigned int mask);
    bool isKillToggleMode() const noexcept { return killToggleMode.load(std::memory_order_relaxed); }
    void setKillToggleMode(bool toggle);
    bool isKillHeld(int slot) const noexcept { return (heldKills.load(std::memory_order_relaxed) & (1u << slot)) != 0; }
    void setKillHeld(int slot, bool held) noexcept
    {
        if (held) heldKills.fetch_or(1u << slot, std::memory_order_relaxed);
        else heldKills.fetch_and(~(1u << slot), std::memory_order_relaxed);
    }
    void clearHeldKills() noexcept { heldKills.store(0u, std::memory_order_relaxed); }
    bool isKillInvertHeld() const noexcept { return heldKillInvert.load(std::memory_order_relaxed); }
    void setKillInvertHeld(bool held) noexcept { heldKillInvert.store(held,std::memory_order_relaxed); }
    void clearHeldPerformanceControls() noexcept { clearHeldKills(); setKillInvertHeld(false); }
    bool isNoteSnapEnabled() const noexcept { return noteSnap.load(std::memory_order_relaxed); }
    void setNoteSnapEnabled(bool enabled) noexcept { noteSnap.store(enabled, std::memory_order_relaxed); }

private:
    static prismTheme::SharedThemeStore& sharedTheme();
    std::atomic<int> instanceZoom { 100 };
    prismUi::DisplayLayoutMemory editorDisplayMemory;
    std::atomic<int> editorLowerPanelState { -1 };
    void initialiseInterfaceState();
    void stripInstanceProperties(juce::ValueTree&);
    void dispatchMidiValue(const juce::String&, int);
    std::array<int, prismfx::sequencer::bankCount> selectedWaveforms { 4, 4, 4 };
    std::array<juce::File, prismfx::sequencer::bankCount> selectedUserSequences;
    static constexpr int midiCCCount = 120; // Channel-mode CCs 120–127 are reserved.
    std::array<std::atomic<std::uint64_t>, midiCCCount> midiIncoming {};
    // First captured position for a restored mapping, even if several CCs
    // arrive before the first timer update. Published before midiIncoming.
    static_assert(std::atomic<int>::is_always_lock_free, "MIDI capture must be lock-free");
    std::array<std::atomic<int>, midiCCCount> midiFirstValue {};
    std::array<std::uint64_t, midiCCCount> midiConsumed {};
    // Mapping state is per processor instance, never shared on disk. Host state
    // callbacks can run outside the message thread; capture never takes this lock.
    mutable juce::CriticalSection midiStateLock;
    std::array<juce::String, midiCCCount> midiMapping {};
    // The audio producer acknowledges a restore before publishing fresh CCs.
    // Old pending events must not reach newly restored assignments.
    std::atomic<unsigned int> midiCaptureGeneration { 0 };
    std::atomic<unsigned int> midiCaptureAcknowledged { 0 };
    static_assert(std::atomic<unsigned int>::is_always_lock_free, "MIDI capture must be lock-free");
    std::atomic<std::uint64_t> midiLatest { 0 };
    std::atomic<bool> midiCaptureEnabled { false };
    std::uint64_t midiSerial = 0; // Audio thread only.
    std::uint64_t midiArmAfter = 0;
    std::uint64_t midiLastDrained = 0;
    juce::String midiArmedId;
    void captureMidiCC(const juce::MidiBuffer&) noexcept;
    void timerCallback() override;
    void updateMidiCapture();
    void writeMidiMappingsToState(juce::ValueTree&) const;
    void restoreMidiMappingsFromState(juce::ValueTree&);
    void notifyMidiMappingChanged();
    static constexpr int stateSchemaVersion = 22;
    using LinearSmoother = juce::SmoothedValue<
        float, juce::ValueSmoothingTypes::Linear>;

    struct ParameterPointers
    {
        struct Point { std::atomic<float>* created = nullptr; std::atomic<float>* bypass = nullptr;
            std::atomic<float>* frequency = nullptr; std::atomic<float>* gain = nullptr; std::atomic<float>* q = nullptr; std::atomic<float>* type = nullptr; std::atomic<float>* slope = nullptr; std::atomic<float>* channel = nullptr;
            std::atomic<float>* dynamic = nullptr; std::atomic<float>* threshold = nullptr; std::atomic<float>* range = nullptr; std::atomic<float>* attack = nullptr; std::atomic<float>* release = nullptr; std::atomic<float>* tilt = nullptr; std::atomic<float>* external = nullptr; std::atomic<float>* timing = nullptr; std::atomic<float>* killLow = nullptr; std::atomic<float>* killHigh = nullptr; std::atomic<float>* killSlope = nullptr; };
        std::array<Point, prismEq::pointCount> points {};
        std::array<std::atomic<float>*, prismEq::killCount> killAssignment {}, killEnabled {};
        std::atomic<float>* killInvertEnabled = nullptr;
        std::atomic<float>* killInvertToggle = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* autoGain = nullptr;
        std::atomic<float>* eqAmount = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* sequencerEnabled = nullptr;
        std::atomic<float>* sequencerHostSync = nullptr;
        std::atomic<float>* sequencerRate = nullptr;
        std::atomic<float>* sequencerStart = nullptr;
        std::atomic<float>* sequencerEnd = nullptr;
        std::atomic<float>* sequencerDirection = nullptr;
        std::atomic<float>* sequencerDirectionMode = nullptr;
        std::atomic<float>* sequencerBipolar = nullptr;
        std::atomic<float>* sequencerUnipolarNegative = nullptr;
        std::atomic<float>* sequencerAttack = nullptr;
        std::atomic<float>* sequencerRelease = nullptr;
        std::atomic<float>* sequencerPeak = nullptr;
        std::atomic<float>* sequencerMove = nullptr;
        std::atomic<float>* sequencerGateShortLength = nullptr;
        std::atomic<float>* sequencerGateLongLength = nullptr;
        std::atomic<float>* sequencerGateAttack = nullptr;
        std::atomic<float>* sequencerGateRelease = nullptr;
        std::atomic<float>* sequencerGateMode = nullptr;
        std::array<std::atomic<float>*, prismfx::sequencer::stepCount>
            sequencerSteps {};
        std::array<std::atomic<float>*, prismfx::sequencer::stepCount>
            sequencerGateSteps {};
        std::array<std::atomic<float>*, prismfx::sequencer::targetSlotCount>
            sequencerTargets {};
        std::array<std::atomic<float>*, prismfx::sequencer::targetSlotCount>
            sequencerTargetEnabled {};
        std::array<std::atomic<float>*, prismfx::sequencer::targetSlotCount>
            sequencerTargetDepth {};
        std::array<std::atomic<float>*, prismfx::sequencer::targetSlotCount>
            sequencerTargetPhase {};
    } raw;
    std::array<ParameterPointers, prismfx::sequencer::bankCount - 1> extraBanks {};
    std::atomic<float>* masterSequencerEnabled = nullptr;
    const ParameterPointers& bankPointers(int bank) const noexcept
    { return bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)]; }

    void bindParameterPointers();
    prismfx::sequencer::TargetLayout sequencerTargetLayout() const noexcept;
    static bool validateSequencerTargetState(const juce::ValueTree&);
    void setSequencerTargetValue(const juce::String& id, float value);
    void setSavedParameterState(const juce::ValueTree&);
    static float load(const std::atomic<float>*) noexcept;
    bool isSequencerTargetAssigned(int targetChoice) const noexcept;
    float applySequencerFrames(int targetChoice, float baseValue,
        const std::array<prismfx::sequencer::ModulationFrame, prismfx::sequencer::bankCount>& frames) const noexcept;

    static float sanitiseSample(float sample, float limit) noexcept;

    using BankClock = dca::sequencerTrigger::Clock;
    dca::sequencerTrigger::MidiPhraseTracker midiPhrases;
    dca::sequencerTrigger::EnvelopeEdges envTriggerEdges;
    std::array<BankClock, prismfx::sequencer::bankCount> bankClocks {};
    // Four six-bit fields (three banks and Gate); zero denotes no active step.
    std::atomic<std::uint32_t> lastProcessBlockMs { 0 };
    std::atomic<bool> lastCallbackWasBypassed { false };
    std::atomic<std::uint32_t> sequencerDisplaySteps { 0 };
    std::array<prismfx::sequencer::ModulationFrame, prismfx::sequencer::bankCount> previousFrames {};
    prismfx::sequencer::GateRouteEnvelopes sequencerGateEnvelopes;
    std::array<juce::RangedAudioParameter*, prismfx::sequencer::targets.size()>
        sequencerTargetParameters {};
    std::array<int, prismfx::sequencer::targets.size()> sequencerSelectorChoiceCounts {};
    // Audio-thread state; GUI reads only the atomic graph and status snapshots.
    prismfx::envelope::Detector envDetector;
    std::array<std::atomic<float>*, 8> envControls {};
    std::array<std::atomic<float>*, prismfx::envelope::slotCount> envChoices {}, envDepths {}, envEnabledSlots {};
    std::array<float, prismfx::sequencer::targets.size()+1> envAmounts {};
    std::array<std::atomic<std::uint32_t>, prismfx::envelope::historySize> envHistory {};
    std::atomic<unsigned> envHistoryWrite { 0 };
    std::atomic<bool> envEffective { false }, envExternalAvailable { false }, envExternalSelected { false };
    unsigned envHistoryCounter = 0;
    float envBlockLevel = 0.0f, envDetectedPeak = 0.0f;
    // Audio-thread-only cache; invalidated on processing reset/sample rate change.
    std::array<float, 5> envCoefficientSettings { -1000, -1, -1, -1, -1 };
    float envGain = 1, envAttackCoefficient = 0, envReleaseCoefficient = 0;
    float envHPCoefficient = 0, envLPCoefficient = 0;
    bool envLastExternal = false, envWasActive = false;
    void resetEnvelopeState() noexcept;
    mutable std::array<std::atomic<float>, prismfx::sequencer::targets.size()>
        sequencerAnimatedNormalised {};

    double currentSampleRate = 44100.0;
    std::atomic<double> eqDisplayRate { 44100.0 };
    std::atomic<bool> eqDisplayMono { false };
    prismSpectrum::Capture spectrum;
    std::array<prismEq::DynamicBand, prismEq::pointCount> eqBands {};
    std::array<std::atomic<float>, prismEq::pointCount> dynamicOffsets {}, timingWeights {};
    LinearSmoother mixValue, outputGainValue, bypassValue;
    std::atomic<unsigned int> soloMask {0};
    std::atomic<bool> noteSnap {false};
    std::atomic<unsigned int> graphDisplayMask {defaultGraphDisplay};
    std::atomic<uint32_t> spectrumDisplaySettings {prismSpectrum::Settings{}.pack()};
    std::atomic<bool> killToggleMode {true};
    std::atomic<unsigned int> heldKills {0u};
    std::atomic<bool> heldKillInvert {false};
    std::array<prismEq::killBands::Bank,prismEq::pointCount> rangeKills;
    prismEq::killBands::Mute rangeMute;
    void installInitPreset() const;
    void installKillPresets();
    prismEq::MultiBandSolo bandSolo;
    prismEq::AutoGain autoGain;
    std::atomic<float> autoGainDb {0.0f};
    void resetEq() noexcept { for (auto& band : eqBands) band.reset(); for (auto& bank : rangeKills) bank.reset(); rangeMute.reset(); for (auto& value : dynamicOffsets) value.store(0.0f, std::memory_order_relaxed); for (auto& value : timingWeights) value.store(1.0f, std::memory_order_relaxed); bandSolo.reset(); autoGain.reset(); autoGainDb.store(0.0f, std::memory_order_relaxed); }

    mutable juce::CriticalSection savedParameterStateLock;
    juce::ValueTree savedParameterState;
    juce::ValueTree factoryParameterState; // Immutable after construction.
    juce::Result completeCompatibleState(juce::ValueTree&, bool hostState);
    std::atomic<bool> pendingProcessingReset { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrismAudioProcessor)
};
