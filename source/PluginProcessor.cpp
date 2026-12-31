#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "InterfaceStateLogic.h"
#include "PresetStateCompatibility.h"
#include <cmath>
#include <algorithm>
#include <charconv>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
float onePoleCoefficient(float cutoffHz, double sampleRate) noexcept
{
    const auto safeRate = juce::jmax(1.0, sampleRate);
    const auto safeCutoff = juce::jlimit(
        1.0f, static_cast<float>(safeRate * 0.45), cutoffHz);
    return std::exp(-juce::MathConstants<float>::twoPi * safeCutoff
                    / static_cast<float>(safeRate));
}

namespace ParameterIds
{
constexpr auto mix = "mix";
constexpr auto output = "output";
constexpr auto autoGain = "autoGain";
constexpr auto bypass = "bypass";
}

constexpr float smoothingSeconds = 0.020f;
}

PrismAudioProcessor::PrismAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PrismParameters", createParameterLayout())
{
    bindParameterPointers();
    for (auto& point : envHistory) point.store(0, std::memory_order_relaxed);
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : dynamicOffsets) value.store(0.0f, std::memory_order_relaxed);
    for (auto& value : timingWeights) value.store(1.0f, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised)
        value.store(-1.0f, std::memory_order_relaxed);
    parameters.state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
        parameters.state.setProperty("waveform" + juce::String(bank + 1),
            static_cast<int>(prismfx::sequencer::Waveform::sine), nullptr);
    factoryParameterState = parameters.copyState();
    setSavedParameterState(parameters.copyState());
    getSettingsDirectory().createDirectory();
    (void) sharedTheme();
    initialiseInterfaceState();
    setSavedParameterState(parameters.copyState());
    getPresetsDirectory().createDirectory();
    installInitPreset();
    installKillPresets();
    getSequencesDirectory().createDirectory();
    for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
    for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
    updateMidiCapture();
}

PrismAudioProcessor::~PrismAudioProcessor()
{
    midiCaptureEnabled.store(false, std::memory_order_release);
    stopTimer();
}


prismTheme::SharedThemeStore& PrismAudioProcessor::sharedTheme()
{
    static prismTheme::SharedThemeStore theme([] {
        auto directory = getSettingsDirectory();
        if (directory.createDirectory().failed() || !directory.hasWriteAccess())
            directory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data")
                .getChildFile("Settings");
        directory.createDirectory();
        return directory;
    }());
    return theme;
}

void PrismAudioProcessor::initialiseInterfaceState()
{
    const auto settings = getSettingsDirectory();
    const auto zoomFile = settings.getChildFile("ZoomDefault.txt");
    if (zoomFile.existsAsFile())
    {
        const auto text = zoomFile.loadFileAsString().trim();
        if (text.containsOnly("0123456789") && text.isNotEmpty())
        {
            const int value = text.getIntValue();
            if (value >= 75 && value <= 300) setInstanceZoom(value);
        }
    }

}

void PrismAudioProcessor::saveDefaultZoom() const
{
    getSettingsDirectory().getChildFile("ZoomDefault.txt").replaceWithText(juce::String(getInstanceZoom()));
}

void PrismAudioProcessor::stripInstanceProperties(juce::ValueTree& state)
{
    state.removeProperty("editorLowerPanelState",nullptr);
    // Presets never carry instance-only UI state, even if externally edited.
    state.removeProperty("graphDisplay", nullptr);
    for (const auto* key : {"spectrumBlockSize","spectrumAverageMs","spectrumAntiAlias"})
        state.removeProperty(key,nullptr);
    state.removeProperty("killToggleMode", nullptr);
    state.removeProperty("instanceZoom", nullptr);

}

namespace
{
bool isSequencerNudge(const juce::String& id)
{
    return prismfx::sequencer::baseId(id) == "sequencerStepNudge" || id == "sequencerGateNudge";
}
}

bool PrismAudioProcessor::isMidiLearnTarget(const juce::String& id) const
{
    if (prismfx::sequencer::isTargetAssignmentId(id)) return false;
    return prismfx::sequencer::baseId(id) == "sequencerWaveform" || prismfx::sequencer::baseId(id) == "sequencerUserSequence"
        || isSequencerNudge(id) || parameters.getParameter(id) != nullptr;
}

// Called only on the message thread, by either the editor arrows or MIDI.
void PrismAudioProcessor::nudgeSequencerPattern(bool gates, int displacement, int bank)
{
    constexpr int count = prismfx::sequencer::stepCount;
    if (displacement % count == 0) return;
    std::array<juce::RangedAudioParameter*, count> cells {};
    std::array<float, count> values {};
    for (int i = 0; i < count; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        cells[index] = parameters.getParameter(gates
            ? prismfx::sequencer::gateStepParameterId(i)
            : prismfx::sequencer::stepParameterId(i, bank));
        if (cells[index] == nullptr) return;
        values[index] = cells[index]->convertFrom0to1(cells[index]->getValue());
    }
    for (int i = 0; i < count; ++i)
    {
        auto* p = cells[static_cast<std::size_t>(i)];
        const auto source = static_cast<std::size_t>(
            dca::interfaceState::nudgeSourceIndex(i, displacement, count));
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(values[source]));
        p->endChangeGesture();
    }
}

juce::Array<juce::File> PrismAudioProcessor::listUserSequences()
{
    juce::Array<juce::File> files;
    getSequencesDirectory().findChildFiles(files, juce::File::findFiles, false, "*.prismseq");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
    { return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension(), true) < 0; });
    return files;
}

void PrismAudioProcessor::selectWaveform(int index, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!juce::isPositiveAndBelow(index, 14) || (!force && selectedWaveforms[static_cast<size_t>(bank)] == index)) return;
    const bool bipolar = parameters.getRawParameterValue(prismfx::sequencer::bankId("sequencerBipolar", bank))->load() >= 0.5f;
    const auto values = prismfx::sequencer::makeWaveform(static_cast<prismfx::sequencer::Waveform>(index), bipolar);
    for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
        if (auto* p = parameters.getParameter(prismfx::sequencer::stepParameterId(step, bank)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(values[static_cast<size_t>(step)]));
            p->endChangeGesture();
        }
    selectedWaveforms[static_cast<size_t>(bank)] = index;
    selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    parameters.state.setProperty("waveform" + juce::String(bank + 1), index, nullptr);
}

bool PrismAudioProcessor::selectUserSequence(const juce::File& file, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!force && file == selectedUserSequences[static_cast<size_t>(bank)]) return true;
    if (!file.existsAsFile() || file.getParentDirectory() != getSequencesDirectory()) return false;
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("PrismSequence")) return false;
    const auto set = [this](const juce::String& id, double value)
    {
        if (auto* p = parameters.getParameter(id); p != nullptr && std::isfinite(value))
        {
            const auto& range = p->getNormalisableRange();
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(range.start, range.end, static_cast<float>(value))));
            p->endChangeGesture();
        }
    };
    if (xml->hasAttribute("gateShort")) set("sequencerGateShortLength", xml->getDoubleAttribute("gateShort", 0.5));
    if (xml->hasAttribute("gateLong")) set("sequencerGateLongLength", xml->getDoubleAttribute("gateLong", 0.9));
    if (xml->hasAttribute("gateAttack")) set("sequencerGateAttack", xml->getDoubleAttribute("gateAttack", 2.0));
    if (xml->hasAttribute("gateRelease")) set("sequencerGateRelease", xml->getDoubleAttribute("gateRelease", 2.0));
    for (auto* stepElement : xml->getChildWithTagNameIterator("Step"))
    {
        const int step = stepElement->getIntAttribute("index", -1);
        if (!juce::isPositiveAndBelow(step, prismfx::sequencer::stepCount)) continue;
        set(prismfx::sequencer::stepParameterId(step, bank), stepElement->getDoubleAttribute("value", 1.0));
        if (stepElement->hasAttribute("gate")) set(prismfx::sequencer::gateStepParameterId(step), stepElement->getDoubleAttribute("gate", static_cast<int>(prismfx::sequencer::GateStepMode::rest)));
    }
    selectedUserSequences[static_cast<size_t>(bank)] = file;
    selectedWaveforms[static_cast<size_t>(bank)] = -1;
    parameters.state.setProperty("waveform" + juce::String(bank + 1), -1, nullptr);
    return true;
}

void PrismAudioProcessor::dispatchMidiValue(const juce::String& id, int value)
{
    if (prismfx::sequencer::isTargetAssignmentId(id)) return;
    const int bank = prismfx::sequencer::bankForId(id);
    const auto base = prismfx::sequencer::baseId(id);
    if (base == "sequencerWaveform") { selectWaveform(dca::interfaceState::ccIndex(value, 14), false, bank); return; }
    if (base == "sequencerUserSequence")
    {
        const auto files = listUserSequences();
        if (!files.isEmpty()) selectUserSequence(files[dca::interfaceState::ccIndex(value, files.size())], false, bank);
        else selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
        return;
    }
    if (auto* p = parameters.getParameter(id))
    {
        const std::array<int,5> directions {0,1,2,4,5};
        const auto snapped = base=="sequencerDirection"
            ? p->convertTo0to1(static_cast<float>(directions[static_cast<size_t>(dca::interfaceState::ccIndex(value,5))]))
            : p->convertTo0to1(p->convertFrom0to1(static_cast<float>(value) / 127.0f));
        if (p->getValue() != snapped) p->setValueNotifyingHost(snapped);
    }
}

void PrismAudioProcessor::writeMidiMappingsToState(juce::ValueTree& state) const
{
    const juce::ScopedLock lock(midiStateLock);
    // Only the DAW state copy receives this child; it never enters APVTS.
    juce::ValueTree mappings { "MidiLearnMappings" };
    for (int cc = 0; cc < midiCCCount; ++cc)
    {
        const auto& id = midiMapping[static_cast<std::size_t>(cc)];
        if (id.isEmpty()) continue;
        juce::ValueTree entry { "Mapping" };
        entry.setProperty("cc", cc, nullptr);
        entry.setProperty("target", id, nullptr);
        mappings.appendChild(entry, nullptr);
    }
    state.appendChild(mappings, nullptr);
}

void PrismAudioProcessor::restoreMidiMappingsFromState(juce::ValueTree& state)
{
    const juce::ScopedLock lock(midiStateLock);
    const auto mappings = state.getChildWithName("MidiLearnMappings");
    // Replace, never merge. A project saved before this feature has no map.
    midiMapping.fill(juce::String());
    if (mappings.isValid())
    {
        for (int i = 0; i < mappings.getNumChildren(); ++i)
        {
            const auto entry = mappings.getChild(i);
            if (!entry.hasType("Mapping")) continue;
            const auto id = entry.getProperty("target").toString();
            const auto ccText = entry.getProperty("cc").toString();
            if (id.isEmpty() || !isMidiLearnTarget(id) || ccText.isEmpty()
                || ccText.length() > 3 || !ccText.containsOnly("0123456789")) continue;
            const int cc = ccText.getIntValue();
            if (cc < 0 || cc >= midiCCCount) continue;
            for (auto& mapped : midiMapping) if (mapped == id) mapped.clear();
            midiMapping[static_cast<std::size_t>(cc)] = id;
        }
    }
    // Strip all instance-only children before replacing the parameter tree.
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiLearnMappings"))
            state.removeChild(i, nullptr);
    midiArmedId.clear();
    midiArmAfter = 0;
    midiLastDrained = 0;
    midiConsumed.fill(0);
    midiCaptureGeneration.fetch_add(1, std::memory_order_release);
    updateMidiCapture();
}

void PrismAudioProcessor::notifyMidiMappingChanged()
{
    // Mapping edits are non-parameter project changes, even when the learned
    // control value itself does not change. Let the host mark its state dirty.
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

int PrismAudioProcessor::getMidiLearnCC(const juce::String& id) const
{
    const juce::ScopedLock lock(midiStateLock);
    if (id.isEmpty()) return -1;
    for (int cc = 0; cc < midiCCCount; ++cc)
        if (midiMapping[static_cast<std::size_t>(cc)] == id) return cc;
    return -1;
}

void PrismAudioProcessor::updateMidiCapture()
{
    const bool needed = midiArmedId.isNotEmpty() || std::any_of(midiMapping.begin(), midiMapping.end(),
        [](const juce::String& id) { return id.isNotEmpty(); });
    midiCaptureEnabled.store(needed, std::memory_order_release);
    if (needed) { if (!isTimerRunning()) startTimerHz(60); }
    else stopTimer();
}

void PrismAudioProcessor::armMidiLearn(const juce::String& id)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!isMidiLearnTarget(id)) return;
    midiArmAfter = midiLatest.load(std::memory_order_acquire) >> 14;
    midiArmedId = id;
    updateMidiCapture();
}

void PrismAudioProcessor::cancelMidiLearn()
{
    const juce::ScopedLock lock(midiStateLock);
    midiArmedId.clear();
    updateMidiCapture();
}

void PrismAudioProcessor::clearMidiLearn(const juce::String& id)
{
    bool changed = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiArmedId == id) midiArmedId.clear();
        const int cc = getMidiLearnCC(id);
        if (cc >= 0)
        {
            midiMapping[static_cast<std::size_t>(cc)].clear();
            changed = true;
        }
        updateMidiCapture();
    }
    if (changed) notifyMidiMappingChanged();
}

void PrismAudioProcessor::captureMidiCC(const juce::MidiBuffer& midi) noexcept
{
    if (!midiCaptureEnabled.load(std::memory_order_acquire)) return;
    const auto generation = midiCaptureGeneration.load(std::memory_order_acquire);
    if (midiCaptureAcknowledged.load(std::memory_order_relaxed) != generation)
    {
        // Only the producer resets its own mailboxes. Preserve the monotonic
        // serial so arming during a state restore also remains well defined.
        for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
        for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
        midiLatest.store(0, std::memory_order_relaxed);
        midiCaptureAcknowledged.store(generation, std::memory_order_release);
    }
    for (const auto event : midi)
    {
        if (event.numBytes != 3 || (event.data[0] & 0xf0) != 0xb0) continue;
        const int cc = event.data[1] & 0x7f;
        if (cc >= midiCCCount) continue;
        const int value = event.data[2] & 0x7f;
        const auto index = static_cast<std::size_t>(cc);
        if (midiIncoming[index].load(std::memory_order_relaxed) == 0)
            midiFirstValue[index].store(value, std::memory_order_relaxed);
        const auto packed = (++midiSerial << 14) | (static_cast<std::uint64_t>(cc) << 7)
            | static_cast<std::uint64_t>(value);
        midiIncoming[static_cast<std::size_t>(cc)].store(packed, std::memory_order_release);
        midiLatest.store(packed, std::memory_order_release);
    }
}

void PrismAudioProcessor::timerCallback()
{
    bool mappingChanged = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiCaptureAcknowledged.load(std::memory_order_acquire)
            != midiCaptureGeneration.load(std::memory_order_acquire)) return;
        const auto latest = midiLatest.load(std::memory_order_acquire);
        if (latest == midiLastDrained) return;
        midiLastDrained = latest;
        if (midiArmedId.isNotEmpty() && (latest >> 14) > midiArmAfter)
        {
            const auto cc = static_cast<std::size_t>((latest >> 7) & 0x7f);
            if (cc < midiMapping.size())
            {
                for (std::size_t i = 0; i < midiMapping.size(); ++i)
                {
                    if (midiMapping[i] != midiArmedId) continue;
                    midiMapping[i].clear();
                }
                mappingChanged = true;
                midiMapping[cc] = midiArmedId;
                midiArmedId.clear();
                // The learning gesture sets the starting position without moving
                // the pattern. Subsequent messages use their exact signed change.
                if (isSequencerNudge(midiMapping[cc]))
                    midiConsumed[cc] = latest;
                else
                    // Preserve the existing behaviour for absolute controls.
                    dispatchMidiValue(midiMapping[cc], static_cast<int>(latest & 0x7f));
            }
        }
        for (std::size_t cc = 0; cc < midiIncoming.size(); ++cc)
        {
            const auto event = midiIncoming[cc].load(std::memory_order_acquire);
            const auto previous = midiConsumed[cc];
            if (event == previous) continue;
            midiConsumed[cc] = event;
            if (isSequencerNudge(midiMapping[cc]))
            {
                // Absolute differences telescope: intermediate positions can be
                // coalesced without losing any net circular displacement.
                const int before = previous == 0
                    ? midiFirstValue[cc].load(std::memory_order_relaxed)
                    : static_cast<int>(previous & 0x7f);
                const int shift = dca::interfaceState::absoluteNudgeDelta(
                    before, static_cast<int>(event & 0x7f));
                if (shift != 0)
                    nudgeSequencerPattern(midiMapping[cc] == "sequencerGateNudge", shift, prismfx::sequencer::bankForId(midiMapping[cc]));
                continue;
            }
            if (midiMapping[cc].isEmpty()) continue;
            dispatchMidiValue(midiMapping[cc], static_cast<int>(event & 0x7f));
        }
    }
    if (mappingChanged) notifyMidiMappingChanged();
}
juce::File PrismAudioProcessor::getDataDirectory()
{
#if JUCE_WINDOWS
    std::array<wchar_t, 32768> modulePath {};
    const auto moduleHandle = static_cast<HMODULE>(
        juce::Process::getCurrentModuleInstanceHandle());
    if (moduleHandle != nullptr)
    {
        const auto pathLength = ::GetModuleFileNameW(
            moduleHandle, modulePath.data(),
            static_cast<DWORD>(modulePath.size()));
        if (pathLength > 0 && pathLength < modulePath.size() - 1)
        {
            const juce::File moduleFile(juce::String(modulePath.data()));
            auto folder = moduleFile.getParentDirectory();
            for (int depth = 0; depth < 6; ++depth)
            {
                if (folder.hasFileExtension(".vst3"))
                    return folder.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
                const auto parent = folder.getParentDirectory();
                if (parent == folder)
                    break;
                folder = parent;
            }
            return moduleFile.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
        }
    }
#endif
    return juce::File::getSpecialLocation(juce::File::currentApplicationFile)
        .getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
}

juce::File PrismAudioProcessor::getSettingsDirectory()
{
    return getDataDirectory().getChildFile("Settings");
}

juce::File PrismAudioProcessor::getPresetsDirectory()
{
    return getDataDirectory().getChildFile("Presets");
}

juce::File PrismAudioProcessor::getSequencesDirectory()
{
    return getDataDirectory().getChildFile("Sequences");
}

// Construct INIT from the immutable factory snapshot, not the current patch.
void PrismAudioProcessor::installInitPreset() const
{
    static juce::CriticalSection creationLock;
    const juce::ScopedLock lock(creationLock);
    const auto folder = getPresetsDirectory().getChildFile("Default");
    if (folder.createDirectory().failed()) return;
    const auto target = folder.getChildFile("INIT.prismpreset");
    if (target.exists()) return;
    auto state = factoryParameterState.createCopy();
    if (!validateSequencerTargetState(state)) return;
    if (auto xml = state.createXml())
    {
        const juce::TemporaryFile temp(target);
        if (temp.getFile().replaceWithText(xml->toString()) && !target.exists())
        {
#if JUCE_WINDOWS
            // Do not replace an INIT created concurrently by a different host.
            ::MoveFileW(temp.getFile().getFullPathName().toWideCharPointer(),
                        target.getFullPathName().toWideCharPointer());
#else
            temp.overwriteTargetFileWithTemporary();
#endif
        }
    }
}

void PrismAudioProcessor::installKillPresets()
{
    // Start from the complete current APVTS defaults, not a hand-written partial state.
    const auto folder=getPresetsDirectory().getChildFile("Kill EQ");
    if (folder.createDirectory().failed()) return;
    for (int count=prismEq::killBands::minBands;count<=prismEq::killBands::maxBands;++count)
    {
        const auto file=folder.getChildFile(juce::String(count)+"-Band Kill.prismpreset");
        if (file.exists()) continue; // never replace a user's edited preset
        auto state=factoryParameterState.createCopy();
        state.setProperty("schemaVersion",stateSchemaVersion,nullptr);
        state.removeProperty("currentPresetPath",nullptr);
        stripInstanceProperties(state);
        const auto set=[&](const juce::String& id,float value)
        {
            auto child=state.getChildWithProperty("id",id);
            if (!child.isValid()) return false;
            child.setProperty("value",value,nullptr);
            return true;
        };
        bool valid=set("sequencerGateMode",3) && set("sequencerMasterEnabled",0);
        for (int slot=0;slot<prismEq::killCount;++slot)
        {
            valid=set(killId(slot,"Assignment"),static_cast<float>(slot<count?slot+1:0)) && valid;
            valid=set(killId(slot,"Enabled"),0) && valid;
        }
        for (int i=0;i<count;++i)
        {
            const float low=i==0?prismEq::minHz:static_cast<float>(prismEq::killBands::crossover(count,i-1));
            const float high=i==count-1?prismEq::maxHz:static_cast<float>(prismEq::killBands::crossover(count,i));
            valid=set(pointId(i,"Created"),1) && set(pointId(i,"Type"),static_cast<int>(prismEq::FilterType::kill))
                && set(pointId(i,"Frequency"),prismEq::killBands::centre(low,high)) && set(pointId(i,"KillLow"),low)
                && set(pointId(i,"KillHigh"),high) && set(pointId(i,"KillSlope"),2) && valid;
        }
        if (!valid || !validateSequencerTargetState(state)) continue;
        if (const auto xml=state.createXml())
        {
            juce::TemporaryFile temp(file);
            if (temp.getFile().replaceWithText(xml->toString()) && !file.exists())
                temp.overwriteTargetFileWithTemporary();
        }
    }
}

juce::Result PrismAudioProcessor::savePresetToFile(
    const juce::File& presetFile)
{
    if (presetFile == juce::File())
        return juce::Result::fail("No preset file was selected.");

    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be saved inside the Prism Presets folder.");
    if (! parent.isDirectory() && parent.createDirectory().failed())
        return juce::Result::fail("The preset folder could not be created.");

    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    if (!validateSequencerTargetState(state))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.removeProperty("currentPresetPath", nullptr);
    stripInstanceProperties(state);
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiLearnMappings"))
            state.removeChild(i, nullptr);
    const auto xml = state.createXml();
    if (xml == nullptr)
        return juce::Result::fail("The plugin state could not be encoded.");

    const juce::TemporaryFile temporaryFile(presetFile);
    if (! temporaryFile.getFile().replaceWithText(xml->toString())
        || ! temporaryFile.overwriteTargetFileWithTemporary())
        return juce::Result::fail("The preset could not be written safely.");

    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    setSavedParameterState(state);
    return juce::Result::ok();
}

juce::Result PrismAudioProcessor::completeCompatibleState(juce::ValueTree& state, bool hostState)
{
    using namespace prismfx::sequencer;
    // Preserve Prism host-instance-only graph/performance properties.
    // The common completion engine intentionally only carries shared properties.
    const auto graph = state.getProperty("graphDisplay");
    const auto killMode = state.getProperty("killToggleMode");
    const bool hadGraph = state.hasProperty("graphDisplay");
    const bool hadKillMode = state.hasProperty("killToggleMode");
    const auto spectrumState=state.createCopy();
    // Before schema 20, conventional slope was an ordinal (6,12,24,36,48 dB/oct).
    // Migrate recognised old choices without treating a current dB value as an index.
    double schemaNumber=0.0;
    const bool legacySlope=!state.hasProperty("schemaVersion")
        || state.getProperty("schemaVersion").toString().trim().isEmpty()
        || (dca::presetState::number(state.getProperty("schemaVersion"),schemaNumber) && schemaNumber<20.0);
    if (legacySlope)
        for (int i=0;i<state.getNumChildren();++i)
        {
            auto field=state.getChild(i);
            if (!field.hasType("PARAM")) continue;
            for (int point=0;point<prismEq::pointCount;++point)
                if (field.getProperty("id").toString()==pointId(point,"Slope"))
                {
                    double choice=0.0;
                    if (dca::presetState::number(field.getProperty("value"),choice) && choice>=0.0 && choice<=4.0 && std::floor(choice)==choice)
                    {
                        constexpr std::array<int,5> slopes{{6,12,24,36,48}};
                        field.setProperty("value",slopes[static_cast<size_t>(choice)],nullptr);
                    }
                    break;
                }
        }
    const auto result = dca::presetState::complete(state, factoryParameterState, parameters,
        stateSchemaVersion, bankCount, targetSlotCount, static_cast<int>(Waveform::sine),
        [](int schema)
        {
            if (schema == stateSchemaVersion) return static_cast<int>(targets.size());
            // v1.23.11: exact prefix of the current catalogue, before Gate ATT/REL.
            if (schema == 21) return 145;
            if (schema == 20) return 143;
            if (schema == 19) return 127; // Verified exact prefix before continuous slope targets.
            return -1; // Unverified catalogues restore stable parameter IDs only.
        },
        isTargetAssignmentId, targetParameterId, juce::Identifier("instanceZoom"), hostState);
    if (result.failed()) return result;
    // Legacy choice 3 stays reserved for old host automation. In saved states
    // migrate it to Forward + Played so the visible Direction list has no Played.
    for (int bank=0; bank<bankCount; ++bank)
    {
        juce::ValueTree dir, mode;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            auto child=state.getChild(i);
            const auto id=child.getProperty("id").toString();
            if(id==bankId("sequencerDirection",bank)) dir=child;
            if(id==bankId("sequencerDirectionMode",bank)) mode=child;
        }
        if(dir.isValid() && mode.isValid() && static_cast<int>(dir.getProperty("value"))==3)
        {
            dir.setProperty("value",0,nullptr);
            if(static_cast<int>(mode.getProperty("value"))==0) mode.setProperty("value",3,nullptr);
        }
    }
    if (result.wasOk() && hostState)
    {
        if (spectrumState.hasProperty("editorLowerPanelState")) state.setProperty("editorLowerPanelState",spectrumState.getProperty("editorLowerPanelState"),nullptr);
        if (hadGraph) state.setProperty("graphDisplay", graph, nullptr);
        if (hadKillMode) state.setProperty("killToggleMode", killMode, nullptr);
        for (const auto* key : {"spectrumBlockSize","spectrumAverageMs","spectrumAntiAlias"})
            if (spectrumState.hasProperty(key)) state.setProperty(key,spectrumState.getProperty(key),nullptr);
    }
    return result;
}

juce::Result PrismAudioProcessor::loadPresetFromFile(
    const juce::File& presetFile)
{
    if (! presetFile.existsAsFile())
        return juce::Result::fail("The preset file no longer exists.");
    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be loaded from the Prism Presets folder.");

    const auto xml = juce::XmlDocument::parse(presetFile);
    if (xml == nullptr || ! xml->hasTagName("PrismParameters"))
        return juce::Result::fail("This is not a Prism preset.");
    auto restored = juce::ValueTree::fromXml(*xml);
    if (const auto completed = completeCompatibleState(restored, false); completed.failed())
        return completed;

    if (!validateSequencerTargetState(restored))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");

    restored.removeProperty("currentPresetPath", nullptr);
    for (int i = restored.getNumChildren(); --i >= 0;)
        if (restored.getChild(i).hasType("MidiLearnMappings"))
            restored.removeChild(i, nullptr);
    stripInstanceProperties(restored);
    const juce::ScopedLock lock(midiStateLock);
    setSavedParameterState(restored);
    parameters.replaceState(restored);
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(restored.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    setSoloPoint(-1);
    clearHeldPerformanceControls();
    pendingProcessingReset.store(true, std::memory_order_release);
    return juce::Result::ok();
}

juce::File PrismAudioProcessor::getCurrentPresetFile() const
{
    const auto path = parameters.state.getProperty(
        "currentPresetPath", juce::String()).toString();
    return path.isEmpty() ? juce::File() : juce::File(path);
}

void PrismAudioProcessor::setSavedParameterState(const juce::ValueTree& state)
{
    const juce::ScopedLock lock(savedParameterStateLock);
    savedParameterState = state.createCopy();
    savedParameterState.removeProperty("currentPresetPath", nullptr);
}

std::optional<float> PrismAudioProcessor::getSavedParameterValue(
    const juce::String& parameterId) const
{
    const juce::ScopedLock lock(savedParameterStateLock);
    for (int index = 0; index < savedParameterState.getNumChildren(); ++index)
    {
        const auto child = savedParameterState.getChild(index);
        if (child.getProperty("id").toString() != parameterId)
            continue;
        const float value = child.getProperty("value").toString()
            .getFloatValue();
        return std::isfinite(value) ? std::optional<float>(value)
                                    : std::nullopt;
    }
    return std::nullopt;
}

juce::AudioProcessorValueTreeState::ParameterLayout
PrismAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using API = juce::AudioParameterInt;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    const auto targetDepthAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 100.0f)) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    const auto targetPhaseAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0");
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() / 360.0f;
        });
    const auto sequencerDepthOffsetAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            const auto percent = value * 100.0f;
            return std::abs(percent) < 0.05f
                ? juce::String("0%")
                : juce::String(percent, 1) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    auto outputRange = juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f);
    outputRange.setSkewForCentre(0.0f);

    const auto logRange = [](float low, float high)
    {
        return juce::NormalisableRange<float>(low, high,
            [](float a, float b, float n) { return a * std::pow(b/a, n); },
            [](float a, float b, float x) { return std::log(x/a) / std::log(b/a); });
    };
    for (int i = 0; i < prismEq::pointCount; ++i)
    {
        const auto prefix = "Point " + juce::String(i+1) + " ";
        layout.push_back(std::make_unique<APB>(juce::ParameterID(pointId(i,"Created"),1), prefix+"Created", false));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(pointId(i,"Bypass"),1), prefix+"Bypass", false));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Frequency"),1), prefix+"Frequency",
            logRange(prismEq::minHz, prismEq::maxHz), 1000.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Gain"),1), prefix+"Gain",
            juce::NormalisableRange<float>(prismEq::minGain, prismEq::maxGain, 0.01f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Q"),1), prefix+"Q",
            logRange(prismEq::minQ, prismEq::maxQ), 0.70710678f));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"KillLow"),1), prefix+"Kill Low",logRange(prismEq::minHz,prismEq::maxHz),200.0f,juce::AudioParameterFloatAttributes().withLabel("Hz")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"KillHigh"),1), prefix+"Kill High",logRange(prismEq::minHz,prismEq::maxHz),2000.0f,juce::AudioParameterFloatAttributes().withLabel("Hz")));
        juce::StringArray killSlopes;
        for (const auto* name:prismEq::killBands::slopeNames) killSlopes.add(name);
        layout.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(pointId(i,"KillSlope"),1),prefix+"Kill Slope",killSlopes,1));
        juce::StringArray types, channels;
        for (const auto* name : prismEq::channelNames) channels.add(name);
        for (const auto* name : prismEq::filterNames) types.add(name);
        layout.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(pointId(i,"Type"),1), prefix+"Type", types, 0));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Slope"),1), prefix+"Slope", juce::NormalisableRange<float>(prismEq::minSlope,prismEq::maxSlope,0.1f), prismEq::defaultSlope, juce::AudioParameterFloatAttributes().withLabel("dB/oct")));
        layout.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(pointId(i,"Channel"),1), prefix+"Channel", channels, 0));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(pointId(i,"Dynamic"),1), prefix+"Dynamic EQ", false));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(pointId(i,"External"),1), prefix+"External Sidechain", false));
        juce::StringArray timingChoices;
        for (const auto* name : prismEq::timingNames) timingChoices.add(name);
        layout.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(pointId(i,"Timing"),1), prefix+"Signal Part", timingChoices, 0));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Threshold"),1), prefix+"Threshold", juce::NormalisableRange<float>(-80.0f,0.0f,0.1f), -24.0f, juce::AudioParameterFloatAttributes().withLabel("dBFS")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Range"),1), prefix+"Dynamic Range", juce::NormalisableRange<float>(-24.0f,24.0f,0.1f), -6.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Attack"),1), prefix+"Dynamic Attack", logRange(0.1f,200.0f), 10.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Release"),1), prefix+"Dynamic Release", logRange(5.0f,2000.0f), 150.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(pointId(i,"Tilt"),1), prefix+"Tilt", juce::NormalisableRange<float>(-100.0f,100.0f,0.1f), 100.0f, juce::AudioParameterFloatAttributes().withLabel("%")));
    }
    juce::StringArray killPoints { "None" };
    for (int i = 0; i < prismEq::pointCount; ++i) killPoints.add("Point " + juce::String(i+1));
    for (int slot = 0; slot < prismEq::killCount; ++slot)
    {
        const auto name = "Kill " + juce::String(slot+1);
        layout.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(killId(slot,"Assignment"),1), name+" Point", killPoints, 0));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(killId(slot,"Enabled"),1), name, false));
    }
    layout.push_back(std::make_unique<APB>(juce::ParameterID("killInvertEnabled",1), "Kill Invert", false));
    layout.push_back(std::make_unique<APB>(juce::ParameterID("killInvertToggle",1), "Kill Invert Toggle Mode", false));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::mix, 1), "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float value, int)
            { return juce::String(2.0f * value - 100.0f, 1); })
            .withValueFromStringFunction([](const juce::String& text)
            { return juce::jlimit(0.0f, 100.0f, 50.0f + 0.5f * text.getFloatValue()); })));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::output, 1), "Output", outputRange,
        0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("eqAmount",1), "EQ Amount", juce::NormalisableRange<float>(-100.0f,100.0f,0.1f),100.0f,juce::AudioParameterFloatAttributes().withLabel("%")));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID(ParameterIds::autoGain, 1), "Automatic Gain Compensation", false));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID(ParameterIds::bypass, 1), "Internal Bypass", false));

    layout.push_back(std::make_unique<APB>(juce::ParameterID("sequencerMasterEnabled", 1), "Sequencer Master Enabled", true));
    const auto defaultSteps = prismfx::sequencer::makeWaveform(prismfx::sequencer::Waveform::sine, false);
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
    {
        const auto bankName = "SEQ " + juce::String(bank + 1);
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerEnabled", bank), 1), bankName + " Enabled", bank == 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerHostSync", bank), 1), bankName + " Host Sync", true));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerRate", bank), 1), bankName + " Rate",
            juce::StringArray { "1/128", "1/64T", "1/64", "1/32T", "1/32",
                "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T",
                "1/2", "1/1" }, 6));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerStart", bank), 1), bankName + " Start", 1,
            prismfx::sequencer::stepCount - 1, 1));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerEnd", bank), 1), bankName + " End", 2,
            prismfx::sequencer::stepCount, prismfx::sequencer::stepCount));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerRangeLink", bank), 1),
            bankName + " Range Link", false));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerDirection", bank), 1), bankName + " Direction",
            juce::StringArray { "Forward", "Bounce", "Reverse", "Played (Legacy)", "Random", "Once" },
            0));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerDirectionMode", bank), 1), bankName + " Direction Mode",
            juce::StringArray { "Normal", "Env Played", "Env Step", "Played", "Step" }, 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerBipolar", bank), 1), bankName + " Bipolar", false));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerUnipolarNegative", bank), 1),
            bankName + " Unipolar Negative", false));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerAttack", bank), 1), bankName + " Attack",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerRelease", bank), 1), bankName + " Release",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerPeak", bank), 1), bankName + " Depth",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
            sequencerDepthOffsetAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(prismfx::sequencer::bankId("sequencerMove", bank), 1), bankName + " Offset",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
            sequencerDepthOffsetAttributes));
        for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(prismfx::sequencer::stepParameterId(step, bank), 1),
                bankName + " Step " + juce::String(step + 1),
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.0001f), defaultSteps[static_cast<size_t>(step)]));

        juce::StringArray targetNames { "None" };
        for (const auto& target : prismfx::sequencer::targets)
            targetNames.add(target.displayName);
        for (int slot = 0; slot < prismfx::sequencer::targetSlotCount; ++slot)
        {
            layout.push_back(std::make_unique<APC>(
                juce::ParameterID(prismfx::sequencer::targetParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1), targetNames, 0,
                juce::AudioParameterChoiceAttributes().withAutomatable(false)));
            layout.push_back(std::make_unique<APB>(
                juce::ParameterID(
                    prismfx::sequencer::targetEnabledParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Enabled", true));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(
                    prismfx::sequencer::targetDepthParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Depth",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
                targetDepthAttributes));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(prismfx::sequencer::targetPhaseParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Phase",
                juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f / 360.0f), 0.0f,
                targetPhaseAttributes));
        }

    }

    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateShortLength", 1),
        "Sequencer Gate Short Length",
        juce::NormalisableRange<float>(0.10f, 0.60f, 0.01f), 0.50f,
        targetDepthAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateLongLength", 1),
        "Sequencer Gate Long Length",
        juce::NormalisableRange<float>(0.65f, 0.95f, 0.01f), 0.90f,
        targetDepthAttributes));
    for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(prismfx::sequencer::gateStepParameterId(step), 1),
            "Sequencer Gate Step " + juce::String(step + 1),
            juce::StringArray { "Off", "Short", "Long", "Rest" },
            static_cast<int>(prismfx::sequencer::GateStepMode::rest)));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("sequencerGateMode", 1), "Sequencer Gate Mode",
        juce::StringArray { "Input", "Effect", "Output", "Off" }, 0));

    const auto gateTimeAttributes = juce::AudioParameterFloatAttributes()
        .withLabel("ms")
        .withStringFromValueFunction([](float value, int) { return juce::String(value, 1) + " ms"; })
        .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
    for (const auto* id : { "sequencerGateAttack", "sequencerGateRelease" })
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1),
            juce::String(id) == "sequencerGateAttack" ? "Gate Attack" : "Gate Release",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 2.0f, gateTimeAttributes));

    // Envelope follower is independent of the three sequencer banks and Gate.
    const auto envFloat = [&](const char* id, const char* name, float lo, float hi, float interval, float def,
                              const char* unit, int decimals, bool skew)
    {
        auto range = juce::NormalisableRange<float>(lo, hi, interval);
        if (skew) range.setSkewForCentre(std::sqrt(lo * hi));
        const juce::String suffix(unit);
        auto attrs = juce::AudioParameterFloatAttributes().withLabel(suffix)
            .withStringFromValueFunction([suffix, decimals](float v, int) { return juce::String(v, v==0.0f?0:decimals) + suffix; })
            .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1), name, range, def, attrs));
    };
    envFloat("envSensitivity", "Envelope Sensitivity", -24, 24, 0.1f, 0, " dB", 1, false);
    envFloat("envAttack", "Envelope Attack", 1, 500, 0.1f, 10, " ms", 1, true);
    envFloat("envRelease", "Envelope Release", 1, 2000, 0.1f, 80, " ms", 1, true);
    envFloat("envHP", "Envelope Detection HP", 20, 20000, 1, 20, " Hz", 0, true);
    envFloat("envLP", "Envelope Detection LP", 20, 20000, 1, 20000, " Hz", 0, true);
    envFloat("envDepth", "Envelope Depth", -100, 100, 0.1f, 100, "%", 1, false);
    layout.push_back(std::make_unique<APB>(juce::ParameterID("envEnabled", 1), "Envelope On", false));
    layout.push_back(std::make_unique<APB>(juce::ParameterID("envExternal", 1), "Envelope External", false));
    juce::StringArray envTargetNames { "None" };
    for (int choice = 1; choice <= static_cast<int>(prismfx::sequencer::targets.size()); ++choice)
        envTargetNames.add(prismfx::sequencer::targetName(choice));
    for (int slot = 0; slot < prismfx::envelope::slotCount; ++slot)
    {
        using namespace prismfx::sequencer;
        layout.push_back(std::make_unique<APC>(juce::ParameterID(envTargetId(slot), 1),
            "Envelope Target " + juce::String(slot+1), envTargetNames, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable(false)));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(envTargetEnabledId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Enabled", true));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(envTargetDepthId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Depth",
            juce::NormalisableRange<float>(0, 1, 0.0005f), 1.0f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([](float v, int) { return juce::String(v*200.0f-100.0f, v==0.5f?0:1)+"%"; })
                .withValueFromStringFunction([](const juce::String& v) { return (v.getFloatValue()+100.0f)/200.0f; })));
    }
    return { layout.begin(), layout.end() };
}

void PrismAudioProcessor::bindParameterPointers()
{
    const auto bind = [this](const juce::String& id)
    {
        auto* value = parameters.getRawParameterValue(id);
        jassert(value != nullptr);
        return value;
    };
    for (int i = 0; i < prismEq::pointCount; ++i)
    {
        auto& point = raw.points[static_cast<size_t>(i)];
        point = {bind(pointId(i,"Created")), bind(pointId(i,"Bypass")), bind(pointId(i,"Frequency")),
            bind(pointId(i,"Gain")), bind(pointId(i,"Q")), bind(pointId(i,"Type")), bind(pointId(i,"Slope")), bind(pointId(i,"Channel")),
            bind(pointId(i,"Dynamic")), bind(pointId(i,"Threshold")), bind(pointId(i,"Range")), bind(pointId(i,"Attack")), bind(pointId(i,"Release")), bind(pointId(i,"Tilt")), bind(pointId(i,"External")), bind(pointId(i,"Timing")), bind(pointId(i,"KillLow")), bind(pointId(i,"KillHigh")), bind(pointId(i,"KillSlope"))};
    }
    for (int slot = 0; slot < prismEq::killCount; ++slot)
    {
        raw.killAssignment[static_cast<size_t>(slot)] = bind(killId(slot,"Assignment"));
        raw.killEnabled[static_cast<size_t>(slot)] = bind(killId(slot,"Enabled"));
    }
    raw.killInvertEnabled = bind("killInvertEnabled");
    raw.killInvertToggle = bind("killInvertToggle");
    raw.mix = bind(ParameterIds::mix);
    raw.output = bind(ParameterIds::output);
    raw.autoGain = bind(ParameterIds::autoGain);
    raw.eqAmount = bind("eqAmount");
    raw.bypass = bind(ParameterIds::bypass);
    masterSequencerEnabled = bind("sequencerMasterEnabled");
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
    {
        auto& bankRaw = bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)];
        bankRaw.sequencerEnabled = bind(prismfx::sequencer::bankId("sequencerEnabled", bank));
        bankRaw.sequencerHostSync = bind(prismfx::sequencer::bankId("sequencerHostSync", bank));
        bankRaw.sequencerRate = bind(prismfx::sequencer::bankId("sequencerRate", bank));
        bankRaw.sequencerStart = bind(prismfx::sequencer::bankId("sequencerStart", bank));
        bankRaw.sequencerEnd = bind(prismfx::sequencer::bankId("sequencerEnd", bank));
        bankRaw.sequencerDirection = bind(prismfx::sequencer::bankId("sequencerDirection", bank));
        bankRaw.sequencerDirectionMode = bind(prismfx::sequencer::bankId("sequencerDirectionMode", bank));
        bankRaw.sequencerBipolar = bind(prismfx::sequencer::bankId("sequencerBipolar", bank));
        bankRaw.sequencerUnipolarNegative = bind(prismfx::sequencer::bankId("sequencerUnipolarNegative", bank));
        bankRaw.sequencerAttack = bind(prismfx::sequencer::bankId("sequencerAttack", bank));
        bankRaw.sequencerRelease = bind(prismfx::sequencer::bankId("sequencerRelease", bank));
        bankRaw.sequencerPeak = bind(prismfx::sequencer::bankId("sequencerPeak", bank));
        bankRaw.sequencerMove = bind(prismfx::sequencer::bankId("sequencerMove", bank));
        for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
        {
            const auto index = static_cast<size_t>(step);
            bankRaw.sequencerSteps[index] = bind(
                prismfx::sequencer::stepParameterId(step, bank));
        }
        for (int slot = 0; slot < prismfx::sequencer::targetSlotCount; ++slot)
        {
            const auto index = static_cast<size_t>(slot);
            bankRaw.sequencerTargets[index] = bind(
                prismfx::sequencer::targetParameterId(slot, bank));
            bankRaw.sequencerTargetEnabled[index] = bind(
                prismfx::sequencer::targetEnabledParameterId(slot, bank));
            bankRaw.sequencerTargetDepth[index] = bind(
                prismfx::sequencer::targetDepthParameterId(slot, bank));
            bankRaw.sequencerTargetPhase[index] = bind(
                prismfx::sequencer::targetPhaseParameterId(slot, bank));
        }
    }
    raw.sequencerGateShortLength = bind("sequencerGateShortLength");
    raw.sequencerGateLongLength = bind("sequencerGateLongLength");
    raw.sequencerGateAttack = bind("sequencerGateAttack");
    raw.sequencerGateRelease = bind("sequencerGateRelease");
    raw.sequencerGateMode = bind("sequencerGateMode");
    for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
        raw.sequencerGateSteps[static_cast<size_t>(step)] = bind(prismfx::sequencer::gateStepParameterId(step));
    const std::array<const char*, 8> envIds { "envSensitivity","envAttack","envRelease","envHP","envLP","envDepth","envEnabled","envExternal" };
    for (size_t i=0; i<envIds.size(); ++i) envControls[i] = bind(envIds[i]);
    for (int i=0; i<prismfx::envelope::slotCount; ++i)
    {
        envChoices[static_cast<size_t>(i)] = bind(prismfx::sequencer::envTargetId(i));
        envDepths[static_cast<size_t>(i)] = bind(prismfx::sequencer::envTargetDepthId(i));
        envEnabledSlots[static_cast<size_t>(i)] = bind(prismfx::sequencer::envTargetEnabledId(i));
    }
    for (size_t target = 0; target < prismfx::sequencer::targets.size(); ++target)
    {
        const auto& info = prismfx::sequencer::targets[target];
        auto* parameter = parameters.getParameter(info.parameterId);
        sequencerTargetParameters[target] = parameter;
        using Response = prismfx::sequencer::TargetResponse;
        const bool mirrored = info.response == Response::mirrored ||
            (info.response == Response::automatic &&
                (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr ||
                 dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr));
        // Cache the legal number of states once, outside the audio callback.
        // Explicit float-backed radio selectors have a linear integer range.
        if (mirrored && parameter != nullptr)
        {
            if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = 2;
            else if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = parameter->getNumSteps();
            else
            {
                const auto& range = parameter->getNormalisableRange();
                sequencerSelectorChoiceCounts[target] = range.interval > 0.0f
                    ? juce::jmax(1, juce::roundToInt((range.end-range.start)/range.interval)+1) : 0;
            }
        }
    }
}

float PrismAudioProcessor::load(const std::atomic<float>* value) noexcept
{
    const float loaded = value != nullptr
        ? value->load(std::memory_order_relaxed) : 0.0f;
    return std::isfinite(loaded) ? loaded : 0.0f;
}

prismfx::sequencer::TargetLayout PrismAudioProcessor::sequencerTargetLayout() const noexcept
{
    prismfx::sequencer::TargetLayout layout;
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            layout.choices[static_cast<size_t>(bank)][slot] = juce::roundToInt(load(bankRaw.sequencerTargets[slot]));
    }
    return layout;
}

bool PrismAudioProcessor::validateSequencerTargetState(const juce::ValueTree& state)
{
    using namespace prismfx::sequencer;
    TargetLayout layout;
    for (int bank = 0; bank < bankCount; ++bank)
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            const auto id = targetParameterId(slot, bank);
            int matches = 0;
            for (int i = 0; i < state.getNumChildren(); ++i)
            {
                const auto child = state.getChild(i);
                if (child.getProperty("id").toString() != id) continue;
                if (++matches != 1 || !child.hasProperty("value")) return false;
                const auto valueText = child.getProperty("value").toString().trim();
                const auto* begin = valueText.toRawUTF8();
                const auto* end = begin + valueText.getNumBytesAsUTF8();
                double value = 0.0;
                const auto parsed = std::from_chars(begin, end, value);
                if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value) || value < 0.0
                    || value > static_cast<double>(targets.size()) || std::floor(value) != value) return false;
                layout.choices[static_cast<size_t>(bank)][static_cast<size_t>(slot)] = static_cast<int>(value);
            }
            if (matches != 1) return false;
        }
    if (!layout.valid()) return false;
    std::array<bool, targets.size()+1> envOwned {};
    for (int slot=0; slot<prismfx::envelope::slotCount; ++slot)
    {
        int matches=0;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            const auto field=state.getChild(i);
            if (field.getProperty("id").toString()!=envTargetId(slot)) continue;
            double value=0;
            if (++matches != 1 || !dca::presetState::number(field.getProperty("value"), value)
                || value<0 || value>static_cast<double>(targets.size()) || std::floor(value)!=value) return false;
            const int choice=static_cast<int>(value);
            if (choice!=0 && (!isEnvelopeDestination(choice) || envOwned[static_cast<size_t>(choice)])) return false;
            envOwned[static_cast<size_t>(choice)]=true;
        }
        if (matches != 1) return false;
    }
    return true;
}

int PrismAudioProcessor::assignedSequencerBank(int targetChoice) const noexcept
{
    if (!prismfx::sequencer::TargetLayout::validChoice(targetChoice)) return -1;
    // Label colour follows ownership, not enabled state.
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
        for (auto* choice : bankPointers(bank).sequencerTargets)
            if (juce::roundToInt(load(choice)) == targetChoice) return bank;
    return -1;
}

dca::targetOwnership::DropPlan PrismAudioProcessor::planSequencerTargetDrop(int choice, int bank) const noexcept
{
    return sequencerTargetLayout().plan(choice, bank);
}

void PrismAudioProcessor::setSequencerTargetValue(const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter(id))
    {
        const auto normalised = parameter->convertTo0to1(value);
        if (parameter->getValue() == normalised) return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(normalised);
        parameter->endChangeGesture();
    }
}

bool PrismAudioProcessor::commitSequencerTargetDrop(int choice, int bank, dca::targetOwnership::Location expectedOwner)
{
    using namespace prismfx::sequencer;
    using dca::targetOwnership::DropKind;
    {
        const juce::ScopedLock lock(midiStateLock);
        // Recheck ownership and capacity after the asynchronous confirmation.
        const auto plan = sequencerTargetLayout().plan(choice, bank);
        if (!(plan.source == expectedOwner)) return false;
        if (plan.kind == DropKind::unchanged) return true;
        if (plan.kind != DropKind::add && plan.kind != DropKind::move) return false;
        const int slot = plan.destination.slot;
        if (plan.kind == DropKind::move)
        {
            const auto& source = bankPointers(plan.source.bank);
            const auto index = static_cast<size_t>(plan.source.slot);
            const auto depth = load(source.sequencerTargetDepth[index]);
            const auto phase = load(source.sequencerTargetPhase[index]);
            const auto enabled = load(source.sequencerTargetEnabled[index]);
            // Clear source before publishing destination; no duplicate exists during the edit.
            setSequencerTargetValue(targetParameterId(plan.source.slot, plan.source.bank), 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), depth);
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), phase);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), enabled);
        }
        else
        {
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), 0.0f);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), 1.0f);
        }
        setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(choice));
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return true;
}

void PrismAudioProcessor::removeSequencerTarget(int bank, int slot)
{
    using namespace prismfx::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount) || !juce::isPositiveAndBelow(slot, targetSlotCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void PrismAudioProcessor::randomiseSequencerTargets(int bank)
{
    using namespace prismfx::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        const auto layout = sequencerTargetLayout();
        if (!layout.valid()) return;
        juce::Random random;
        const auto replacement = layout.randomBank(bank, [&random](int count) { return random.nextInt(count); });
        // Clear the whole edited bank before reassigning, so slot permutations cannot duplicate targets.
        for (int slot = 0; slot < targetSlotCount; ++slot)
            setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), random.nextBool() ? 1.0f : 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), random.nextFloat());
            setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(replacement[static_cast<size_t>(slot)]));
        }
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

PrismAudioProcessor::TargetHighlights PrismAudioProcessor::getTargetHighlights() const noexcept
{
    using namespace prismfx::sequencer;
    TargetHighlights result;
    result.sequencerOwners = sequencerTargetLayout().owners();
    for (auto* target : envChoices)
    {
        const auto choice = juce::roundToInt(load(target));
        if (isEnvelopeDestination(choice))
            result.envelopeOwners[static_cast<size_t>(canonicalTargetChoice(choice))] = true;
    }
    return result;
}

bool PrismAudioProcessor::isEnvelopeTargetAssigned(int choice) const noexcept
{
    using namespace prismfx::sequencer;
    if (!isEnvelopeDestination(choice)) return false;
    const int canonical=canonicalTargetChoice(choice);
    for (auto* target : envChoices)
        if (canonicalTargetChoice(juce::roundToInt(load(target)))==canonical) return true;
    return false;
}

bool PrismAudioProcessor::addEnvelopeTarget(int choice)
{
    using namespace prismfx::sequencer;
    const juce::ScopedLock lock(midiStateLock);
    if (!isEnvelopeDestination(choice) || isEnvelopeTargetAssigned(choice)) return false;
    for (int slot=0;slot<prismfx::envelope::slotCount;++slot)
        if (load(envChoices[static_cast<size_t>(slot)])==0)
        {
            setSequencerTargetValue(envTargetDepthId(slot),1);
            setSequencerTargetValue(envTargetEnabledId(slot),1);
            setSequencerTargetValue(envTargetId(slot),static_cast<float>(choice));
            updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
            return true;
        }
    return false;
}

void PrismAudioProcessor::removeEnvelopeTarget(int slot)
{
    if (slot<0 || slot>=prismfx::envelope::slotCount) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(prismfx::sequencer::envTargetId(slot),0);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

std::array<std::uint32_t, prismfx::envelope::historySize> PrismAudioProcessor::envelopeDisplay() const noexcept
{
    std::array<std::uint32_t, prismfx::envelope::historySize> result {};
    if (!isEnvelopeEffective()) return result;
    auto write=envHistoryWrite.load(std::memory_order_acquire);
    for (size_t i=0;i<result.size();++i)
        result[i]=envHistory[(write+i)%result.size()].load(std::memory_order_relaxed);
    return result;
}

bool PrismAudioProcessor::isSequencerTargetAssigned(int targetChoice) const noexcept
{ return assignedSequencerBank(targetChoice) >= 0; }
float PrismAudioProcessor::applySequencerFrames(int targetChoice, float baseValue,
    const std::array<prismfx::sequencer::ModulationFrame, prismfx::sequencer::bankCount>& frames) const noexcept
{
    if (targetChoice <= 0 || targetChoice > static_cast<int>(sequencerTargetParameters.size())) return baseValue;
    auto* parameter = sequencerTargetParameters[static_cast<size_t>(targetChoice - 1)];
    if (parameter == nullptr) return baseValue;
    const int frameChoice = prismfx::sequencer::canonicalTargetChoice(targetChoice);
    bool assigned = false;
    for (const auto& frame : frames) assigned = assigned || frame[static_cast<size_t>(frameChoice)].assigned;
    auto& animated = sequencerAnimatedNormalised[static_cast<size_t>(targetChoice - 1)];
    const float envAmount = envAmounts[static_cast<size_t>(frameChoice)];
    const bool envAssigned = envAmount != 0.0f;
    if (!assigned && !envAssigned) { animated.store(-1.0f, std::memory_order_relaxed); return baseValue; }
    const float base = juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(baseValue));
    const int selectorChoiceCount = sequencerSelectorChoiceCounts[static_cast<size_t>(targetChoice - 1)];
    const bool inversePower = targetChoice==prismfx::sequencer::bypassTargetChoice || targetChoice>=prismfx::sequencer::firstPointBypassTargetChoice;
    float value = inversePower
        ? 1.0f-prismfx::sequencer::combineModulation(1.0f-base,frames,frameChoice,2)
        : prismfx::sequencer::combineModulation(base, frames, frameChoice, selectorChoiceCount);
    if (envAssigned)
    {
        if (selectorChoiceCount == 0)
            value = prismfx::envelope::modulate(value,envBlockLevel,envAmount);
        else if (std::abs(envAmount)>=0.5f)
        {
            const bool on=(envBlockLevel>=0.5f)==(envAmount>0.0f);
            value=(on != inversePower) ? 1.0f : 0.0f;
        }
    }
    const float actual = parameter->convertFrom0to1(value);
    animated.store(selectorChoiceCount > 0 ? parameter->convertTo0to1(actual) : value, std::memory_order_relaxed);
    return actual;
}
std::optional<float> PrismAudioProcessor::getSequencerAnimatedNormalised(const juce::String& parameterId) const noexcept
{
    return getSequencerAnimatedNormalised(prismfx::sequencer::targetChoiceForParameter(parameterId));
}

std::optional<float> PrismAudioProcessor::getSequencerAnimatedNormalised(int choice) const noexcept
{
    if (choice <= 0 || choice > static_cast<int>(sequencerAnimatedNormalised.size())) return std::nullopt;
    // Most controls are not modulated. Avoid ownership scans for those
    // whose audio-thread animation snapshot is already inactive.
    const float value = sequencerAnimatedNormalised[static_cast<size_t>(choice - 1)].load(std::memory_order_relaxed);
    if (!std::isfinite(value) || value < 0.0f) return std::nullopt;
    if ((!(load(masterSequencerEnabled) >= 0.5f && isSequencerTargetAssigned(choice))
            && !(isEnvelopeEffective() && isEnvelopeTargetAssigned(choice)))
        || lastCallbackWasBypassed.load(std::memory_order_relaxed)) return std::nullopt;
    const auto lastCallback = lastProcessBlockMs.load(std::memory_order_relaxed);
    if (lastCallback == 0 || juce::Time::getMillisecondCounter() - lastCallback > 250u) return std::nullopt;
    return juce::jlimit(0.0f, 1.0f, value);
}

bool PrismAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    const auto sidechain = layouts.getChannelSet(true, 1);
    return (sidechain.isDisabled() || sidechain == juce::AudioChannelSet::mono() || sidechain == juce::AudioChannelSet::stereo())
        && input == output
        && (output == juce::AudioChannelSet::mono()
            || output == juce::AudioChannelSet::stereo());
}

void PrismAudioProcessor::resetEnvelopeState() noexcept
{
    envDetector.reset();
    envTriggerEdges.reset();
    envCoefficientSettings.fill(-1000.0f);
    envAmounts.fill(0);
    envBlockLevel=0;
    envWasActive=false;
    envEffective.store(false,std::memory_order_relaxed);
    envExternalSelected.store(load(envControls[7])>=0.5f,std::memory_order_relaxed);
    envHistoryCounter=0;
    envDetectedPeak=0;
    for(auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
    envHistoryWrite.store(0,std::memory_order_release);
}

void PrismAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = juce::jmax(1.0, sampleRate);
    eqDisplayRate.store(currentSampleRate, std::memory_order_relaxed);
    eqDisplayMono.store(getTotalNumOutputChannels() == 1, std::memory_order_relaxed);
    spectrum.resetStream();
    for (auto& band : eqBands) band.prepare(currentSampleRate);
    for (auto& bank:rangeKills) bank.prepare(currentSampleRate);
    rangeMute.prepare(currentSampleRate);
    for (auto& value : dynamicOffsets) value.store(0.0f, std::memory_order_relaxed);
    for (auto& value : timingWeights) value.store(1.0f, std::memory_order_relaxed);
    bandSolo.prepare(currentSampleRate);
    autoGain.prepare(currentSampleRate);
    autoGainDb.store(0.0f, std::memory_order_relaxed);
    for (size_t i = 0; i < sequencerAnimatedNormalised.size(); ++i)
        sequencerAnimatedNormalised[i].store(-1.0f, std::memory_order_relaxed);

    const auto resetSmoother = [this](LinearSmoother& smoother, float value)
    {
        smoother.reset(currentSampleRate, smoothingSeconds);
        smoother.setCurrentAndTargetValue(value);
    };
    resetSmoother(mixValue,
        juce::jlimit(0.0f, 1.0f, load(raw.mix) * 0.01f));
    resetSmoother(outputGainValue,
        juce::Decibels::decibelsToGain(load(raw.output)));
    resetSmoother(bypassValue, load(raw.bypass) >= 0.5f ? 1.0f : 0.0f);
    bankClocks = {}; midiPhrases.reset(); resetEnvelopeState();
    previousFrames = {};
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    sequencerGateEnvelopes.reset();
}

void PrismAudioProcessor::releaseResources()
{
    spectrum.resetStream();
    resetEq(); resetEnvelopeState(); midiPhrases.reset(); bankClocks = {};
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
}

float PrismAudioProcessor::sanitiseSample(float sample, float limit) noexcept
{
    if (! std::isfinite(sample))
        return 0.0f;
    return juce::jlimit(-limit, limit, sample);
}

void PrismAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    lastProcessBlockMs.store(juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    lastCallbackWasBypassed.store(true,std::memory_order_relaxed);
    if(envWasActive) resetEnvelopeState();
    midiPhrases.reset(); bankClocks = {}; previousFrames = {};
    sequencerDisplaySteps.store(0,std::memory_order_relaxed);
    captureMidiCC(midi);
    autoGain.reset();
    autoGainDb.store(0.0f, std::memory_order_relaxed);
    for (auto& value : dynamicOffsets) value.store(0.0f, std::memory_order_relaxed);
    for (auto& value : timingWeights) value.store(1.0f, std::memory_order_relaxed);
    for (size_t i = 0; i < sequencerAnimatedNormalised.size(); ++i)
        sequencerAnimatedNormalised[i].store(-1.0f, std::memory_order_relaxed);
    prismSpectrum::Capture::Block spectrumBlock;
    // Main input/output layouts match; leave input-only sidechain channels untouched.
    const int mainChannels = juce::jmin(getMainBusNumOutputChannels(), buffer.getNumChannels());
    if (mainChannels > 0)
        spectrumBlock = spectrum.begin(buffer.getReadPointer(0),
            mainChannels > 1 ? buffer.getReadPointer(1) : nullptr, buffer.getNumSamples());
    if (spectrumBlock.count != 0)
        spectrum.finish(spectrumBlock, buffer.getReadPointer(0),
            mainChannels > 1 ? buffer.getReadPointer(1) : nullptr);
}

void PrismAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    lastProcessBlockMs.store(juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    lastCallbackWasBypassed.store(false,std::memory_order_relaxed);
    captureMidiCC(midi);
    juce::ScopedNoDenormals noDenormals;
    const int sampleCount = buffer.getNumSamples();
    // Sidechain channels belong to an input-only bus, not the main audio output.
    const int activeChannels = juce::jmin(getMainBusNumOutputChannels(), buffer.getNumChannels());
    if (sampleCount <= 0 || activeChannels <= 0)
        return;
    eqDisplayMono.store(activeChannels == 1, std::memory_order_relaxed);
    if (pendingProcessingReset.exchange(false, std::memory_order_acq_rel))
        { resetEq(); resetEnvelopeState(); bankClocks = {}; midiPhrases.reset(); previousFrames = {}; sequencerGateEnvelopes.reset(); }

    using namespace prismfx::sequencer;
    using dca::sequencerTrigger::Mode;
    using dca::sequencerTrigger::isStep;
    using dca::sequencerTrigger::isPlayed;
    using dca::sequencerTrigger::usesEnvelope;
    const bool midiInitiallyHeld = midiPhrases.held>0;
    int midiRises=0, lastPhraseOffset=0, lastNoteOffset=-1, lastReleaseOffset=sampleCount;
    for (const auto metadata : midi)
    {
        const auto message=metadata.getMessage();
        const int offset=juce::jlimit(0,sampleCount-1,metadata.samplePosition);
        if(message.isNoteOn())
        {
            lastNoteOffset=offset;
            if(midiPhrases.noteOn(message.getChannel(),message.getNoteNumber()))
            { ++midiRises; lastPhraseOffset=offset; lastReleaseOffset=sampleCount; }
        }
        else if(message.isNoteOff() || message.isAllNotesOff() || message.isAllSoundOff())
        {
            const bool wasHeld=midiPhrases.held>0;
            if(message.isNoteOff()) midiPhrases.noteOff(message.getChannel(),message.getNoteNumber());
            else midiPhrases.allOff(message.getChannel());
            if(wasHeld && midiPhrases.held==0) lastReleaseOffset=offset;
        }
    }
    // Detector runs after current sequencer frames: consume the previous
    // callback's complete envelope-edge summary to avoid a modulation cycle.
    const int envRises=envTriggerEdges.rises;
    const bool envelopeHigh=envTriggerEdges.high;
    const bool masterEnabled = load(masterSequencerEnabled) >= 0.5f;
    const int gateMode = juce::jlimit(
        0, 3, juce::roundToInt(load(raw.sequencerGateMode)));
    const bool gateEnabled = gateMode != 3;
    struct GateClock { bool enabled=false, once=false, running=false, stepped=false; double phase=0.0, increment=0.0, stepBase=0.0; int length=32, first=0, last=31, from=0, until=0; Direction direction=Direction::loop; } gateClock;
    std::array<int, bankCount> displaySteps { -1, -1, -1 };
    // Snapshot all slot choices once per block, including disabled banks/targets.
    // Even if a host writes a structural choice directly, only one owner may modulate.
    const auto targetLayout = masterEnabled ? sequencerTargetLayout() : TargetLayout {};
    const auto owners = targetLayout.owners();
    auto priorFrames = previousFrames;
    for (int bank = 0; bank < bankCount; ++bank)
        if (!masterEnabled || load(bankPointers(bank).sequencerEnabled) < 0.5f) priorFrames[static_cast<size_t>(bank)] = {};
    // Discard a previous-block modulation sample if its target has moved or been removed.
    for (int bank = 0; bank < bankCount; ++bank)
        for (size_t choice = 1; choice < owners.size(); ++choice)
            if (priorFrames[static_cast<size_t>(bank)][choice].assigned && owners[choice].bank != bank)
                priorFrames[static_cast<size_t>(bank)][choice] = {};
    std::array<ModulationFrame, bankCount> frames {};
    std::array<bool, targets.size()+1> hardTargets {};
    for (int bank = 0; bank < bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        auto& clock = bankClocks[static_cast<size_t>(bank)];
        const bool sequenceEnabled = masterEnabled && load(bankRaw.sequencerEnabled) >= 0.5f;
        // Bank 1 supplies the shared Gate clock even with modulation disabled.
        const bool clockEnabled = sequenceEnabled || (bank == 0 && gateEnabled);
        if (!clockEnabled)
        {
            clock.suspend();
            continue;
        }
        const bool hostSync=load(bankRaw.sequencerHostSync)>=0.5f;
        auto direction=static_cast<Direction>(juce::jlimit(0,5,juce::roundToInt(load(bankRaw.sequencerDirection))));
        auto mode=static_cast<Mode>(juce::jlimit(0,4,juce::roundToInt(load(bankRaw.sequencerDirectionMode))));
        if(direction==Direction::played)
        {
            // Legacy host automation can still address the reserved old index.
            direction=Direction::loop;
            if(mode==Mode::normal) mode=Mode::played;
        }
        const bool changed=clock.select(mode,static_cast<int>(direction));
        const bool onceMode=direction==Direction::once;
        const bool stepMode=isStep(mode);
        const bool playedMode=isPlayed(mode);
        const bool envMode=usesEnvelope(mode);
        juce::Optional<juce::AudioPlayHead::PositionInfo> hostPosition;
        if(hostSync)
            if(auto* playhead=getPlayHead()) hostPosition=playhead->getPosition();
        double bpm=120.0;
        if(hostPosition.hasValue())
            if(const auto hostBpm=hostPosition->getBpm())
                if(std::isfinite(*hostBpm) && *hostBpm>0.0) bpm=juce::jlimit(10.0,1000.0,*hostBpm);
        const bool sourceHigh=envMode?envelopeHigh:midiPhrases.held>0;
        const int rises=envMode?envRises:midiRises;
        const int triggerOffset=envMode?0:lastPhraseOffset;
        const bool phraseTriggered=playedMode && (rises>0 || (changed && sourceHigh));
        const bool normalOnceTriggered=mode==Mode::normal && onceMode && lastNoteOffset>=0;
        if(normalOnceTriggered || phraseTriggered) clock.onceRunning=true;
        if(!onceMode) clock.onceRunning=false;
        const auto previousTick=clock.stepTick;
        const double previousElapsed=clock.stepElapsed;
        if(stepMode) clock.advanceSteps(rises);
        const bool playedDuring=sourceHigh || (!envMode && (midiInitiallyHeld || rises>0))
            || (envMode && rises>0);
        const bool clockRunning=stepMode ? clock.stepTick>=0
            : playedMode ? playedDuring && (!onceMode || clock.onceRunning)
            : !onceMode || clock.onceRunning;
        clock.sourceHeld=sourceHigh;

        std::array<float, prismfx::sequencer::stepCount> steps {};
        const bool bipolar = sequenceEnabled && load(bankRaw.sequencerBipolar) >= 0.5f;
        const bool unipolarNegative = sequenceEnabled && ! bipolar
            && load(bankRaw.sequencerUnipolarNegative) >= 0.5f;
        const bool sequenceModulating = sequenceEnabled && clockRunning;
        const auto modulatedPrevious = [this, bank, sequenceModulating, &priorFrames](int target, const std::atomic<float>* parameter)
        {
            const float base = load(parameter);
            return sequenceModulating ? applySequencerFrames(prismfx::sequencer::bankControlChoice(target, bank), base, priorFrames) : base;
        };
        if (sequenceEnabled)
        {
            float sequenceMinimum = 1.0f;
            float sequenceMaximum = 0.0f;
            for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                steps[index] = juce::jlimit(
                    0.0f, 1.0f, load(bankRaw.sequencerSteps[index]));
                sequenceMinimum = juce::jmin(sequenceMinimum, steps[index]);
                sequenceMaximum = juce::jmax(sequenceMaximum, steps[index]);
            }
            const float peak = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                prismfx::sequencer::sequencerDepthTargetChoice, bankRaw.sequencerPeak));
            const float move = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                prismfx::sequencer::sequencerOffsetTargetChoice, bankRaw.sequencerMove));
            if (std::abs(peak) > 0.000001f || std::abs(move) > 0.000001f)
                for (auto& value : steps)
                    value = prismfx::sequencer::applyDepthOffset(
                        value, sequenceMinimum, sequenceMaximum,
                        peak, move, bipolar);
        }

        const int rate = juce::jlimit(
            0, prismfx::sequencer::rateChoiceCount - 1,
            static_cast<int>(std::lround(load(bankRaw.sequencerRate))));
        const double beatsPerStep = prismfx::sequencer::beatsForRate(rate);
        const double phaseIncrement = bpm / (
            60.0 * beatsPerStep * currentSampleRate);
        if(normalOnceTriggered || phraseTriggered)
            clock.freePhase=-static_cast<double>(normalOnceTriggered?lastNoteOffset:triggerOffset)*phaseIncrement;
        double clockPhaseAtBlockStart=clock.freePhase;
        double sequencePhase=clock.freePhase+0.5*static_cast<double>(sampleCount)*phaseIncrement;
        int activeFrom=0, activeUntil=sampleCount;
        if(playedMode)
        {
            if(phraseTriggered) activeFrom=triggerOffset;
            if(!envMode && !sourceHigh) activeUntil=lastReleaseOffset;
            if(activeUntil>activeFrom)
                sequencePhase=clock.freePhase+0.5*static_cast<double>(activeFrom+activeUntil)*phaseIncrement;
        }
        if(mode==Mode::normal && hostSync && !onceMode && hostPosition.hasValue())
            if(const auto ppq=hostPosition->getPpqPosition())
                if(std::isfinite(*ppq)){sequencePhase=*ppq/beatsPerStep; clockPhaseAtBlockStart=sequencePhase;}
        if(clockRunning && !stepMode)
            clock.freePhase+=static_cast<double>(playedMode?activeUntil:sampleCount)*phaseIncrement;
        if(!onceMode && clock.freePhase>1048576.0)
            clock.freePhase=std::fmod(clock.freePhase,static_cast<double>(stepCount*8));

        const int firstStep = juce::jlimit(
            1, prismfx::sequencer::stepCount - 1,
            static_cast<int>(std::lround(modulatedPrevious(
                prismfx::sequencer::sequencerStartTargetChoice,
                bankRaw.sequencerStart)))) - 1;
        const int lastStep = juce::jlimit(
            firstStep + 2, prismfx::sequencer::stepCount,
            static_cast<int>(std::lround(modulatedPrevious(
                prismfx::sequencer::sequencerEndTargetChoice,
                bankRaw.sequencerEnd)))) - 1;
        const float attack = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            prismfx::sequencer::sequencerAttackTargetChoice, bankRaw.sequencerAttack));
        const float release = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            prismfx::sequencer::sequencerReleaseTargetChoice,
            bankRaw.sequencerRelease));
        const int onceLength = lastStep - firstStep + 1;
        double stepBase=0.0;
        if(stepMode && clock.stepTick>=0)
        {
            const int cycle=direction==Direction::bounce?2*(onceLength-1):direction==Direction::random?8*onceLength:onceLength;
            clock.constrainStep(onceLength,cycle,onceMode);
            const bool finishedOnce=onceMode && previousTick>=onceLength-1;
            if(finishedOnce) clock.stepElapsed=previousElapsed;
            stepBase=static_cast<double>(clock.stepTick);
            sequencePhase=stepBase;
            if(rises>0 && !finishedOnce) activeFrom=triggerOffset;
            clockPhaseAtBlockStart=stepBase+clock.stepElapsed-static_cast<double>(activeFrom)*phaseIncrement;
            clock.stepElapsed=(std::min)(0.999999,clock.stepElapsed+static_cast<double>(sampleCount-activeFrom)*phaseIncrement);
        }
        const bool onceBlockRunning=onceMode && clock.onceRunning;
        const bool inRange=!onceMode || stepMode || (onceBlockRunning && oncePhaseActive(sequencePhase,onceLength));
        const bool sequenceActive=sequenceEnabled && clockRunning && inRange && activeUntil>activeFrom;
        if(onceBlockRunning && !stepMode && clock.freePhase>=onceLength) clock.onceRunning=false;
        if(playedMode && !sourceHigh) clock.onceRunning=false;
        float canonical=onceMode?0.5f:1.0f;
        if(sequenceActive)
            canonical=prismfx::sequencer::evaluate(steps,sequencePhase,firstStep,lastStep,direction,
                stepMode?0.0f:attack,stepMode?0.0f:release);
        auto& frame = frames[static_cast<size_t>(bank)];
        if (sequenceActive)
            for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            {
                if (load(bankRaw.sequencerTargetEnabled[slot]) < 0.5f) continue;
                const int choice = targetLayout.choices[static_cast<size_t>(bank)][slot];
                if (!TargetLayout::validChoice(choice)) continue;
                if (!(owners[static_cast<size_t>(choice)] == dca::targetOwnership::Location { bank, static_cast<int>(slot) })) continue;
                auto& destination = frame[static_cast<size_t>(choice)];
                if (destination.assigned) continue;
                float value = canonical;
                const float phase = load(bankRaw.sequencerTargetPhase[slot]);
                if (phase > 0.0f && phase < 1.0f)
                    value = prismfx::sequencer::evaluate(steps, prismfx::sequencer::phaseWithTargetOffset(sequencePhase, onceLength, direction, phase), firstStep, lastStep, direction, stepMode?0.0f:attack, stepMode?0.0f:release);
                destination = { value, load(bankRaw.sequencerTargetDepth[slot]), true, bipolar, unipolarNegative };
                hardTargets[static_cast<size_t>(choice)] = hardStepModulation(destination, stepMode, attack, release);
            }
        // Display every bank at the final sample, like Gate, independently of
        // the block-rate modulation evaluation. Each bank retains its own clock.
        const double displayPhase=stepMode?stepBase:clockPhaseAtBlockStart+static_cast<double>(sampleCount-1)*phaseIncrement;
        const bool displayActive=sequenceEnabled && clockRunning && (!playedMode || sourceHigh)
            && (!onceMode || stepMode || oncePhaseActive(displayPhase,onceLength));
        displaySteps[static_cast<size_t>(bank)]=displayActive?firstStep+prismfx::sequencer::positionForPhase(displayPhase,onceLength,direction).current:-1;
        if(bank==0)
            gateClock={gateEnabled,onceMode&&!stepMode,clockRunning,stepMode,clockPhaseAtBlockStart,phaseIncrement,stepBase,
                onceLength,firstStep,lastStep,activeFrom,activeUntil,direction};
    }
    previousFrames = frames;
    for (size_t target = 1; target <= sequencerAnimatedNormalised.size(); ++target)
    {
        bool assigned = false;
        for (const auto& frame : frames) assigned = assigned || frame[target].assigned;
        if (!assigned) sequencerAnimatedNormalised[target - 1].store(-1.0f, std::memory_order_relaxed);
    }
    const auto sequenced = [this, &frames](int target, const std::atomic<float>* parameter)
    { return applySequencerFrames(target, load(parameter), frames); };
    // Evaluate envelope controls AFTER the sequencer, then scan only the
    // chosen input bus before writing any output. Never feed ENV back to
    // sequencer or ENV controls. Effect destinations combine in that order.
    envAmounts.fill(0.0f);
    envTriggerEdges.beginBlock();
    const bool envOn=sequenced(envEnabledTargetChoice,envControls[6])>=0.5f;
    const bool external=sequenced(envExternalTargetChoice,envControls[7])>=0.5f;
    const bool sideAvailable=getBusCount(true)>1 && getChannelCountOfBus(true,1)>0;
    envExternalAvailable.store(sideAvailable,std::memory_order_relaxed);
    envExternalSelected.store(external,std::memory_order_relaxed);
    const bool envActive=envOn && (!external || sideAvailable);
    envEffective.store(envActive,std::memory_order_relaxed);
    const float sens=sequenced(envSensitivityTargetChoice,envControls[0]);
    const float att=sequenced(envAttackTargetChoice,envControls[1]);
    const float rel=sequenced(envReleaseTargetChoice,envControls[2]);
    const float hp=sequenced(envHPTargetChoice,envControls[3]);
    const float lp=sequenced(envLPTargetChoice,envControls[4]);
    const float depth=sequenced(envDepthTargetChoice,envControls[5])*0.01f;
    if (envActive)
    {
        if (!envWasActive || external!=envLastExternal) { envDetector.reset(); envTriggerEdges.reset(); envDetectedPeak=0; envHistoryCounter=0; }
        if (sens != envCoefficientSettings[0]) envGain = juce::Decibels::decibelsToGain(sens);
        if (att != envCoefficientSettings[1]) envAttackCoefficient = prismfx::envelope::timeCoefficient(att,currentSampleRate);
        if (rel != envCoefficientSettings[2]) envReleaseCoefficient = prismfx::envelope::timeCoefficient(rel,currentSampleRate);
        if (hp != envCoefficientSettings[3]) envHPCoefficient = onePoleCoefficient(hp,currentSampleRate);
        if (lp != envCoefficientSettings[4]) envLPCoefficient = onePoleCoefficient(lp,currentSampleRate);
        envCoefficientSettings = { sens, att, rel, hp, lp };
        const bool highPass = hp > 20, lowPass = lp < 20000;
        const auto input=getBusBuffer(buffer,true,external?1:0);
        const auto* inL=input.getReadPointer(0);
        const auto* inR=input.getNumChannels()>1?input.getReadPointer(1):inL;
        const unsigned graphPeriod=static_cast<unsigned>(juce::jmax(1.0,currentSampleRate/100.0));
        for(int sample=0;sample<sampleCount;++sample)
        {
            float detected=0;
            envBlockLevel=envDetector.step(inL[sample], inR[sample], envHPCoefficient, envLPCoefficient,
                highPass, lowPass, envGain, envAttackCoefficient, envReleaseCoefficient, detected);
            envTriggerEdges.observe(envBlockLevel);
            envDetectedPeak=juce::jmax(envDetectedPeak,detected);
            if (++envHistoryCounter>=graphPeriod)
            {
                envHistoryCounter=0;
                const auto write=envHistoryWrite.load(std::memory_order_relaxed);
                envHistory[write % envHistory.size()].store(prismfx::envelope::pack(envDetectedPeak,envBlockLevel),std::memory_order_relaxed);
                envHistoryWrite.store((write+1)%static_cast<unsigned>(envHistory.size()),std::memory_order_release);
                envDetectedPeak=0;
            }
        }
        std::array<bool,prismfx::sequencer::targets.size()+1> envOwned {};
        for (size_t slot=0;slot<envChoices.size();++slot)
        {
            const int choice=juce::roundToInt(load(envChoices[slot]));
            if (!isEnvelopeDestination(choice) || load(envEnabledSlots[slot])<0.5f) continue;
            const auto key=static_cast<size_t>(canonicalTargetChoice(choice));
            if (!envOwned[key]) { envOwned[key]=true; envAmounts[key]=depth*(2.0f*load(envDepths[slot])-1.0f); }
        }
    }
    else
    {
        envBlockLevel=0;
        envTriggerEdges.reset();
        if (envWasActive)
        {
            envDetector.reset();
            for (auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
        }
    }
    envWasActive=envActive;
    envLastExternal=external;

    const auto hard = [&hardTargets](int choice) noexcept
    { return hardTargets[static_cast<size_t>(canonicalTargetChoice(choice))]; };
    setModulatedTarget(mixValue, juce::jlimit(
        0.0f, 1.0f, sequenced(mixTargetChoice, raw.mix) * 0.01f), hard(mixTargetChoice));
    setModulatedTarget(outputGainValue, juce::Decibels::decibelsToGain(
        sequenced(outputTargetChoice, raw.output)), hard(outputTargetChoice));
    setModulatedTarget(bypassValue, sequenced(bypassTargetChoice, raw.bypass) >= 0.5f ? 1.0f : 0.0f,
        hard(bypassTargetChoice));

    const float eqAmount=sequenced(prismfx::sequencer::eqAmountTargetChoice,raw.eqAmount);
    std::array<bool, prismEq::pointCount * 3> pointTargets {};
    std::array<bool, prismEq::pointCount> tiltTargets {}, slopeTargets {};
    std::array<bool, prismEq::pointCount*2> boundaryTargets {};
    for (const auto& frame : frames)
        for (size_t choice = prismfx::sequencer::firstPointTargetChoice; choice < frame.size(); ++choice)
        {
            if (!frame[choice].assigned && envAmounts[choice]==0.0f) continue;
            const int target=static_cast<int>(choice);
            const int index=target-prismfx::sequencer::firstPointTargetChoice;
            if (index < static_cast<int>(pointTargets.size())) pointTargets[static_cast<size_t>(index)] = true;
            else if (target >= prismfx::sequencer::firstTiltTargetChoice && target < prismfx::sequencer::firstTiltTargetChoice+prismEq::pointCount)
                tiltTargets[static_cast<size_t>(target-prismfx::sequencer::firstTiltTargetChoice)] = true;
            else if (target>=prismfx::sequencer::firstKillBoundaryTargetChoice && target<prismfx::sequencer::eqAmountTargetChoice)
                boundaryTargets[static_cast<size_t>(target-prismfx::sequencer::firstKillBoundaryTargetChoice)]=true;
            else if(target>=prismfx::sequencer::firstSlopeTargetChoice && target<prismfx::sequencer::firstSlopeTargetChoice+prismEq::pointCount)
                slopeTargets[static_cast<size_t>(target-prismfx::sequencer::firstSlopeTargetChoice)]=true;
        }
    // Apply inversion after all individual Kill modulation, without rewriting any base state.
    bool invert = prismEq::invertBase(load(raw.killInvertEnabled) >= 0.5f,
        load(raw.killInvertToggle) >= 0.5f, isKillInvertHeld());
    constexpr int invertTarget = prismfx::sequencer::killInvertTargetChoice;
    invert = applySequencerFrames(invertTarget,invert?1.0f:0.0f,frames)>=0.5f;
    std::array<int, prismEq::killCount> killAssignments {};
    std::array<bool, prismEq::killCount> killEnabled {};
    for (int slot = 0; slot < prismEq::killCount; ++slot)
    {
        const auto s = static_cast<size_t>(slot);
        killAssignments[s] = juce::roundToInt(load(raw.killAssignment[s]));
        const int target = prismfx::sequencer::killTargetChoice(slot);
        const bool base = load(raw.killEnabled[s]) >= 0.5f || isKillHeld(slot);
        killEnabled[s] = applySequencerFrames(target,base?1.0f:0.0f,frames)>=0.5f;
    }
    for (size_t s = 0; s < killEnabled.size(); ++s)
    {
        const int id = killAssignments[s];
        const bool valid = id > 0 && id <= prismEq::pointCount
            && load(raw.points[static_cast<size_t>(id-1)].created) >= 0.5f;
        killEnabled[s] = prismEq::effectiveKill(killEnabled[s], invert, valid);
    }
    const auto killedPoints = prismEq::killMask(killAssignments, killEnabled);
    std::array<bool,prismEq::pointCount> assignedKills{},hardKills{};
    bool hardMute=false;
    for(int slot=0;slot<prismEq::killCount;++slot) {const int id=killAssignments[static_cast<size_t>(slot)];if(id>0&&id<=prismEq::pointCount) hardKills[static_cast<size_t>(id-1)]=hardKills[static_cast<size_t>(id-1)]||hard(killTargetChoice(slot))||hard(killInvertTargetChoice);}
    for (const auto id:killAssignments) if (id>0 && id<=prismEq::pointCount) assignedKills[static_cast<size_t>(id-1)]=true;
    std::array<prismEq::killBands::Bank*,prismEq::pointCount> runningKills{};
    size_t runningKillCount=0;
    std::array<prismEq::killBands::Range,prismEq::pointCount> killedRanges{};
    size_t killedRangeCount=0;
    std::array<prismEq::DynamicBand*, prismEq::pointCount> activeBands {};
    size_t activeBandCount = 0;
    const auto auditionMask = getSoloMask();
    bool activeKill = false, externalNeeded = false;
    bandSolo.beginBlock();
    for (size_t i = 0; i < eqBands.size(); ++i)
    {
        const auto& point = raw.points[i];
        auto& band = eqBands[i];
        const bool created = load(point.created) >= 0.5f;
        const auto type=prismEq::filterType(juce::roundToInt(load(point.type)));
        const int first = prismfx::sequencer::pointTargetChoice(static_cast<int>(i), 0);
        const auto pointValue = [&](int field, const std::atomic<float>* parameter)
        {
            if (created && type!=prismEq::FilterType::kill && pointTargets[i * 3 + static_cast<size_t>(field)])
                return sequenced(first + field, parameter);
            auto& animated = sequencerAnimatedNormalised[static_cast<size_t>(first + field - 1)];
            if (animated.load(std::memory_order_relaxed) >= 0.0f)
                animated.store(-1.0f, std::memory_order_relaxed);
            return load(parameter);
        };
        const float hz=pointValue(0,point.frequency);
        const float baseGain=pointValue(1,point.gain), q=pointValue(2,point.q);
        const float gain=prismEq::scaleGain(baseGain,eqAmount);
        const int tiltTarget=prismfx::sequencer::tiltTargetChoice(static_cast<int>(i));
        const bool modulateTilt=created && type==prismEq::FilterType::tilt && tiltTargets[i];
        const float tilt=modulateTilt?sequenced(tiltTarget,point.tilt):load(point.tilt);
        if (!modulateTilt) sequencerAnimatedNormalised[static_cast<size_t>(tiltTarget-1)].store(-1.0f,std::memory_order_relaxed);
        const int slopeTarget=prismfx::sequencer::slopeTargetChoice(static_cast<int>(i));
        const bool modulateSlope=created && prismEq::usesSlope(type) && slopeTargets[i];
        const float slope=modulateSlope?sequenced(slopeTarget,point.slope):load(point.slope);
        if(!modulateSlope) sequencerAnimatedNormalised[static_cast<size_t>(slopeTarget-1)].store(-1.0f,std::memory_order_relaxed);
        const auto channel=prismEq::channelMode(juce::roundToInt(load(point.channel)));
        const bool pointEnabled = created && sequenced(firstPointBypassTargetChoice+static_cast<int>(i),point.bypass)<0.5f;
        activeKill = activeKill || (pointEnabled && killedPoints[i] && !(activeChannels == 1 && channel == prismEq::ChannelMode::side));
        const bool rangeType=type==prismEq::FilterType::kill;
        const bool rangeEnabled=pointEnabled && rangeType && (!assignedKills[i] || killedPoints[i]) && !(activeChannels==1 && channel==prismEq::ChannelMode::side);
        auto& rangeBank=rangeKills[i];
        const auto boundaryValue=[&](int field,const std::atomic<float>* parameter)
        {
            const int choice=prismfx::sequencer::killBoundaryTargetChoice(static_cast<int>(i),field);
            if (created && rangeType && boundaryTargets[i*2+static_cast<size_t>(field)]) return sequenced(choice,parameter);
            sequencerAnimatedNormalised[static_cast<size_t>(choice-1)].store(-1.0f,std::memory_order_relaxed);
            return load(parameter);
        };
        const float low=boundaryValue(0,point.killLow),high=boundaryValue(1,point.killHigh);
        const auto rangeChannel=prismEq::effectiveChannel(channel,activeChannels==1);
        const bool hardPower=hard(firstPointBypassTargetChoice+static_cast<int>(i))||hardKills[i];
        const bool hardRange=hardPower||hard(killBoundaryTargetChoice(static_cast<int>(i),0))||hard(killBoundaryTargetChoice(static_cast<int>(i),1));
        if(rangeType&&created) hardMute=hardMute||hardRange;
        rangeBank.configure(rangeEnabled,low,high,juce::roundToInt(load(point.killSlope)),rangeChannel,hardRange);
        if (rangeBank.running()) runningKills[runningKillCount++]=&rangeBank;
        if (rangeEnabled && rangeChannel==prismEq::ChannelMode::stereo)
            killedRanges[killedRangeCount++]=prismEq::killBands::range(currentSampleRate,low,high);
        activeKill=activeKill || rangeEnabled;
        band.configure(pointEnabled && !rangeType,
            hz, gain, q, killedPoints[i] && !rangeType, rangeType?prismEq::FilterType::bell:type, slope, channel, activeChannels == 1,
            {load(point.dynamic)>=0.5f,load(point.threshold),prismEq::scaleGain(load(point.range),eqAmount),load(point.attack),load(point.release),load(point.external)>=0.5f,prismEq::timingMode(juce::roundToInt(load(point.timing)))},tilt,hardPower||hard(first)||hard(first+1)||hard(first+2)||hard(tiltTarget)||hard(slopeTarget)||hard(eqAmountTargetChoice));
        externalNeeded = externalNeeded || band.usesExternalDetector();
        bandSolo.configure(i, created && (auditionMask & (1u << i)) != 0,
                           hz,q,channel,activeChannels==1,rangeType,low,high,juce::roundToInt(load(point.killSlope)),slope);
        if (band.running()) activeBands[activeBandCount++] = &band;
    }

    rangeMute.configure(prismEq::killBands::coversAll(currentSampleRate,killedRanges,killedRangeCount),hardMute);
    autoGain.configure(sequenced(autoGainTargetChoice,raw.autoGain) >= 0.5f && sequenced(bypassTargetChoice,raw.bypass) < 0.5f && activeBandCount != 0,
                       activeKill || runningKillCount != 0 || bandSolo.running());
    const bool processAutoGain = autoGain.running();

    std::array<prismfx::sequencer::GateStepMode,
               prismfx::sequencer::stepCount> gateSteps {};
    if (gateEnabled)
        for (int step = 0; step < prismfx::sequencer::stepCount; ++step)
            gateSteps[static_cast<size_t>(step)] =
                prismfx::sequencer::gateStepModeFromChoice(
                    load(raw.sequencerGateSteps[static_cast<size_t>(step)]));
    const float shortLength = juce::jlimit(0.10f, 0.60f, sequenced(
        prismfx::sequencer::sequencerGateShortTargetChoice,
        raw.sequencerGateShortLength));
    const float longLength = juce::jlimit(0.65f, 0.95f, sequenced(
        prismfx::sequencer::sequencerGateLongTargetChoice,
        raw.sequencerGateLongLength));
    const bool gateProcessing = gateEnabled || !sequencerGateEnvelopes.open();
    const double gateAttack = gateProcessing ? prismfx::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(prismfx::sequencer::sequencerGateAttackTargetChoice,
            raw.sequencerGateAttack)), currentSampleRate) : 0.0f;
    const double gateRelease = gateProcessing ? prismfx::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(prismfx::sequencer::sequencerGateReleaseTargetChoice,
            raw.sequencerGateRelease)), currentSampleRate) : 0.0f;
    int gateActiveStep = -1;

    auto* left = buffer.getWritePointer(0);
    auto* right = activeChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    const float* sideLeft = nullptr;
    const float* sideRight = nullptr;
    if (externalNeeded && getChannelCountOfBus(true, 1) > 0
        && buffer.getNumChannels() >= getTotalNumInputChannels())
    {
        const auto sidechain = getBusBuffer(buffer, true, 1);
        sideLeft = sidechain.getReadPointer(0);
        sideRight = sidechain.getNumChannels() > 1 ? sidechain.getReadPointer(1) : sideLeft;
    }
    const auto spectrumBlock = spectrum.begin(left, right, sampleCount);
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const float dryL = left[sample];
        const float dryR = right != nullptr ? right[sample] : dryL;
        float gateTarget = 1.0f;
        if (gateEnabled)
        {
            gateActiveStep = -1;
            const double rawPhase=gateClock.phase+static_cast<double>(sample)*gateClock.increment;
            const double gatePhase=gateClock.stepped?juce::jlimit(gateClock.stepBase,gateClock.stepBase+0.999999,rawPhase):rawPhase;
            if(gateClock.enabled && gateClock.running && sample>=gateClock.from && sample<gateClock.until
                && (!gateClock.once || prismfx::sequencer::oncePhaseActive(gatePhase,gateClock.length)))
            {
                const auto position=prismfx::sequencer::positionForPhase(gatePhase,
                    gateClock.last-gateClock.first+1,gateClock.direction);
                gateActiveStep = gateClock.first + position.current;
                gateTarget = prismfx::sequencer::gateStepTarget(
                    gateSteps[static_cast<size_t>(gateActiveStep)],
                    position.fraction, shortLength, longLength);
            }
        }
        const auto gateGains = gateProcessing
            ? sequencerGateEnvelopes.advance(gateMode, gateTarget, gateAttack, gateRelease)
            : std::array<float, 3> { 1.0f, 1.0f, 1.0f };

        float effectInputL = dryL * gateGains[0];
        float effectInputR = dryR * gateGains[0];
        float wetL = effectInputL, wetR = effectInputR;
        const float scL = sideLeft != nullptr ? sideLeft[sample] : 0.0f;
        const float scR = sideRight != nullptr ? sideRight[sample] : 0.0f;
        for (size_t band = 0; band < activeBandCount; ++band)
            activeBands[band]->process(wetL, wetR, dryL, dryR, scL, scR);
        if (processAutoGain)
            autoGain.process(effectInputL, effectInputR, wetL, wetR, gateGains[0] >= 0.995f);
        for (size_t k=0;k<runningKillCount;++k) runningKills[k]->process(wetL,wetR);
        if (rangeMute.running()) rangeMute.process(wetL,wetR);
        // Audition overrides all EQ/Kill processing, including full-range mute.
        if (bandSolo.running()) bandSolo.process(effectInputL,effectInputR,wetL,wetR);
        wetL *= gateGains[1];
        wetR *= gateGains[1];
        const float mix = mixValue.getNextValue();
        const float gain = outputGainValue.getNextValue();
        float processedL = gain * (dryL * (1.0f - mix) + wetL * mix);
        float processedR = gain * (dryR * (1.0f - mix) + wetR * mix);
        processedL *= gateGains[2];
        processedR *= gateGains[2];
        const float bypass = bypassValue.getNextValue();
        left[sample] = sanitiseSample(
            processedL + (dryL - processedL) * bypass, 64.0f);
        if (right != nullptr)
            right[sample] = sanitiseSample(
                processedR + (dryR - processedR) * bypass, 64.0f);
    }
    // Publish one coherent display snapshot after the final audio sample.
    std::uint32_t displaySnapshot = static_cast<std::uint32_t>(gateActiveStep + 1) << 18;
    for (int bank = 0; bank < bankCount; ++bank)
        displaySnapshot |= static_cast<std::uint32_t>(displaySteps[static_cast<size_t>(bank)] + 1) << (6 * bank);
    sequencerDisplaySteps.store(displaySnapshot, std::memory_order_relaxed);
    for (size_t i=0;i<eqBands.size();++i)
    {
        dynamicOffsets[i].store(eqBands[i].gainOffset(),std::memory_order_relaxed);
        timingWeights[i].store(eqBands[i].responseWeight(),std::memory_order_relaxed);
    }
    autoGainDb.store(autoGain.running() ? autoGain.correctionDb() : 0.0f, std::memory_order_relaxed);
    spectrum.finish(spectrumBlock, left, right);
}

void PrismAudioProcessor::setKillToggleMode(bool toggle)
{
    clearHeldKills();
    if (killToggleMode.exchange(toggle, std::memory_order_relaxed) != toggle)
        updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void PrismAudioProcessor::setGraphDisplay(unsigned int mask)
{
    mask &= allGraphDisplay;
    if (graphDisplayMask.exchange(mask, std::memory_order_relaxed) != mask)
        updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void PrismAudioProcessor::setSpectrumSettings(prismSpectrum::Settings settings)
{
    const auto packed=prismSpectrum::Settings::normalised(settings).pack();
    if (spectrumDisplaySettings.exchange(packed,std::memory_order_relaxed)!=packed)
        updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void PrismAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.setProperty("instanceZoom", getInstanceZoom(), nullptr);
    state.setProperty("editorLowerPanelState",getEditorLowerPanelState(),nullptr);
    state.setProperty("graphDisplay", static_cast<int>(graphDisplay()), nullptr);
    state.setProperty("killToggleMode", isKillToggleMode(), nullptr);
    const auto settings=getSpectrumSettings();
    state.setProperty("spectrumBlockSize",settings.blockSize,nullptr);
    state.setProperty("spectrumAverageMs",settings.averageMs,nullptr);
    state.setProperty("spectrumAntiAlias",settings.antiAlias ? 1 : 0,nullptr);
    writeMidiMappingsToState(state);
    if (const auto xml = state.createXml())
        copyXmlToBinary(*xml, destination);
}

void PrismAudioProcessor::setStateInformation(const void* data, int size)
{
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName("PrismParameters"))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    if (completeCompatibleState(state, true).failed())
        return;
    if (!validateSequencerTargetState(state)) return;
    const juce::ScopedLock lock(midiStateLock);
    restoreMidiMappingsFromState(state);
    setInstanceZoom(static_cast<int>(state.getProperty("instanceZoom", getInstanceZoom())));
    setEditorLowerPanelState(static_cast<int>(state.getProperty("editorLowerPanelState",-1)));
    const int display = static_cast<int>(state.getProperty("graphDisplay", static_cast<int>(defaultGraphDisplay)));
    graphDisplayMask.store(display >= 0
        ? (static_cast<unsigned int>(display) & allGraphDisplay) : defaultGraphDisplay, std::memory_order_relaxed);
    killToggleMode.store(static_cast<bool>(state.getProperty("killToggleMode", true)), std::memory_order_relaxed);
    const auto readSetting=[&state](const char* key,int fallback,int high)
    {
        double value=0.0;
        if (!dca::presetState::number(state.getProperty(key),value) || value<0.0
            || value>static_cast<double>(high) || std::floor(value)!=value) return fallback;
        return static_cast<int>(value);
    };
    const auto settings=prismSpectrum::Settings::normalised({
        readSetting("spectrumBlockSize",0,32768),
        readSetting("spectrumAverageMs",prismSpectrum::Settings::defaultAverageMs,prismSpectrum::Settings::maxAverageMs),
        readSetting("spectrumAntiAlias",1,1)!=0});
    spectrumDisplaySettings.store(settings.pack(),std::memory_order_relaxed);
    stripInstanceProperties(state);
    setSavedParameterState(state);
    parameters.replaceState(state);
    for (int bank = 0; bank < prismfx::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(state.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    setSoloPoint(-1);
    clearHeldPerformanceControls();
    pendingProcessingReset.store(true, std::memory_order_release);
}

juce::AudioProcessorEditor* PrismAudioProcessor::createEditor()
{
    return new PrismAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PrismAudioProcessor();
}
