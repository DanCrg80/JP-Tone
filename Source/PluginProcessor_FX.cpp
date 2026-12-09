#include "PluginProcessor.h"

// Called from the Constructor from PluginProcessor.cpp 
// to bind FX-specific APVTS parameter pointers (e.g., pMix = apvts.getRawParameterValue ("mix");)
void PluginProcessor::initFxParameters()
{
    pTreble = apvts.getRawParameterValue ("treble");
    pBass = apvts.getRawParameterValue ("bass");
}

void PluginProcessor::addFxParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto pid = [] (const juce::String& id) { return juce::ParameterID { id, 1 }; };
    layout.add (std::make_unique<juce::AudioParameterInt> (pid ("treble"), "Treble", 0, 127, 64));
    layout.add (std::make_unique<juce::AudioParameterInt> (pid ("bass"), "Bass", 0, 127, 64));
}

// =============================================================================
// FX LIFECYCLE: PREPARE & RESET (Pass-Through Template)
// =============================================================================
void PluginProcessor::prepareFx (double sampleRate, int samplesPerBlock)
{
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    toneProcessor.prepare (spec, pTreble->load() - 64.0f, pBass->load() - 64.0f);
}

void PluginProcessor::resetFx()
{
    toneProcessor.reset();
}



// =============================================================================
// FX DSP STAGE (Pass-Through Template: Output = Input)
// =============================================================================
void PluginProcessor::processFx (juce::AudioBuffer<float>& buf)
{
    toneProcessor.process (buf, pTreble->load() - 64.0f, pBass->load() - 64.0f);
}