#pragma once

#include <juce_dsp/juce_dsp.h>
#include <limits>

class ToneProcessor
{
public:
    struct ResponseCoefficients
    {
        juce::dsp::IIR::Coefficients<float>::Ptr treble;
        juce::dsp::IIR::Coefficients<float>::Ptr bass;
    };

    void prepare (const juce::dsp::ProcessSpec& spec, float trebleMidi, float bassMidi);
    void process (juce::AudioBuffer<float>& buffer, float trebleMidi, float bassMidi);
    void reset();
    int getLatencySamples() const;
    static constexpr int oversamplingFactor = 2;
    // Linear gain that offsets the average (equal energy per octave) level change of the tone curve
    static float getAutoGain (float trebleMidi, float bassMidi, double sampleRate);
    static ResponseCoefficients getResponseCoefficients (float trebleMidi, float bassMidi,
                                                          double sampleRate);

private:
    struct Settings
    {
        float gainDb;
        float frequency;
        float q;
    };

    static Settings getTrebleSettings (float midi);
    static Settings getBassSettings (float midi);

    void updateTreble (float midi);
    void updateBass (float midi);
    void updateTrebleCoefficients (const Settings&);
    void updateBassCoefficients (const Settings&);

    double sampleRate = 0.0;
    float currentTrebleMidi = std::numeric_limits<float>::quiet_NaN();
    float currentBassMidi = std::numeric_limits<float>::quiet_NaN();

    size_t maxBlockSize = 0;

    // 2x Oversampling (half-band polyphase IIR up/down, filters run at 2x rate)
    juce::dsp::Oversampling<float> oversampling {
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true
    };

    juce::dsp::IIR::Filter<float> trebleLeft, trebleRight, bassLeft, bassRight;
};