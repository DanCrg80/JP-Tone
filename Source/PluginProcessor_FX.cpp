#include "PluginProcessor.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    template <size_t N>
    float interpolate (float midi, const std::array<float, N>& midiPoints,
                       const std::array<float, N>& valuePoints)
    {
        const auto clampedMidi = juce::jlimit (midiPoints.front(), midiPoints.back(), midi);
        const auto upper = std::upper_bound (midiPoints.begin(), midiPoints.end(), clampedMidi);
        const auto index = upper == midiPoints.end()
                         ? N - 2
                         : (size_t) std::distance (midiPoints.begin(), upper) - 1;
        const auto t = (clampedMidi - midiPoints[index])
                     / (midiPoints[index + 1] - midiPoints[index]);

        return valuePoints[index] + t * (valuePoints[index + 1] - valuePoints[index]);
    }

    juce::dsp::IIR::Coefficients<float>::Ptr makeShelfCoefficients (double sampleRate,
                                                                    float frequency,
                                                                    float q,
                                                                    float gainDb,
                                                                    bool highShelf)
    {
        if (std::abs (gainDb) < 0.01f)
            return new juce::dsp::IIR::Coefficients<float> (1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);

        const auto safeFrequency = std::clamp (frequency, 10.0f, static_cast<float> (sampleRate * 0.49));
        const auto gain = juce::Decibels::decibelsToGain (gainDb);

        return highShelf
             ? juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, safeFrequency, q, gain)
             : juce::dsp::IIR::Coefficients<float>::makeLowShelf (sampleRate, safeFrequency, q, gain);
    }
}

void ToneProcessor::prepare (const juce::dsp::ProcessSpec& spec, float trebleMidi, float bassMidi)
{
    sampleRate = spec.sampleRate * oversamplingFactor;

    auto oversampledSpec = spec;
    oversampledSpec.sampleRate = sampleRate;
    oversampledSpec.maximumBlockSize = spec.maximumBlockSize * (juce::uint32) oversamplingFactor;

    maxBlockSize = juce::jmax ((size_t) 1, (size_t) spec.maximumBlockSize);
    oversampling.initProcessing (maxBlockSize);
    reset();
    trebleLeft.prepare (oversampledSpec);
    trebleRight.prepare (oversampledSpec);
    bassLeft.prepare (oversampledSpec);
    bassRight.prepare (oversampledSpec);

    currentTrebleMidi = std::numeric_limits<float>::quiet_NaN();
    currentBassMidi = std::numeric_limits<float>::quiet_NaN();
    updateTreble (trebleMidi);
    updateBass (bassMidi);
}

void ToneProcessor::process (juce::AudioBuffer<float>& buffer, float trebleMidi, float bassMidi)
{
    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    if (sampleRate <= 0.0 || numSamples <= 0 || numChannels <= 0)
        return;

    updateTreble (trebleMidi);
    updateBass (bassMidi);

    juce::dsp::AudioBlock<float> fullBlock (buffer.getArrayOfWritePointers(),
                                            (size_t) numChannels, (size_t) numSamples);

    // Oversampler buffers are sized for maxBlockSize, so never exceed it
    for (size_t start = 0; start < (size_t) numSamples; start += maxBlockSize)
    {
        auto block = fullBlock.getSubBlock (start, juce::jmin (maxBlockSize, (size_t) numSamples - start));
        auto oversampledBlock = oversampling.processSamplesUp (juce::dsp::AudioBlock<const float> (block));

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto channelBlock = oversampledBlock.getSingleChannelBlock ((size_t) channel);
            juce::dsp::ProcessContextReplacing<float> context (channelBlock);

            if (channel == 0)
            {
                trebleLeft.process (context);
                bassLeft.process (context);
            }
            else
            {
                trebleRight.process (context);
                bassRight.process (context);
            }
        }

        oversampling.processSamplesDown (block);
    }
}

int ToneProcessor::getLatencySamples() const
{
    return juce::roundToInt (oversampling.getLatencyInSamples());
}

void ToneProcessor::reset()
{
    oversampling.reset();
    trebleLeft.reset();
    trebleRight.reset();
    bassLeft.reset();
    bassRight.reset();
}

ToneProcessor::Settings ToneProcessor::getTrebleSettings (float midi)
{
    static constexpr std::array midiPoints {
        -64.0f, -60.0f, -50.0f, -40.0f, -30.0f, -20.0f, -10.0f, -5.0f, -1.0f,
          0.0f,   1.0f,   5.0f,  10.0f,  20.0f,  30.0f,  40.0f, 50.0f, 60.0f, 63.0f
    };
    static constexpr std::array gainPoints {
        -14.46f, -13.98f, -12.64f, -11.11f, -9.33f, -7.08f, -4.30f, -2.36f, -0.53f,
          0.0f,    0.53f,   2.36f,   4.30f,  7.08f,  9.33f, 11.11f, 12.64f, 13.98f, 14.46f
    };
    static constexpr std::array frequencyPoints {
        2212.0f, 2100.0f, 1973.0f, 1828.0f, 1655.0f, 1442.0f, 1316.0f, 1139.0f, 1050.0f,
        1000.0f, 1050.0f, 1139.0f, 1316.0f, 1442.0f, 1655.0f, 1828.0f, 1973.0f, 2100.0f, 2212.0f
    };
    static constexpr std::array qPoints {
        0.460f, 0.461f, 0.468f, 0.474f, 0.483f, 0.484f, 0.495f, 0.497f, 0.500f,
        0.500f, 0.500f, 0.497f, 0.495f, 0.484f, 0.483f, 0.474f, 0.468f, 0.461f, 0.460f
    };

    return { interpolate (midi, midiPoints, gainPoints),
             interpolate (midi, midiPoints, frequencyPoints),
             interpolate (midi, midiPoints, qPoints) };
}

ToneProcessor::Settings ToneProcessor::getBassSettings (float midi)
{
    static constexpr std::array midiPoints {
        -64.0f, -63.0f, -62.0f, -61.0f, -60.0f, -50.0f, -40.0f, -30.0f,
        -20.0f, -10.0f,  -5.0f,  -1.0f,   0.0f,   1.0f,   5.0f,  10.0f,
         20.0f,  30.0f,  40.0f,  50.0f, 60.0f, 61.0f, 62.0f, 63.0f
    };
    static constexpr std::array gainPoints {
        -46.00f, -35.0f, -29.50f, -26.32f, -23.15f, -13.07f, -8.50f, -5.46f,
         -3.31f,  -1.48f,  -0.72f,  -0.14f,  0.0f,    0.14f,  0.72f,  1.48f,
          3.31f,   5.46f,   8.50f,  13.07f, 23.15f, 26.32f, 29.50f, 35.0f
    };
    static constexpr std::array frequencyPoints {
         32.0f,  58.0f,  80.0f,  96.0f, 113.0f, 206.0f, 271.0f, 314.0f,
        369.0f, 403.0f, 437.0f, 660.0f, 660.0f, 660.0f, 437.0f, 403.0f,
        369.0f, 314.0f, 271.0f, 206.0f, 113.0f,  96.0f,  80.0f,  58.0f
    };
    static constexpr std::array qPoints {
        0.252f, 0.330f, 0.365f, 0.393f, 0.395f, 0.468f, 0.487f, 0.500f,
        0.500f, 0.500f, 0.500f, 0.500f, 0.500f, 0.500f, 0.500f, 0.500f,
        0.500f, 0.500f, 0.487f, 0.468f, 0.395f, 0.393f, 0.365f, 0.330f
    };

    return { interpolate (midi, midiPoints, gainPoints),
             interpolate (midi, midiPoints, frequencyPoints),
             interpolate (midi, midiPoints, qPoints) };
}

ToneProcessor::ResponseCoefficients ToneProcessor::getResponseCoefficients (float trebleMidi,
                                                                            float bassMidi,
                                                                            double sampleRate)
{
    const auto treble = getTrebleSettings (trebleMidi);
    const auto bass = getBassSettings (bassMidi);
    sampleRate *= oversamplingFactor;

    return {
        makeShelfCoefficients (sampleRate, treble.frequency, treble.q, treble.gainDb, true),
        makeShelfCoefficients (sampleRate, bass.frequency, bass.q, bass.gainDb, false)
    };
}

float ToneProcessor::getAutoGain (float trebleMidi, float bassMidi, double sampleRate)
{
    constexpr int numPoints = 96;
    constexpr float minFrequency = 20.0f;
    constexpr float maxFrequency = 20000.0f;

    const auto coefficients = getResponseCoefficients (trebleMidi, bassMidi, sampleRate);
    const auto oversampledRate = sampleRate * oversamplingFactor;
    double power = 0.0;

    for (int i = 0; i < numPoints; ++i)
    {
        const auto frequency = minFrequency * std::pow (maxFrequency / minFrequency,
                                                        (float) i / (float) (numPoints - 1));
        const auto magnitude = coefficients.treble->getMagnitudeForFrequency (frequency, oversampledRate)
                             * coefficients.bass->getMagnitudeForFrequency (frequency, oversampledRate);
        power += magnitude * magnitude;
    }

    return (float) (1.0 / std::sqrt (juce::jmax (1.0e-6, power / numPoints)));
}

void ToneProcessor::updateTreble (float midi)
{
    if (std::abs (midi - currentTrebleMidi) < 0.0001f)
        return;

    currentTrebleMidi = midi;
    updateTrebleCoefficients (getTrebleSettings (midi));
}

void ToneProcessor::updateBass (float midi)
{
    if (std::abs (midi - currentBassMidi) < 0.0001f)
        return;

    currentBassMidi = midi;
    updateBassCoefficients (getBassSettings (midi));
}

void ToneProcessor::updateTrebleCoefficients (const Settings& settings)
{
    if (sampleRate <= 0.0)
        return;

    const auto coefficients = makeShelfCoefficients (sampleRate, settings.frequency, settings.q,
                                                     settings.gainDb, true);
    trebleLeft.coefficients = coefficients;
    trebleRight.coefficients = coefficients;
}

void ToneProcessor::updateBassCoefficients (const Settings& settings)
{
    if (sampleRate <= 0.0)
        return;

    const auto coefficients = makeShelfCoefficients (sampleRate, settings.frequency, settings.q,
                                                     settings.gainDb, false);
    bassLeft.coefficients = coefficients;
    bassRight.coefficients = coefficients;
}

// Called from the Constructor from PluginProcessor.cpp 
// to bind FX-specific APVTS parameter pointers (e.g., pMix = apvts.getRawParameterValue ("mix");)
void PluginProcessor::initFxParameters()
{
    pTreble = apvts.getRawParameterValue ("treble");
    pBass = apvts.getRawParameterValue ("bass");
    pAutoGain = apvts.getRawParameterValue ("autoGain");
}

void PluginProcessor::addFxParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto pid = [] (const juce::String& id) { return juce::ParameterID { id, 1 }; };
    layout.add (std::make_unique<juce::AudioParameterInt> (pid ("treble"), "Treble", -64, 63, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (pid ("bass"), "Bass", -64, 63, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (pid ("autoGain"), "Auto Gain", false));
}

// =============================================================================
// FX LIFECYCLE: PREPARE & RESET (Pass-Through Template)
// =============================================================================
void PluginProcessor::prepareFx (double sampleRate, int samplesPerBlock)
{
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    toneProcessor.prepare (spec, pTreble->load(), pBass->load());
    autoGainTreble = autoGainBass = std::numeric_limits<float>::quiet_NaN();
    autoGainSmoothed.reset (sampleRate, 0.02);
    autoGainSmoothed.setCurrentAndTargetValue (1.0f);
    setLatencySamples (toneProcessor.getLatencySamples());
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
    const auto treble = pTreble->load();
    const auto bass = pBass->load();
    toneProcessor.process (buf, treble, bass);

    if (pAutoGain->load() > 0.5f)
    {
        if (! (std::abs (treble - autoGainTreble) < 0.0001f && std::abs (bass - autoGainBass) < 0.0001f))
        {
            autoGainTreble = treble;
            autoGainBass = bass;
            autoGainTarget = ToneProcessor::getAutoGain (treble, bass, sr);
        }
    }
    else
    {
        autoGainTarget = 1.0f;
        autoGainTreble = autoGainBass = std::numeric_limits<float>::quiet_NaN();
    }

    autoGainSmoothed.setTargetValue (autoGainTarget);

    if (! autoGainSmoothed.isSmoothing() && autoGainTarget == 1.0f)
        return;

    const auto numChannels = juce::jmin (2, buf.getNumChannels());
    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        const auto gain = autoGainSmoothed.getNextValue();
        for (int c = 0; c < numChannels; ++c)
            buf.getWritePointer (c)[i] *= gain;
    }
}