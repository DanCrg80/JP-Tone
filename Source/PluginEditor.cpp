#include "PluginEditor.h"
#include "BinaryData.h"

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

    // 2. CLICK-TO-EDIT VALUE LABEL (10 pt text below the knob; Enter/Esc)
    auto* vl = valueLabels.add (new juce::Label ({}, {}));
    vl->setComponentID ("value");
    vl->setJustificationType (juce::Justification::centred);
    vl->setFont (pluginStyle::LookAndFeel::valueFont());       // Same font as the Speed drop-down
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

    // 3. PARAMETER TITLE LABEL (Centred 16 px strip below the value readout)
    auto* l = labels.add (new juce::Label ({}, label));
    l->setJustificationType (juce::Justification::centred);
    l->setBounds (b.getX() - 10, b.getBottom(), b.getWidth() + 20, 16);
    addAndMakeVisible (l);

    return s;
}

PluginContent::PluginContent (PluginProcessor& p) : proc (p), fxContent (p.apvts)
{
    setLookAndFeel (&lnf);
    setSize (700, 484);

    // 1. UNIVERSAL INPUT & OUTPUT GAIN KNOBS
    addKnob ("inGain",  "Input Gain",  { 22,  368, 72, 74 });
    addKnob ("outGain", "Output Gain", { 606, 368, 72, 74 });

    fxContent.setBounds (110, 64, 480, 396);
    addAndMakeVisible (fxContent);

    // 2. HEADER BYPASS TOGGLE
    addAndMakeVisible (bypassBtn);
    bypassBtn.setBounds (532, 14, 70, 28);
    bypAtt = std::make_unique<BA> (proc.apvts, "bypass", bypassBtn);

    // 3. TOP PRESET BAR & SETTINGS OVERLAY PAGE
    presetBar.setBounds (160, 14, 350, 28);  // < [ name v ] > [=]
    addAndMakeVisible (presetBar);

    gearBtn.setBounds (616, 14, 72, 28);
    addAndMakeVisible (gearBtn);

    settings.setBounds (150, 64, 400, 274);
    settings.setVisible (false);
    addChildComponent (settings);

    gearBtn.onClick = [this]
    {
        settings.setVisible (! settings.isVisible());
        settings.toFront (false);
        gearBtn.setToggleState (settings.isVisible(), juce::dontSendNotification);   // Teal while the page is open
    };

    // 4. START UI REFRESH TIMER (30 Hz for meters & parameter sync)
    startTimerHz (30);
}

PluginContent::SettingsPage::SettingsPage (PluginProcessor& p) : proc (p)
{
    setOpaque (true);

    // 1. USER PRESET PATH INPUT & FOLDER LAUNCHER
    addAndMakeVisible (open);

    path.setMultiLine (false);
    path.setColour (juce::TextEditor::textColourId, pluginStyle::kText);
    path.setColour (juce::TextEditor::backgroundColourId, pluginStyle::kPlot);
    path.setColour (juce::TextEditor::outlineColourId, pluginStyle::kLine);
    path.setColour (juce::TextEditor::focusedOutlineColourId, pluginStyle::kAccent);
    path.setText (p.presetFolder.getFullPathName(), false);

    // Update preset folder live as soon as a valid absolute path is entered
    path.onTextChange = [this]
    {
        const auto txt = path.getText().trim();
        if (juce::File::isAbsolutePath (txt))
            proc.presetFolder = juce::File (txt);
    };
    addAndMakeVisible (path);

    // Create folder if missing, then reveal it in the OS file manager
    open.onClick = [this]
    {
        proc.presetFolder.createDirectory();
        if (! juce::Process::openDocument (proc.presetFolder.getFullPathName(), {}))
            proc.presetFolder.startAsProcess();
    };
}

void PluginContent::SettingsPage::resized()
{
    // 1. USER PRESET PATH ROW (Editable path text box + "Open" folder button)
    path.setBounds (16, 70, 302, 28);
    open.setBounds (328, 70, 56, 28);
}

void PluginContent::SettingsPage::paint (juce::Graphics& g)
{
    // 1. BACKGROUND & OUTER CARD FRAME
    g.fillAll (pluginStyle::kBg);
    pluginStyle::card (g, getLocalBounds(), "Settings");

    // 2. USER PRESET PATH SECTION
    g.setColour (pluginStyle::kDim);
    g.setFont (juce::Font (juce::FontOptions (12.f)));
    g.drawText ("User preset path", 16, 46, 368, 20, juce::Justification::centredLeft);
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

    // 2. SETTINGS & REAL-TIME METER REPAINT
    if (settings.isVisible())
        settings.repaint();

    repaint();
}

// Draws a stereo peak meter (-60 dB to +6 dB) with a latched clip indicator box above it and dB scale labels to the right
static void meter (juce::Graphics& g, juce::Rectangle<int> r, const float* lin, bool clip, juce::Rectangle<int> clipBox)
{
    const auto f = r.toFloat();

    // 1. CLIP INDICATOR BOX (Dark when clean, glowing red once > 0 dB)
    g.setColour (clip ? juce::Colour (230, 60, 60) : juce::Colour (33, 37, 48));
    g.fillRoundedRectangle (clipBox.toFloat(), 3.f);
    g.setColour (clip ? juce::Colour (255, 120, 120) : juce::Colour (42, 48, 62));
    g.drawRoundedRectangle (clipBox.toFloat(), 3.f, 1.f);

    // 2. STEREO LEVEL BARS (Left / Right vertical stripes with dB gradient)
    juce::ColourGradient grad (juce::Colour (230, 60, 60), f.getX(), f.getY(),
                               juce::Colour (54, 209, 196), f.getX(), f.getBottom(), false);
    grad.addColour (0.09, juce::Colour (230, 60, 60));   //  0 dB (red)
    grad.addColour (0.18, juce::Colour (245, 200, 60));  // -6 dB (yellow)
    grad.addColour (0.34, juce::Colour (120, 220, 120)); // -16 dB (green -> teal)

    for (int c = 0; c < 2; ++c)
    {
        // Dark background track for channel 'c'
        const juce::Rectangle<float> s (f.getX() + 1.f + 8.f * (float) c, f.getY(), 6.f, f.getHeight());
        g.setColour (juce::Colour (12, 14, 19));
        g.fillRoundedRectangle (s, 2.f);

        // Convert linear peak amplitude to normalized bar height (-60 .. +6 dB)
        const float db = 20.f * std::log10 (juce::jmax (lin[c], 1.0e-6f));
        const float frac = juce::jlimit (0.f, 1.f, (db + 60.f) / 66.f);
        const float h = s.getHeight() * frac;

        if (h > 0.5f)
        {
            g.setGradientFill (grad);
            g.fillRoundedRectangle (s.getX(), s.getBottom() - h, s.getWidth(), h, 2.f);
        }
    }

    // 3. DECIBEL SCALE LABELS (Positioned to the right of the meter stripes)
    g.setColour (pluginStyle::kDim);
    g.setFont (juce::Font (juce::FontOptions (9.f)));
    for (int db : { 6, 0, -6, -12, -18, -24, -30, -36, -42, -48 })
    {
        const float y = f.getY() + f.getHeight() * (1.f - ((float) db + 60.f) / 66.f);
        g.drawText (juce::String (db), (int) f.getRight() + 5, (int) (y - 6.f), 30, 12, juce::Justification::centredLeft);
    }
}

void PluginContent::paint (juce::Graphics& g)
{
    // 1. BACKGROUND & HEADER (Logo, Plugin Title, Divider Line)
    g.fillAll (pluginStyle::kBg);
    if (! logoImage.isValid())
        logoImage = juce::ImageFileFormat::loadFrom (BinaryData::icon_png, (size_t) BinaryData::icon_pngSize);   // owned by the editor
    g.drawImage (logoImage, juce::Rectangle<float> (14.f, 8.f, 40.f, 40.f), juce::RectanglePlacement::centred);

    g.setColour (pluginStyle::kText);
    g.setFont (juce::Font (juce::FontOptions (18.f)));
    g.drawText (JucePlugin_Name, 64, 11, 160, 22, juce::Justification::centredLeft, false); // Plugin Name

    g.setColour (pluginStyle::kDim);
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.drawText (juce::String (JucePlugin_Manufacturer), 64, 29, 160, 18, juce::Justification::centredLeft, false); // Plugin Manufacturer

    g.setColour (pluginStyle::kLine);
    g.fillRect (0, 56, getWidth(), 1);

    // 2. LAYOUT CARDS & LABELS (Center FX Panel + Input/Output Sidebars)
    pluginStyle::card (g, { 12, 64, 92, 396 }, "");
    pluginStyle::card (g, { 596, 64, 92, 396 }, "");

    g.setColour (pluginStyle::kText);
    g.setFont (juce::Font (juce::FontOptions (13.f)));
    g.drawText ("INPUT", 12, 72, 92, 20, juce::Justification::centred, false);
    g.drawText ("OUTPUT", 596, 72, 92, 20, juce::Justification::centred, false);

    // 3. FOOTER & HOVER/DRAG VALUE READOUT
    g.setColour (pluginStyle::kDim);
    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    const auto footerText = juce::String (JucePlugin_Manufacturer) + " - "
                          + juce::String (JucePlugin_Name) + " v"
                          + juce::String (JucePlugin_VersionString);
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

    // 1. HOVER DETECTION (Only when cursor is inside window & settings closed)
    if (isMouseOver (true) && getLocalBounds().contains (mp) && ! settings.isVisible())
    {
        auto* c = getComponentAt (mp);
        auto under = [&] (juce::Component& k) { return c == &k || k.isParentOf (c); };

        // 1a. Knobs & Value Labels
        for (int i = 0; i < knobs.size() && i < valueLabels.size(); ++i)
        {
            if (under (*knobs[i]) || under (*valueLabels[i]))
            {
                name = labels[i]->getText();
                value = knobs[i]->getTextFromValue (knobs[i]->getValue());
                break;
            }
        }

        // 1b. Header Buttons & Preset Bar
        if (under (bypassBtn))       { name = "Bypass";   value = bypassBtn.getToggleState() ? "on" : "off"; }
        else if (under (gearBtn))    { name = "Settings"; }
        else if (under (presetBar))  { name = "Preset";   value = proc.presetName; }
    }

    // 2. FOOTER READOUT RENDERING (Parameter Name + Bold Value)
    if (name.isEmpty())
        return;

    const juce::Font f (juce::FontOptions (11.5f));
    g.setFont (f);
    g.setColour (pluginStyle::kDim);
    g.drawText (name, 24, 462, 300, 20, juce::Justification::centredLeft, false);

    // Measure exact pixel width of 'name' to position 'value' right next to it
    juce::GlyphArrangement nameGlyphs;
    nameGlyphs.addLineOfText (f, name, 0.f, 0.f);
    const int valueX = 24 + 8 + (int) std::ceil (nameGlyphs.getBoundingBox (0, -1, true).getWidth());

    g.setColour (pluginStyle::kText);
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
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
