#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;

// =============================================================================
// APVTS PARAMETER LAYOUT
// =============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [] (const juce::String& id) { return juce::ParameterID { id, 1 }; };

    // -------------------------------------------------------------------------
    // 1. Universal Input / Output Gains & Bypass
    // -------------------------------------------------------------------------
    // Linear gain (default 1.0 = 0.00 dB, maximum set by maxInputOutputGainDb), displayed & parsed in dB
    const auto maxLinearGain = juce::Decibels::decibelsToGain (maxInputOutputGainDb);
    auto dbText = [] (float v, int)
    {
        return v <= 0.0001f ? juce::String ("-inf dB")
                            : juce::String (juce::Decibels::gainToDecibels (v), 2) + " dB";
    };
    auto dbFromText = [maxLinearGain] (const juce::String& t)
    {
        const auto s = t.trim();
        if (s.startsWithIgnoreCase ("-inf"))
            return 0.f;
        return juce::jlimit (0.f, maxLinearGain, juce::Decibels::decibelsToGain (s.getFloatValue(), -80.f));
    };

    auto gainAttr = juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction (dbText)
                        .withValueFromStringFunction (dbFromText);

    auto gainRange = juce::NormalisableRange<float> (0.f, maxLinearGain, 0.001f);
    gainRange.setSkewForCentre (1.f);
    l.add (std::make_unique<APF> (pid ("inGain"),  "Input Gain",  gainRange, 1.f, gainAttr));
    l.add (std::make_unique<APF> (pid ("outGain"), "Output Gain", gainRange, 1.f, gainAttr));
    l.add (std::make_unique<APB> (pid ("bypass"),  "Bypass", false));

    // -------------------------------------------------------------------------
    // 2. FX-Specific Parameters (Implemented in PluginProcessor_FX.cpp)
    // -------------------------------------------------------------------------
    addFxParameters (l);

    return l;
}

// =============================================================================
// CONSTRUCTOR (Bus setup, APVTS initialization & lock-free pointer caching)
// =============================================================================
PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    // -------------------------------------------------------------------------
    // 1. Cache Universal Parameter Pointers (Input, Output & Bypass)
    // -------------------------------------------------------------------------
    pIn     = apvts.getRawParameterValue ("inGain");
    pOut    = apvts.getRawParameterValue ("outGain");
    pBypass = apvts.getRawParameterValue ("bypass");

    // -------------------------------------------------------------------------
    // 2. Bind FX-Specific Parameter Pointers (Implemented in PluginProcessor_FX.cpp)
    // -------------------------------------------------------------------------
    initFxParameters();
}

// =============================================================================
// PREPARE TO PLAY (Store sample rate, report default PDC & initialize FX)
// =============================================================================
void PluginProcessor::prepareToPlay (double rate, int samplesPerBlock)
{
    sr = rate > 0.0 ? rate : 44100.0;

    // Latency is reported by prepareFx; resetting it to 0 here would make hosts
    // like Cubase see a latency change on every prepare and restart in a loop
    prepareFx (sr, samplesPerBlock);
}


// =============================================================================
// RELEASE RESOURCES (Reset FX state when playback stops)
// =============================================================================
void PluginProcessor::releaseResources()
{
    resetFx();
}

// Supports symmetrical Mono (1->1) and Stereo (2->2) main bus layouts
bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == l.getMainInputChannelSet()
        && (l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono());
}

// =============================================================================
// REAL-TIME AUDIO PROCESSING (Generic Wrapper: Input -> FX Engine -> Output)
// =============================================================================
void PluginProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    // Prevent CPU slowdowns caused by subnormal floating-point numbers on silence/tails
    juce::ScopedNoDenormals nd;

    const int n  = buf.getNumSamples();
    const int ch = juce::jmin (2, buf.getNumChannels());

    // Bail out early if the host passes an empty buffer, unsupported channel count, or bypass
    if (n <= 0 || ch <= 0 || pBypass->load() > 0.5f)
        return;

    // Read linear gain values directly from APVTS (range 0.0 .. +18.00 dB, where 1.0 = 0.00 dB)
    const float inGain  = pIn->load();
    const float outGain = pOut->load();

    // =========================================================================
    // 1. INPUT STAGE: Apply input gain and measure post-input peaks
    // =========================================================================
    float maxIn = 0.f;

    for (int c = 0; c < ch; ++c)
    {
        auto* data = buf.getWritePointer (c);
        float chInPeak = 0.f;

        for (int i = 0; i < n; ++i)
        {
            const float inSample = data[i] * inGain;
            data[i] = inSample;

            const float absIn = std::abs (inSample);
            if (absIn > chInPeak)
                chInPeak = absIn;
        }

        inPeak[c].store (juce::jmax (inPeak[c].load(), chInPeak));
        if (chInPeak >= 1.0f)
            inClipped.store (true);

        maxIn = juce::jmax (maxIn, chInPeak);
    }

    // =========================================================================
    // 2. EFFECT STAGE: Run external FX DSP in-place on 'buf'
    //    (Handles host transport, FX parameters, and stereo/mono processing)
    // =========================================================================
    processFx (buf);

    // =========================================================================
    // 3. OUTPUT STAGE: Apply output gain and measure final output peaks
    // =========================================================================
    float maxOut = 0.f;

    for (int c = 0; c < ch; ++c)
    {
        auto* data = buf.getWritePointer (c);
        float chOutPeak = 0.f;

        for (int i = 0; i < n; ++i)
        {
            const float outSample = data[i] * outGain;
            data[i] = outSample;

            const float absOut = std::abs (outSample);
            if (absOut > chOutPeak)
                chOutPeak = absOut;
        }

        outPeak[c].store (juce::jmax (outPeak[c].load(), chOutPeak));
        if (chOutPeak >= 1.0f)
            outClipped.store (true);

        maxOut = juce::jmax (maxOut, chOutPeak);
    }

    // Keep the unused right-channel meter empty when running on a mono track
    if (ch == 1)
    {
        inPeak[1].store (0.f);
        outPeak[1].store (0.f);
    }

    // Publish instantaneous block levels
    inLevel.store (maxIn);
    outLevel.store (maxOut);
}

// =============================================================================
// EDITOR FACTORY & DAW SESSION STATE SERIALIZATION
// =============================================================================
juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

// Saves APVTS parameters alongside active preset metadata into the DAW project chunk
void PluginProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto st = apvts.copyState();
    st.setProperty ("PRESET_NAME", presetName, nullptr);
    st.setProperty ("PRESET_FILE", presetFile, nullptr);

    if (auto xml = st.createXml())
        copyXmlToBinary (*xml, d);
}

// Restores APVTS parameters and active preset metadata from the DAW project chunk
void PluginProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto st = juce::ValueTree::fromXml (*xml);
            presetName = st.getProperty ("PRESET_NAME", "Default Preset").toString();
            presetFile = st.getProperty ("PRESET_FILE", "").toString();
            apvts.replaceState (st);
        }
    }
}

// =============================================================================
// PLUG-IN ENTRY POINT
// =============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}