#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor_FX.h"

// =============================================================================
// GENERIC FX AUDIO PROCESSOR (Base Wrapper, APVTS Parameters & State Persistence)
// =============================================================================
class PluginProcessor : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override = default;

    // =========================================================================
    // 1. AUDIO LIFECYCLE & PROCESSING
    // =========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // =========================================================================
    // 2. EDITOR, METADATA & DAW STATE SERIALIZATION
    // =========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return JucePlugin_Name; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 0.0; }

    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // =========================================================================
    // 3. PARAMETERS & PRESET MANAGEMENT STATE (Shared with UI / PresetBar)
    // =========================================================================
    static constexpr float maxInputOutputGainDb = 18.0f;

    juce::AudioProcessorValueTreeState apvts;
    juce::String presetName { "Default Preset" }, presetFile;   // Active user preset path ("" = embedded factory preset)

    // Platform-specific default directory for user preset files
    static juce::File defaultUserFolder()
    {
       #if JUCE_WINDOWS
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile (JucePlugin_Manufacturer)
                   .getChildFile (JucePlugin_Name);
       #elif JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                   .getChildFile ("Library/Audio/Presets")
                   .getChildFile (JucePlugin_Manufacturer)
                   .getChildFile (JucePlugin_Name);
       #else
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                   .getChildFile (".local/share")
                   .getChildFile (JucePlugin_Manufacturer)
                   .getChildFile (JucePlugin_Name);
       #endif
    }
    juce::File presetFolder { defaultUserFolder() };

    // =========================================================================
    // 4. REAL-TIME UI TELEMETRY (Written on audio thread, read by 30 Hz UI timer)
    // =========================================================================
    std::atomic<float> inLevel { 0.f }, outLevel { 0.f };
    std::atomic<float> inPeak[2] { { 0.f }, { 0.f } }, outPeak[2] { { 0.f }, { 0.f } };  // Per-channel peak hold since last UI frame
    std::atomic<bool> inClipped { false }, outClipped { false };                          // Latched >= 0 dB clip flags

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static void addFxParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

    // =========================================================================
    // 5. GENERIC FX ENGINE & LIFECYCLE HOOKS (Implemented in PluginProcessor_FX.cpp)
    // =========================================================================
    double sr = 44100.0;

    void initFxParameters();
    void prepareFx (double sampleRate, int samplesPerBlock);
    void resetFx();
    void processFx (juce::AudioBuffer<float>& buf);

    // =========================================================================
    // 6. UNIVERSAL LOCK-FREE PARAMETER POINTERS (Input, Output & Bypass)
    // =========================================================================
    std::atomic<float> *pIn     = nullptr,
                       *pOut    = nullptr,
                       *pBypass = nullptr,
                       *pTreble = nullptr,
                       *pBass   = nullptr,
                       *pAutoGain = nullptr;

    // Auto Gain: compensation for the tone shelves, smoothed per block
    juce::SmoothedValue<float> autoGainSmoothed;
    float autoGainTreble = std::numeric_limits<float>::quiet_NaN();
    float autoGainBass   = std::numeric_limits<float>::quiet_NaN();
    float autoGainTarget = 1.0f;

    ToneProcessor toneProcessor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};