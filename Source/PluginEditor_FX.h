#pragma once
#include "Style.h"
#include <juce_audio_processors/juce_audio_processors.h>

class PluginEditorFX : public juce::Component
{
public:
    explicit PluginEditorFX (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    juce::Slider trebleSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Slider bassSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<SA> trebleAttachment, bassAttachment;
};