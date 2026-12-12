#include "PluginEditor_FX.h"
#include "PluginProcessor.h"

#include <array>
#include <cmath>

namespace
{
    constexpr int gap = 6;
    constexpr int toneHeight = 132;

    void configureKnobValueLabel (juce::Label& valueLabel, juce::Slider& slider)
    {
        valueLabel.setComponentID ("value");
        valueLabel.setJustificationType (juce::Justification::centred);
        valueLabel.setFont (pluginStyle::LookAndFeel::knobValueFont());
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
        constexpr float dbFloor = -96.0f;
        constexpr float minDb = -24.0f;
        constexpr float maxDb = 24.0f;
        constexpr float tickStep = 6.0f;
        const auto bassColour = pluginStyle::C (170, 120, 255);
        const auto trebleColour = pluginStyle::C (111, 157, 255);

        struct FrequencyTick { float frequency; const char* label; };
        constexpr FrequencyTick frequencyTicks[] {
            { 20.0f, "20" }, { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" },
            { 500.0f, "500" }, { 1000.0f, "1K" }, { 2000.0f, "2K" }, { 5000.0f, "5K" },
            { 10000.0f, "10K" }, { 20000.0f, "20K" }
        };
        constexpr int numTicks = (int) std::size (frequencyTicks);

        // Ticks are evenly spaced; frequencies are interpolated logarithmically between neighbours
        const auto proportionToFrequency = [&] (float proportion)
        {
            const auto position = juce::jlimit (0.0f, 1.0f, proportion) * (float) (numTicks - 1);
            const auto index = juce::jmin ((int) position, numTicks - 2);
            const auto lower = frequencyTicks[index].frequency;
            const auto upper = frequencyTicks[index + 1].frequency;
            return lower * std::pow (upper / lower, position - (float) index);
        };

        sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        const auto coefficients = ToneProcessor::getResponseCoefficients (trebleMidi, bassMidi, sampleRate);

        std::array<float, numPoints> responseDb {}, bassResponseDb {}, trebleResponseDb {};

        for (int i = 0; i < numPoints; ++i)
        {
            const auto proportion = (float) i / (float) (numPoints - 1);
            const auto frequency = proportionToFrequency (proportion);
            const auto trebleMagnitude = coefficients.treble->getMagnitudeForFrequency (frequency, sampleRate);
            const auto bassMagnitude = coefficients.bass->getMagnitudeForFrequency (frequency, sampleRate);
            const auto index = (size_t) i;
            bassResponseDb[index] = juce::Decibels::gainToDecibels ((float) bassMagnitude, dbFloor);
            trebleResponseDb[index] = juce::Decibels::gainToDecibels ((float) trebleMagnitude, dbFloor);
            responseDb[index] = juce::Decibels::gainToDecibels (
                (float) (trebleMagnitude * bassMagnitude), dbFloor);
        }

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

        g.setFont (pluginStyle::LookAndFeel::graphScaleFont());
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

        for (int i = 0; i < numTicks; ++i)
        {
            const auto x = plot.getX() + (float) i / (float) (numTicks - 1) * plot.getWidth();
            g.setColour (pluginStyle::kLine);
            g.drawLine (x, plot.getY(), x, plot.getBottom(), 0.7f);
            g.setColour (pluginStyle::kDim);
            const auto labelX = juce::jlimit (frequencyLabels.getX(),
                                              frequencyLabels.getRight() - 34.0f, x - 17.0f);
            g.drawText (frequencyTicks[i].label, (int) labelX, (int) frequencyLabels.getY(), 34, 12,
                        juce::Justification::centred, false);
        }

        const auto zeroY = dbToY (0.0f);
        const auto makeResponsePath = [&] (const auto& values, bool fillToZero)
        {
            juce::Path path;
            for (int i = 0; i < numPoints; ++i)
            {
                const auto x = plot.getX() + (float) i / (float) (numPoints - 1) * plot.getWidth();
                const auto y = dbToY (juce::jlimit (minDb, maxDb, values[(size_t) i]));
                if (i == 0)
                {
                    if (fillToZero)
                    {
                        path.startNewSubPath (x, zeroY);
                        path.lineTo (x, y);
                    }
                    else
                    {
                        path.startNewSubPath (x, y);
                    }
                }
                else
                {
                    path.lineTo (x, y);
                }
            }
            if (fillToZero)
            {
                path.lineTo (plot.getRight(), zeroY);
                path.closeSubPath();
            }
            return path;
        };

        const auto responsePath = makeResponsePath (responseDb, false);
        const auto bassPath = makeResponsePath (bassResponseDb, false);
        const auto bassFill = makeResponsePath (bassResponseDb, true);
        const auto treblePath = makeResponsePath (trebleResponseDb, false);
        const auto trebleFill = makeResponsePath (trebleResponseDb, true);
        const auto responseFill = makeResponsePath (responseDb, true);
        g.setColour (pluginStyle::kAccent.withAlpha (0.10f));
        g.fillPath (responseFill);
        g.setColour (bassColour.withAlpha (0.16f));
        g.fillPath (bassFill);
        g.setColour (trebleColour.withAlpha (0.16f));
        g.fillPath (trebleFill);
        g.setColour (bassColour);
        g.strokePath (bassPath, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        g.setColour (trebleColour);
        g.strokePath (treblePath, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        g.setColour (pluginStyle::kAccent);
        g.strokePath (responsePath, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));
    }
}

void PluginEditorFX::SwitchToggle::paintButton (juce::Graphics& g, bool, bool)
{
    const bool on = getToggleState();
    const auto r = getLocalBounds().toFloat();
    const auto track = juce::Rectangle<float> (34.0f, 16.0f).withCentre (r.getCentre());
    const auto thumbD = track.getHeight() - 4.0f;
    const auto textArea = r.withSizeKeepingCentre (r.getWidth(), 16.0f);

    g.setFont (pluginStyle::LookAndFeel::knobLabelFont());
    g.setColour (on ? pluginStyle::kDim : pluginStyle::kText);
    g.drawFittedText ("Off", textArea.withRight (track.getX() - 6.0f).toNearestInt(),
                      juce::Justification::centredRight, 1);
    g.setColour (on ? pluginStyle::kText : pluginStyle::kDim);
    g.drawFittedText ("On", textArea.withLeft (track.getRight() + 6.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1);

    g.setColour (on ? pluginStyle::kAccent : pluginStyle::kLine);
    g.fillRoundedRectangle (track, track.getHeight() * 0.5f);
    g.setColour (pluginStyle::kText);
    g.fillEllipse (on ? track.getRight() - 2.0f - thumbD : track.getX() + 2.0f,
                   track.getY() + 2.0f, thumbD, thumbD);
}

PluginEditorFX::PluginEditorFX (PluginProcessor& p) : processor (p)
{
    for (auto* slider : { &trebleSlider, &bassSlider })
    {
        slider->setRange (-64.0, 63.0, 1.0);
        slider->setDoubleClickReturnValue (true, 0.0);
        slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*slider);
    }

    trebleAttachment = std::make_unique<SA> (p.apvts, "treble", trebleSlider);
    bassAttachment = std::make_unique<SA> (p.apvts, "bass", bassSlider);

    configureKnobValueLabel (bassValue, bassSlider);
    configureKnobValueLabel (trebleValue, trebleSlider);
    for (auto* label : { &bassLabel, &trebleLabel, &autoGainLabel })
    {
        label->setComponentID ("knob-label");
        label->setJustificationType (juce::Justification::centred);
        label->setFont (pluginStyle::LookAndFeel::knobLabelFont());
        label->setColour (juce::Label::textColourId, pluginStyle::kDim);
    }

    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.apvts, "autoGain", autoGainSwitch);
    addAndMakeVisible (autoGainSwitch);

    for (auto* label : { &bassValue, &trebleValue, &bassLabel, &trebleLabel, &autoGainLabel })
        addAndMakeVisible (*label);

    startTimerHz (30);
}

bool PluginEditorFX::getHoverReadout (const juce::Component* hovered, juce::String& name, juce::String& value)
{
    const auto under = [hovered] (const juce::Component& component)
    {
        return hovered == &component || component.isParentOf (hovered);
    };

    const auto knobReadout = [&] (juce::Slider& slider, const juce::Label& valueLabel,
                                  const juce::Label& titleLabel)
    {
        if (! (under (slider) || under (valueLabel) || under (titleLabel)))
            return false;

        name = titleLabel.getText();
        value = slider.getTextFromValue (slider.getValue());
        return true;
    };

    if (knobReadout (bassSlider, bassValue, bassLabel)
        || knobReadout (trebleSlider, trebleValue, trebleLabel))
        return true;

    if (under (autoGainSwitch) || under (autoGainLabel))
    {
        name = autoGainLabel.getText();
        value = autoGainSwitch.getToggleState() ? "on" : "off";
        return true;
    }

    return false;
}

void PluginEditorFX::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    const int graphHeight = area.getHeight() - toneHeight - gap;

    const auto graphArea = area.removeFromTop (graphHeight);
    pluginStyle::card (g, graphArea, "");
    drawEqResponse (g, graphArea, (float) trebleSlider.getValue(),
                    (float) bassSlider.getValue(), processor.getSampleRate());
    area.removeFromTop (gap);
    pluginStyle::card (g, area, "");

    g.setColour (pluginStyle::kText);
    g.setFont (juce::Font (juce::FontOptions ("Avenir", "Light", 18.0f)));
    g.drawText ("GRAPH", graphArea.getX(), graphArea.getY() + 8, graphArea.getWidth(), 20,
                juce::Justification::centred, false);
    g.drawText ("TONE", area.getX(), area.getY() + 8, area.getWidth(), 20,
                juce::Justification::centred, false);
}

void PluginEditorFX::resized()
{
    auto area = getLocalBounds();
    const int graphHeight = area.getHeight() - toneHeight - gap;
    area.removeFromTop (graphHeight + gap);
    const auto toneArea = area;
    constexpr int knobWidth = 72;
    constexpr int knobHeight = 74;
    constexpr float outerControlCenterOffset = 150.0f;
    const auto knobY = toneArea.getBottom() - knobHeight - 2;
    const auto centerSpacing = (toneArea.getWidth() + 2.0f * outerControlCenterOffset) / 3.0f;
    const auto bassX = juce::roundToInt (-outerControlCenterOffset + centerSpacing - knobWidth * 0.5f);
    const auto trebleX = juce::roundToInt (-outerControlCenterOffset + 2.0f * centerSpacing - knobWidth * 0.5f);
    const auto bassBounds = juce::Rectangle<int> (
        toneArea.getX() + bassX, knobY, knobWidth, knobHeight);
    const auto trebleBounds = juce::Rectangle<int> (
        toneArea.getX() + trebleX, knobY, knobWidth, knobHeight);

    const auto autoGainCentreX = (bassBounds.getCentreX() + trebleBounds.getCentreX()) / 2;
    constexpr int knobSliderHeight = knobHeight - 18;
    constexpr int autoGainSwitchHeight = 26;
    const auto knobCentreY = bassBounds.getY() + knobSliderHeight / 2;
    const auto autoGainSwitchY = knobCentreY - autoGainSwitchHeight / 2;
    autoGainLabel.setBounds (autoGainCentreX - 50, autoGainSwitchY - 19, 100, 18);
    autoGainSwitch.setBounds (autoGainCentreX - 50, autoGainSwitchY, 100, autoGainSwitchHeight);

    bassSlider.setBounds (bassBounds.withTrimmedBottom (18));
    bassValue.setBounds (bassBounds.getX(), bassBounds.getBottom() - 18, bassBounds.getWidth(), 18);
    bassLabel.setBounds (bassBounds.getX() - 10, bassBounds.getY() - 21, bassBounds.getWidth() + 20, 18);
    trebleSlider.setBounds (trebleBounds.withTrimmedBottom (18));
    trebleValue.setBounds (trebleBounds.getX(), trebleBounds.getBottom() - 18, trebleBounds.getWidth(), 18);
    trebleLabel.setBounds (trebleBounds.getX() - 10, trebleBounds.getY() - 21, trebleBounds.getWidth() + 20, 18);
}