#pragma once
#include "Style.h"
#include <juce_audio_processors/juce_audio_processors.h>

class PluginProcessor;

class PluginEditorFX : public juce::Component
                     , private juce::Timer
{
public:
    explicit PluginEditorFX (PluginProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override { repaint(); }

    PluginProcessor& processor;
    juce::Slider trebleSlider { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };
    juce::Slider bassSlider { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };
    juce::Label bassValue, trebleValue;
    juce::Label bassLabel { {}, "Bass" }, trebleLabel { {}, "Treble" };
    std::unique_ptr<SA> trebleAttachment, bassAttachment;
};