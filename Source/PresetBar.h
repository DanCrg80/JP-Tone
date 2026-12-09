#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <vector>


// =============================================================================
// TOP PRESET BAR COMPONENT:  [<]  [ preset name v ]  [>]  [=]
// =============================================================================
// * Arrows step sequentially through Factory presets, then User presets
// * Center name field opens a quick menu with "Factory >" and "User >"
// * Right menu button [=] opens: Load / Save As... / Refresh / Factory > / User >
// * User presets use the generic XML .preset format (subfolders become submenus)
class PresetBar : public juce::Component
{
public:
    using Values = std::map<juce::String, double>;
    struct Factory { juce::String name, category; Values values; }; // Empty category is shown at the root.
    struct Colours { juce::Colour card, cardHi, line, text, dim; };

    // Referenced state, strings and folder must outlive the bar. Factory values
    // are raw parameter values; unspecified parameters use their defaults.
    // Excluded IDs are not recalled, although saved XML contains the full state.
    PresetBar (juce::AudioProcessorValueTreeState&, juce::String& presetName,
               juce::String& presetFile, const juce::File& presetFolder,
               std::vector<Factory>, juce::StringArray excludedParameterIds, Colours);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override
    {
        const int h = hitPart (getMouseXYRelative());
        if (h != hover) { hover = h; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        if (hover != -1) { hover = -1; repaint(); }
    }

private:
    // -------------------------------------------------------------------------
    // Data Structures & Layout Hit-Testing
    // -------------------------------------------------------------------------
    int hitPart (juce::Point<int>) const;            // 0 = prev, 1 = name, 2 = next, 3 = menu, -1 = none
    juce::Rectangle<float> cell (int i) const;       // Bounds for segment 'i' (0..3)

    // -------------------------------------------------------------------------
    // Preset Navigation, Menus & State Application
    // -------------------------------------------------------------------------
    juce::File currentFile() const { return presetFile.isEmpty() ? juce::File() : juce::File (presetFile); }
    void setCurrent (const juce::String& name, const juce::File& file);

    void step (int dir);
    void showPresetMenu();
    void showMainMenu();
    void applyValues (const Values&);
    void applyFactory (int index);
    void loadUserFile (const juce::File&);
    void saveUserPreset();
    void refreshUserPresets();

    // -------------------------------------------------------------------------
    // PopupMenu Builders & XML .preset Serialization
    // -------------------------------------------------------------------------
    void addUserItems (juce::PopupMenu&, const juce::File& dir) const;
    void buildFactoryMenu (juce::PopupMenu&) const;
    bool isUserPresetParameter (const juce::String& id) const;

    bool readPreset (const juce::File&, Values&);                        // Reads .preset from disk
    bool writePreset (const juce::File&);                                // Writes current state as .preset

    // -------------------------------------------------------------------------
    // Member State
    // -------------------------------------------------------------------------
    juce::AudioProcessorValueTreeState& apvts;
    juce::String& presetName;
    juce::String& presetFile;
    const juce::File& presetFolder;
    juce::StringArray excludedParameterIds;
    Colours colours;
    std::vector<Factory> factory;
    std::vector<juce::File> userPresets;
    std::unique_ptr<juce::FileChooser> chooser;
    int hover = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};