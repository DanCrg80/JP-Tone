#include "PluginEditor_FX.h"

PluginEditorFX::PluginEditorFX (juce::AudioProcessorValueTreeState& apvts)
{
    for (auto* slider : { &trebleSlider, &bassSlider })
    {
        slider->setRange (0.0, 127.0, 1.0);
        slider->setDoubleClickReturnValue (true, 64.0);
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
        addAndMakeVisible (*slider);
    }

    trebleAttachment = std::make_unique<SA> (apvts, "treble", trebleSlider);
    bassAttachment = std::make_unique<SA> (apvts, "bass", bassSlider);
}

void PluginEditorFX::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    constexpr int gap = 8;
    const int rowHeight = (area.getHeight() - 2 * gap) / 3;

    pluginStyle::card (g, area.removeFromTop (rowHeight), "TREBLE");
    area.removeFromTop (gap);
    pluginStyle::card (g, area.removeFromTop (rowHeight), "SCOPE");
    area.removeFromTop (gap);
    pluginStyle::card (g, area, "BASS");
}

void PluginEditorFX::resized()
{
    auto area = getLocalBounds();
    constexpr int gap = 8;
    const int rowHeight = (area.getHeight() - 2 * gap) / 3;
    const auto trebleArea = area.removeFromTop (rowHeight);
    area.removeFromTop (gap + rowHeight + gap);
    const auto bassArea = area;

    trebleSlider.setBounds (trebleArea.getX() + 16, trebleArea.getY() + 44,
                            trebleArea.getWidth() - 32, 32);
    bassSlider.setBounds (bassArea.getX() + 16, bassArea.getY() + 44,
                          bassArea.getWidth() - 32, 32);
}