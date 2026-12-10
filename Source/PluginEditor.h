#pragma once
#include "PluginProcessor.h"
#include "Style.h"
#include "PresetBar.h"
#include "FactoryPresets.h"
#include "PluginEditor_FX.h"

// =============================================================================
// MAIN UI CONTENT PANEL (Fixed 700 x 484 design layout, scaled by PluginEditor)
// =============================================================================
class PluginContent : public juce::Component, private juce::Timer
{
public:
    explicit PluginContent (PluginProcessor&);
    ~PluginContent() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;            // Handles Clip LED resets

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;

    // -------------------------------------------------------------------------
    // Rendering & Layout Geometry Helpers
    // -------------------------------------------------------------------------
    juce::Image logoImage;                                        // icon.png (BinaryData), drawn in upper left
    float inLin[2] { 0.f, 0.f }, outLin[2] { 0.f, 0.f };          // Smoothed peak meter levels

    static juce::Rectangle<int> clipRect (bool out) { return { out ? 634 : 50, 106, 16, 12 }; } // Latched clip box above each meter
    void paintReadout (juce::Graphics&);                                                        // Footer hover parameter readout

    juce::Slider* addKnob (const char* id, const char* label, juce::Rectangle<int> b,
                           const juce::String& suffix = {}, int numDecimals = -1);

    // -------------------------------------------------------------------------
    // UI Controls & APVTS Attachments
    // -------------------------------------------------------------------------
    pluginStyle::LookAndFeel lnf;
    PluginProcessor& proc;

    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::Label> valueLabels;                    // Click-to-edit value labels below knobs (same order as knobs)
    juce::OwnedArray<SA> sliderAtt;

    juce::ToggleButton bypassBtn { "Bypass" };
    std::unique_ptr<BA> bypAtt;

    PluginEditorFX fxContent;

    // -------------------------------------------------------------------------
    // Settings Overlay Card (Toggled via top-right "Settings" button)
    // -------------------------------------------------------------------------
    struct SettingsPage : juce::Component
    {
        explicit SettingsPage (PluginProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;

        PluginProcessor& proc;
        juce::TextButton open { "Open" };
        juce::TextEditor path;                                    // Editable user preset directory
    } settings { proc };

    juce::TextButton gearBtn { "Settings" };
    PresetBar presetBar { proc.apvts, proc.presetName, proc.presetFile, proc.presetFolder,
                          makeFactoryPresets(), { "bypass", "inGain", "outGain", "autoGain" },
                          { pluginStyle::kCard, pluginStyle::kCardHi, pluginStyle::kLine,
                            pluginStyle::kText, pluginStyle::kDim } };
};

// =============================================================================
// RESIZABLE PLUG-IN WINDOW WRAPPER (Aspect-locked scaling + persistent width)
// =============================================================================
class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int designW = 700, designH = 484;

    explicit PluginEditor (PluginProcessor& p) : AudioProcessorEditor (&p), content (p)
    {
        content.setBounds (0, 0, designW, designH);
        addAndMakeVisible (content);

        // Enforce 700:484 aspect ratio across 0.5x .. 2.5x scale range
        setResizeLimits (350, 242, 1750, 1210);
        setResizable (true, true);
        getConstrainer()->setFixedAspectRatio ((double) designW / (double) designH);

        // Restore last saved window width from setup.txt
        const int w = loadSavedWidth();
        setSize (w, (int) std::lround ((double) w * designH / designW));
        savedWidth = seenWidth = w;
        startTimerHz (30);
    }

    ~PluginEditor() override { stopTimer(); }

    void paint (juce::Graphics& g) override { g.fillAll (pluginStyle::kBg); }
    void resized() override { content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) designW)); }

private:
    static juce::File setupFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile (JucePlugin_Manufacturer)
                   .getChildFile (JucePlugin_Name)
                   .getChildFile ("setup.txt");
    }

    static int loadSavedWidth()
    {
        int width = designW;
        const auto f = setupFile();
        if (f.existsAsFile())
        {
            juce::StringArray lines;
            lines.addLines (f.loadFileAsString());
            for (auto& l : lines)
            {
                const auto k = l.upToFirstOccurrenceOf ("=", false, false).trim();
                const auto v = l.fromFirstOccurrenceOf ("=", false, false).trim();
                if (k == "width")
                    width = juce::jlimit (350, 1750, v.getIntValue());
            }
        }
        return width;
    }

    static void saveWidth (int width)
    {
        const auto f = setupFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText ("width=" + juce::String (width) + "\n");
    }

    void timerCallback() override
    {
        if (getWidth() != seenWidth)
        {
            seenWidth = getWidth();
            widthStable = 0;
        }
        else if (seenWidth != savedWidth && ++widthStable >= 10)
        {
            savedWidth = seenWidth;
            saveWidth (savedWidth);
        }
    }

    int savedWidth = designW, seenWidth = 0, widthStable = 0;
    PluginContent content;
};