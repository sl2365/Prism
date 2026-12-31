cmake_minimum_required(VERSION 3.25)
project(Prism VERSION 1.24.2 LANGUAGES C CXX)

set(JUCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../_Tools/JUCE/_9.0.4")
if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE 9.0.4 not found at: ${JUCE_DIR}")
endif()
add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")

juce_add_plugin(Prism
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "sl23"
    BUNDLE_ID "com.sl23.prism"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST FALSE
    PLUGIN_MANUFACTURER_CODE sl23
    PLUGIN_CODE prsm
    FORMATS VST3
    VST3_CATEGORIES Fx EQ
    PRODUCT_NAME "Prism")

set(ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/logo.png")
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.png")
    list(APPEND ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.png")
    target_compile_definitions(Prism PRIVATE DCA_HAS_BACKGROUND_PNG=1)
elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.jpg")
    list(APPEND ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.jpg")
    target_compile_definitions(Prism PRIVATE DCA_HAS_BACKGROUND_JPG=1)
endif()
juce_add_binary_data(PrismResources SOURCES ${ARTWORK_SOURCES})

juce_generate_juce_header(Prism)
target_sources(Prism PRIVATE
    PluginProcessor.cpp PluginProcessor.h PresetStateCompatibility.h PrismEQ.h PrismKillBands.h PrismKillRangeEdit.h PrismDynamicEQ.h PrismTransientEQ.h PrismAutoGain.h PrismBandSolo.h PrismEQGraph.h PrismDisplayLayout.h PrismEQPointPanel.h PrismDetentedSlider.h CentreDetent.h PrismSteppedComboBox.h PrismParameterDragLabel.h PrismPianoKeyboard.h PrismSpectrum.h
    PluginEditor.cpp PluginEditor.h MidiLearnIcon.h InterfaceStateLogic.h SharedHeaderLayout.h
    ThemePalette.h SharedThemeStore.h ThemeBackdrop.h ComponentThemeEditor.h
    PrismSequencer.h PrismEnvelope.h SequencerTrigger.h SmoothKnobTravel.h SortedChoiceAttachment.h CompactRadioStyle.h SequencerTargetOwnership.h)
target_compile_features(Prism PRIVATE cxx_std_17)
target_compile_definitions(Prism PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Prism PRIVATE juce::juce_audio_utils PrismResources
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags
           juce::juce_recommended_lto_flags)
