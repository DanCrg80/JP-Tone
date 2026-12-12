#include "PluginEditor.h"

namespace
{
    juce::Font footerFont() { return juce::Font (juce::FontOptions ("Avenir", "Light", 16.0f)); }
}

juce::Slider* PluginContent::addKnob (const char* id, const char* label, juce::Rectangle<int> b,
                                          const juce::String& suffix, int numDecimals)
{
    // 1. ROTARY SLIDER & APVTS ATTACHMENT (No built-in text box)
    auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox));
    s->setTextValueSuffix (suffix);
    if (numDecimals >= 0)
        s->setNumDecimalPlacesToDisplay (numDecimals);
    s->setBounds (b.withTrimmedBottom (18));
    addAndMakeVisible (s);

    sliderAtt.add (new SA (proc.apvts, id, *s));

    // Double-click resets the knob to the APVTS parameter's default value
    if (auto* par = proc.apvts.getParameter (id))
        s->setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));

    // 2. CLICK-TO-EDIT VALUE LABEL (Below the knob; Enter/Esc)
    auto* vl = valueLabels.add (new juce::Label ({}, {}));
    vl->setComponentID ("value");
    vl->setJustificationType (juce::Justification::centred);
    vl->setFont (pluginStyle::LookAndFeel::knobValueFont());
    vl->setColour (juce::Label::textColourId, pluginStyle::kText);
    vl->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    vl->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    vl->setColour (juce::Label::textWhenEditingColourId, pluginStyle::kText);
    vl->setColour (juce::Label::backgroundWhenEditingColourId, pluginStyle::kPlot);
    vl->setColour (juce::Label::outlineWhenEditingColourId, pluginStyle::kAccent);
    vl->setColour (juce::TextEditor::textColourId, pluginStyle::kText);
    vl->setColour (juce::TextEditor::backgroundColourId, pluginStyle::kPlot);
    vl->setColour (juce::TextEditor::outlineColourId, pluginStyle::kAccent);
    vl->setColour (juce::TextEditor::focusedOutlineColourId, pluginStyle::kAccent);
    vl->setColour (juce::TextEditor::highlightColourId, pluginStyle::kAccent.withAlpha (0.45f));
    vl->setEditable (true, false);                         // Single click starts inline typing
    vl->setBounds (b.getX(), b.getBottom() - 18, b.getWidth(), 18);
    vl->setText (s->getTextFromValue (s->getValue()), juce::dontSendNotification);

    // Select all text immediately when clicking the label to edit
    vl->onEditorShow = [vl]
    {
        if (auto* ed = vl->getCurrentTextEditor())
            ed->selectAll();
    };
    // Keep label text synced when knob is dragged, double-clicked, or automated
    s->onValueChange = [s, vl]
    {
        vl->setText (s->getTextFromValue (s->getValue()), juce::dontSendNotification);
    };
    // Parse typed value, update knob, and re-format label (range clamping + suffix)
    vl->onTextChange = [s, vl]
    {
        s->setValue (s->getValueFromText (vl->getText()), juce::sendNotificationSync);
        vl->setText (s->getTextFromValue (s->getValue()), juce::dontSendNotification);
    };

    addAndMakeVisible (vl);

    // 3. PARAMETER TITLE LABEL
    auto* l = labels.add (new juce::Label ({}, label));
    l->setComponentID ("knob-label");
    l->setFont (pluginStyle::LookAndFeel::knobLabelFont());
    l->setJustificationType (juce::Justification::centred);
    l->setBounds (b.getX() - 10, b.getY() - 21, b.getWidth() + 20, 18);
    addAndMakeVisible (l);

    return s;
}

PluginContent::PluginContent (PluginProcessor& p) : proc (p), fxContent (p)
{
    setLookAndFeel (&lnf);
    setSize (700, 484);

    // 1. UNIVERSAL INPUT & OUTPUT GAIN KNOBS
    addKnob ("inGain",  "Gain",  { 22,  384, 72, 74 });
    addKnob ("outGain", "Gain", { 606, 384, 72, 74 });

    fxContent.setBounds (110, 64, 480, 396);
    addAndMakeVisible (fxContent);

    // 2. HEADER BYPASS TOGGLE
    bypassBtn.setColour (juce::ToggleButton::tickColourId, pluginStyle::kAmber);   // Orange while bypassed
    addAndMakeVisible (bypassBtn);
    bypassBtn.setBounds (618, 14, 70, 28);   // Top-right corner
    bypAtt = std::make_unique<BA> (proc.apvts, "bypass", bypassBtn);

    // Momentary clip reset button; its lit state reflects either clip latch.
    clipBtn.setClickingTogglesState (false);
    clipBtn.setColour (juce::ToggleButton::tickColourId, pluginStyle::kMeterHot);
    clipBtn.setBounds (538, 14, 70, 28);
    clipBtn.onClick = [this]
    {
        proc.inClipped.store (false);
        proc.outClipped.store (false);
        inLin[0] = inLin[1] = 0.f;
        outLin[0] = outLin[1] = 0.f;
        clipBtn.setToggleState (false, juce::dontSendNotification);
        repaint();
    };
    addAndMakeVisible (clipBtn);

    // 3. TOP PRESET BAR
    presetBar.setBounds ((getWidth() - 350) / 2, 14, 350, 28);  // < [ name v ] > [=]
    addAndMakeVisible (presetBar);

    // 4. START UI REFRESH TIMER (30 Hz for meters & parameter sync)
    startTimerHz (30);
}

void PluginContent::resized() {}

// Offset can only go from -Length/2 to +Length/2 (Length 2: -1..1, Length 4: -2..2, Length 32: -16..16)
void PluginContent::timerCallback()
{
    // 1. KNOB VALUE LABELS SYNC (Keep text under knobs updated via automation)
    for (int i = 0; i < knobs.size() && i < valueLabels.size(); ++i)
    {
        if (! valueLabels[i]->isBeingEdited())
        {
            const auto t = knobs[i]->getTextFromValue (knobs[i]->getValue());
            if (valueLabels[i]->getText() != t)
                valueLabels[i]->setText (t, juce::dontSendNotification);
        }
    }

    const bool clipping = proc.inClipped.load() || proc.outClipped.load();
    if (clipBtn.getToggleState() != clipping)
        clipBtn.setToggleState (clipping, juce::dontSendNotification);

    // 2. REAL-TIME METER REPAINT
    repaint();
}

// Draws a stereo peak meter (-60 dB to +18 dB) with a latched clip indicator box above it
static void meter (juce::Graphics& g, juce::Rectangle<int> r, const float* lin, bool clip, juce::Rectangle<int> clipBox)
{
    constexpr float minDb = -60.0f;
    constexpr float maxDb = PluginProcessor::maxInputOutputGainDb;
    constexpr float dbRange = maxDb - minDb;
    const auto f = r.toFloat();

    // 1. CLIP INDICATOR LED
    const auto led = clipBox.toFloat();
    if (clip)
    {
        const auto centre = led.getCentre();
        juce::ColourGradient glow (pluginStyle::kMeterHot, centre,
                                   pluginStyle::kMeterClipBg,
                                   { centre.x, centre.y + led.getHeight() * 0.7f }, true);
        g.setGradientFill (glow);
    }
    else
    {
        g.setColour (pluginStyle::kCardHi);
    }
    g.fillRoundedRectangle (led, 3.f);
    g.setColour (pluginStyle::kCard);
    g.drawRoundedRectangle (led, 3.f, 1.f);

    // 2. STEREO LEVEL BARS (Left / Right vertical stripes with dB gradient)
    const float zeroY = f.getBottom() - f.getHeight() * (0.0f - minDb) / dbRange;
    juce::ColourGradient grad (pluginStyle::kMeter100, f.getX(), f.getY(),
                               pluginStyle::kMeter0, f.getX(), f.getBottom(), false);
    grad.addColour (0.2, pluginStyle::kMeter80);
    grad.addColour (0.6, pluginStyle::kMeter40);

    for (int c = 0; c < 2; ++c)
    {
        // Dark background track for channel 'c'
        const juce::Rectangle<float> s (f.getX() + 1.f + 8.f * (float) c, f.getY(), 6.f, f.getHeight());
        g.setColour (pluginStyle::kPlot);
        g.fillRoundedRectangle (s, 2.f);

        // Convert linear peak amplitude to normalized bar height (-60 .. +18 dB)
        const float db = 20.f * std::log10 (juce::jmax (lin[c], 1.0e-6f));
        const float frac = juce::jlimit (0.f, 1.f, (db - minDb) / dbRange);
        const float h = s.getHeight() * frac;

        if (h > 0.5f)
        {
            g.setGradientFill (grad);
            g.fillRoundedRectangle (s.getX(), s.getBottom() - h, s.getWidth(), h, 2.f);
        }
    }

    // 3. 0 dB MARKERS (One line inside each channel bar)
    g.setColour (pluginStyle::kDim.withAlpha (0.5f));
    for (int c = 0; c < 2; ++c)
    {
        const auto barX = f.getX() + 1.f + 8.f * (float) c;
        g.drawLine (barX + 0.5f, zeroY, barX + 5.5f, zeroY, 1.f);
    }
}

void PluginContent::paint (juce::Graphics& g)
{
    // 1. BACKGROUND & HEADER (Plugin Title, Divider Line)
    g.fillAll (pluginStyle::kBg);

    g.setColour (pluginStyle::kText);
    g.setFont (juce::Font (juce::FontOptions ("Avenir", "Black", 30.0f)));
    g.drawText (juce::String ("JP"), 14, 11, 160, 22, juce::Justification::centredLeft, false); // JP
    g.setFont (juce::Font (juce::FontOptions ("Avenir", "Black", 33.0f)));
    g.drawText (juce::String ("tone"), 40, 10, 160, 22, juce::Justification::centredLeft, false); // tone

    g.setColour (pluginStyle::kDim);
    g.setFont (juce::Font (juce::FontOptions ("Avenir", "Light", 16.0f)));
    g.drawText (juce::String ("daniel craighead"), 14, 29, 160, 18, juce::Justification::centredLeft, false); // Plugin Manufacturer

    g.setColour (pluginStyle::kLine);
    g.fillRect (0, 56, getWidth(), 1);

    // 2. LAYOUT CARDS & LABELS (Center FX Panel + INPUT/OUTPUT Sidebars)
    //pluginStyle::card (g, { 12, 64, 92, 396 }, "");
    //pluginStyle::card (g, { 596, 64, 92, 396 }, "");
    pluginStyle::card (g, { 12, 64, 92, 396 }, "");
    pluginStyle::card (g, { 596, 64, 92, 396 }, "");

    g.setColour (pluginStyle::kText);
    g.setFont (juce::Font (juce::FontOptions ("Avenir", "Light", 18.0f)));
    g.drawText ("IN", 12, 72, 92, 20, juce::Justification::centred, false);
    g.drawText ("OUT", 596, 72, 92, 20, juce::Justification::centred, false);

    // 3. FOOTER & HOVER/DRAG VALUE READOUT
    g.setColour (pluginStyle::kDim);
    g.setFont (footerFont());
    const auto footerText = "v" + juce::String (JucePlugin_VersionString);
    g.drawText (footerText, 388, 462, 300, 20, juce::Justification::centredRight, false);
    paintReadout (g);

    // 4. INPUT & OUTPUT PEAK METERS (Peak Ballistics + Clip Indicators)
    for (int c = 0; c < 2; ++c)
    {
        inLin[c]  = juce::jmax (proc.inPeak[c].exchange (0.f),  inLin[c]  * 0.86f);
        outLin[c] = juce::jmax (proc.outPeak[c].exchange (0.f), outLin[c] * 0.86f);
    }
    meter (g, { 50, 134, 16, 216 }, inLin, proc.inClipped.load(), clipRect (false));
    meter (g, { 634, 134, 16, 216 }, outLin, proc.outClipped.load(), clipRect (true));
    proc.inLevel.store (0.f);
    proc.outLevel.store (0.f);
}

void PluginContent::paintReadout (juce::Graphics& g)
{
    juce::String name, value;
    const auto mp = getMouseXYRelative();

    // 1. HOVER DETECTION (Only when cursor is inside window)
    if (isMouseOver (true) && getLocalBounds().contains (mp))
    {
        auto* c = getComponentAt (mp);
        auto under = [&] (juce::Component& k) { return c == &k || k.isParentOf (c); };

        // 1a. Knobs & Value Labels
        for (int i = 0; i < knobs.size() && i < valueLabels.size(); ++i)
        {
            if (under (*knobs[i]) || under (*valueLabels[i]) || under (*labels[i]))
            {
                name = labels[i]->getText();
                value = knobs[i]->getTextFromValue (knobs[i]->getValue());
                break;
            }
        }

        // 1b. Header Buttons & Preset Bar
        if (under (bypassBtn))       { name = "Bypass"; value = bypassBtn.getToggleState() ? "on" : "off"; }
        else if (under (clipBtn))    { name = "Clip";   value = clipBtn.getToggleState() ? "active" : "clear"; }
        else if (under (presetBar))  { name = "Preset"; value = proc.presetName; }
        else                         { fxContent.getHoverReadout (c, name, value); }
    }

    // 2. FOOTER READOUT RENDERING
    if (name.isEmpty())
        return;

    const auto f = footerFont();
    g.setFont (f);
    g.setColour (pluginStyle::kDim);
    g.drawText (name, 24, 462, 300, 20, juce::Justification::centredLeft, false);

    // Measure exact pixel width of 'name' to position 'value' right next to it
    juce::GlyphArrangement nameGlyphs;
    nameGlyphs.addLineOfText (f, name, 0.f, 0.f);
    const int valueX = 24 + 8 + (int) std::ceil (nameGlyphs.getBoundingBox (0, -1, true).getWidth());

    g.setColour (pluginStyle::kText);
    g.drawText (value, valueX, 462, 300, 20, juce::Justification::centredLeft, false);
}

void PluginContent::mouseDown (const juce::MouseEvent& e)
{
    // 1. CLIP INDICATORS (Click to reset latched clip state & meter hold)
    if (clipRect (false).expanded (2).contains (e.getPosition()))
    {
        proc.inClipped.store (false);
        inLin[0] = inLin[1] = 0.f;
        repaint();
        return;
    }
    if (clipRect (true).expanded (2).contains (e.getPosition()))
    {
        proc.outClipped.store (false);
        outLin[0] = outLin[1] = 0.f;
        repaint();
        return;
    }
}
