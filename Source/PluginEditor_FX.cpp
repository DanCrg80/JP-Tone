#include "PluginEditor_FX.h"
#include "PluginProcessor.h"

#include <array>
#include <cmath>

namespace
{
    void configureKnobValueLabel (juce::Label& valueLabel, juce::Slider& slider)
    {
        valueLabel.setComponentID ("value");
        valueLabel.setJustificationType (juce::Justification::centred);
        valueLabel.setFont (pluginStyle::LookAndFeel::valueFont());
        valueLabel.setColour (juce::Label::textColourId, pluginStyle::kText);
        valueLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        valueLabel.setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        valueLabel.setColour (juce::Label::textWhenEditingColourId, pluginStyle::kText);
        valueLabel.setColour (juce::Label::backgroundWhenEditingColourId, pluginStyle::kPlot);
        valueLabel.setColour (juce::Label::outlineWhenEditingColourId, pluginStyle::kAccent);
        valueLabel.setColour (juce::TextEditor::textColourId, pluginStyle::kText);
        valueLabel.setColour (juce::TextEditor::backgroundColourId, pluginStyle::kPlot);
        valueLabel.setColour (juce::TextEditor::outlineColourId, pluginStyle::kAccent);
        valueLabel.setColour (juce::TextEditor::focusedOutlineColourId, pluginStyle::kAccent);
        valueLabel.setColour (juce::TextEditor::highlightColourId, pluginStyle::kAccent.withAlpha (0.45f));
        valueLabel.setEditable (true, false);
        valueLabel.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
        valueLabel.onEditorShow = [&valueLabel]
        {
            if (auto* editor = valueLabel.getCurrentTextEditor())
                editor->selectAll();
        };
        slider.onValueChange = [&slider, &valueLabel]
        {
            valueLabel.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
        };
        valueLabel.onTextChange = [&slider, &valueLabel]
        {
            slider.setValue (slider.getValueFromText (valueLabel.getText()), juce::sendNotificationSync);
            valueLabel.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
        };
    }

    void drawEqResponse (juce::Graphics& g, juce::Rectangle<int> scopeArea,
                         float trebleMidi, float bassMidi, double sampleRate)
    {
        constexpr int numPoints = 128;
        constexpr float minFrequency = 20.0f;
        constexpr float maxFrequency = 20000.0f;
        constexpr float dbFloor = -96.0f;

        sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        const auto coefficients = ToneProcessor::getResponseCoefficients (trebleMidi, bassMidi, sampleRate);

        std::array<float, numPoints> responseDb {};
        auto minDb = 0.0f;
        auto maxDb = 0.0f;

        for (int i = 0; i < numPoints; ++i)
        {
            const auto proportion = (float) i / (float) (numPoints - 1);
            const auto frequency = minFrequency * std::pow (maxFrequency / minFrequency, proportion);
            const auto magnitude = coefficients.treble->getMagnitudeForFrequency (frequency, sampleRate)
                                 * coefficients.bass->getMagnitudeForFrequency (frequency, sampleRate);
            responseDb[(size_t) i] = juce::Decibels::gainToDecibels ((float) magnitude, dbFloor);
            minDb = juce::jmin (minDb, responseDb[(size_t) i]);
            maxDb = juce::jmax (maxDb, responseDb[(size_t) i]);
        }

        minDb = juce::jmin (-12.0f, std::floor (minDb / 6.0f) * 6.0f);
        maxDb = juce::jmax (12.0f, std::ceil (maxDb / 6.0f) * 6.0f);
        const auto tickStep = maxDb - minDb > 48.0f ? 12.0f : 6.0f;

        auto chartArea = scopeArea.toFloat().withTrimmedTop (30.0f).reduced (12.0f, 4.0f);
        const auto frequencyLabels = chartArea.removeFromBottom (12.0f);
        auto plot = chartArea.withTrimmedLeft (32.0f);

        g.setColour (pluginStyle::kPlot);
        g.fillRoundedRectangle (plot, 4.0f);
        g.setColour (pluginStyle::kLine);
        g.drawRoundedRectangle (plot, 4.0f, 1.0f);

        const auto dbToY = [&] (float db)
        {
            return plot.getBottom() - (db - minDb) / (maxDb - minDb) * plot.getHeight();
        };

        g.setFont (juce::Font (juce::FontOptions (8.5f)));
        for (auto db = minDb; db <= maxDb; db += tickStep)
        {
            const auto y = dbToY (db);
            g.setColour (std::abs (db) < 0.01f ? pluginStyle::kDim : pluginStyle::kLine);
            g.drawLine (plot.getX(), y, plot.getRight(), y, std::abs (db) < 0.01f ? 1.2f : 0.7f);
            g.setColour (pluginStyle::kDim);
            const auto label = db > 0.0f ? "+" + juce::String ((int) db) : juce::String ((int) db);
            g.drawText (label, (int) scopeArea.getX(), (int) (y - 6.0f), 28, 12,
                        juce::Justification::centredRight, false);
        }

        struct FrequencyTick { float frequency; const char* label; };
        constexpr FrequencyTick frequencyTicks[] {
            { 20.0f, "20" }, { 50.0f, "50" }, { 100.0f, "100" },
            { 500.0f, "500" }, { 1000.0f, "1k" }, { 5000.0f, "5k" }, { 20000.0f, "20k" }
        };
        const auto logRange = std::log (maxFrequency / minFrequency);
        for (const auto& tick : frequencyTicks)
        {
            const auto proportion = std::log (tick.frequency / minFrequency) / logRange;
            const auto x = plot.getX() + proportion * plot.getWidth();
            g.setColour (pluginStyle::kLine);
            g.drawLine (x, plot.getY(), x, plot.getBottom(), 0.7f);
            g.setColour (pluginStyle::kDim);
            const auto labelX = juce::jlimit (frequencyLabels.getX(),
                                              frequencyLabels.getRight() - 34.0f, x - 17.0f);
            g.drawText (tick.label, (int) labelX, (int) frequencyLabels.getY(), 34, 12,
                        juce::Justification::centred, false);
        }

        juce::Path responsePath;
        juce::Path responseFill;
        const auto zeroY = dbToY (0.0f);
        for (int i = 0; i < numPoints; ++i)
        {
            const auto x = plot.getX() + (float) i / (float) (numPoints - 1) * plot.getWidth();
            const auto y = dbToY (responseDb[(size_t) i]);
            if (i == 0)
            {
                responsePath.startNewSubPath (x, y);
                responseFill.startNewSubPath (x, zeroY);
                responseFill.lineTo (x, y);
            }
            else
            {
                responsePath.lineTo (x, y);
                responseFill.lineTo (x, y);
            }
        }
        responseFill.lineTo (plot.getRight(), zeroY);
        responseFill.closeSubPath();

        g.setColour (pluginStyle::kAccent.withAlpha (0.10f));
        g.fillPath (responseFill);
        g.setColour (pluginStyle::kAccent);
        g.strokePath (responsePath, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
    }
}

PluginEditorFX::PluginEditorFX (PluginProcessor& p) : processor (p)
{
    for (auto* slider : { &trebleSlider, &bassSlider })
    {
        slider->setRange (0.0, 127.0, 1.0);
        slider->setDoubleClickReturnValue (true, 64.0);
        slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*slider);
    }

    trebleAttachment = std::make_unique<SA> (p.apvts, "treble", trebleSlider);
    bassAttachment = std::make_unique<SA> (p.apvts, "bass", bassSlider);

    configureKnobValueLabel (bassValue, bassSlider);
    configureKnobValueLabel (trebleValue, trebleSlider);
    for (auto* label : { &bassLabel, &trebleLabel })
    {
        label->setJustificationType (juce::Justification::centred);
        label->setFont (juce::Font (juce::FontOptions (12.0f)));
        label->setColour (juce::Label::textColourId, pluginStyle::kDim);
    }

    for (auto* label : { &bassValue, &trebleValue, &bassLabel, &trebleLabel })
        addAndMakeVisible (*label);

    startTimerHz (30);
}

void PluginEditorFX::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    constexpr int gap = 8;
    const int rowHeight = (area.getHeight() - 2 * gap) / 3;

    const auto toneArea = area.removeFromTop (rowHeight);
    pluginStyle::card (g, toneArea, "TONE");

    area.removeFromTop (gap);
    const auto scopeArea = area.removeFromTop (rowHeight);
    pluginStyle::card (g, scopeArea, "GRAPH");
    drawEqResponse (g, scopeArea, (float) trebleSlider.getValue() - 64.0f,
                    (float) bassSlider.getValue() - 64.0f, processor.getSampleRate());
    area.removeFromTop (gap);
    pluginStyle::card (g, area, "AUTO GAIN");
}

void PluginEditorFX::resized()
{
    auto area = getLocalBounds();
    constexpr int gap = 8;
    const int rowHeight = (area.getHeight() - 2 * gap) / 3;
    const auto trebleArea = area.removeFromTop (rowHeight);
    constexpr int knobWidth = 140;
    constexpr int knobHeight = 80;
    const auto knobY = trebleArea.getY() + 30;
    const auto bassBounds = juce::Rectangle<int> (
        trebleArea.getX() + trebleArea.getWidth() / 4 - knobWidth / 2, knobY, knobWidth, knobHeight);
    const auto trebleBounds = juce::Rectangle<int> (
        trebleArea.getX() + 3 * trebleArea.getWidth() / 4 - knobWidth / 2, knobY, knobWidth, knobHeight);

    bassSlider.setBounds (bassBounds.withTrimmedBottom (18));
    bassValue.setBounds (bassBounds.getX(), bassBounds.getBottom() - 18, bassBounds.getWidth(), 18);
    bassLabel.setBounds (bassBounds.getX() - 10, bassBounds.getBottom(), bassBounds.getWidth() + 20, 16);
    trebleSlider.setBounds (trebleBounds.withTrimmedBottom (18));
    trebleValue.setBounds (trebleBounds.getX(), trebleBounds.getBottom() - 18, trebleBounds.getWidth(), 18);
    trebleLabel.setBounds (trebleBounds.getX() - 10, trebleBounds.getBottom(), trebleBounds.getWidth() + 20, 16);
}