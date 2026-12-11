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
    bool getHoverReadout (const juce::Component*, juce::String& name, juce::String& value);

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override { repaint(); }

    // Off | switch | On toggle bound to a bool parameter
    struct SwitchToggle : juce::ToggleButton
    {
        void paintButton (juce::Graphics&, bool, bool) override;
    };

    PluginProcessor& processor;
    SwitchToggle autoGainSwitch;
    juce::Label autoGainLabel { {}, "Auto Gain" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAttachment;
    juce::Slider trebleSlider { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };
    juce::Slider bassSlider { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };
    juce::Label bassValue, trebleValue;
    juce::Label bassLabel { {}, "Bass" }, trebleLabel { {}, "Treble" };
    std::unique_ptr<SA> trebleAttachment, bassAttachment;
};