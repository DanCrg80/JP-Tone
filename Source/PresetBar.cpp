#include "PresetBar.h"
#include <cstring>

namespace
{
    void chevron (juce::Graphics& g, juce::Point<float> c, float r, int dir, juce::Colour col, float thick = 2.0f)
    {
        juce::Path p;
        if (dir == 0)      { p.startNewSubPath (c.x + r * 0.5f, c.y - r); p.lineTo (c.x - r * 0.5f, c.y); p.lineTo (c.x + r * 0.5f, c.y + r); }
        else if (dir == 1) { p.startNewSubPath (c.x - r * 0.5f, c.y - r); p.lineTo (c.x + r * 0.5f, c.y); p.lineTo (c.x - r * 0.5f, c.y + r); }
        else               { p.startNewSubPath (c.x - r, c.y - r * 0.5f); p.lineTo (c.x, c.y + r * 0.5f); p.lineTo (c.x + r, c.y - r * 0.5f); }
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

PresetBar::PresetBar (juce::AudioProcessorValueTreeState& state, juce::String& name,
                      juce::String& file, const juce::File& folder,
                      std::vector<Factory> presets, juce::StringArray excludedIds, Colours palette)
    : apvts (state), presetName (name), presetFile (file), presetFolder (folder),
      excludedParameterIds (std::move (excludedIds)), colours (palette), factory (std::move (presets))
{
    Values defaultValues;

    for (auto* prm : apvts.processor.getParameters())
        if (auto* wid = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (isUserPresetParameter (wid->paramID) && apvts.getParameter (wid->paramID) == wid)
                defaultValues[wid->paramID] = wid->convertFrom0to1 (wid->getDefaultValue());

    for (auto& preset : factory)
    {
        auto values = defaultValues;
        for (const auto& [id, value] : preset.values)
            if (isUserPresetParameter (id))
                values[id] = value;
        preset.values = std::move (values);
    }

    refreshUserPresets();
}

bool PresetBar::isUserPresetParameter (const juce::String& id) const
{
    return ! excludedParameterIds.contains (id);
}

// Computes the bounding rectangle for each PresetBar segment:
// 0 = [<] prev arrow, 1 = [ preset name v ], 2 = [>] next arrow, 3 = [=] menu button
juce::Rectangle<float> PresetBar::cell (int i) const
{
    const float h = (float) getHeight();
    const float w = (float) getWidth();
    const float gap = h * 0.15f;

    switch (i)
    {
        case 0:  return { 0.0f, 0.0f, h, h };                                // [<] Previous preset
        case 1:  return { h + gap, 0.0f, w - 3.0f * h - 3.0f * gap, h };     // [ Name v ] Preset selector
        case 2:  return { w - 2.0f * h - gap, 0.0f, h, h };                  // [>] Next preset
        default: return { w - h, 0.0f, h, h };                               // [=] Main preset menu
    }
}

// Returns the segment index under point 'p' (0 = prev, 1 = name, 2 = next, 3 = menu, -1 = none)
int PresetBar::hitPart (juce::Point<int> p) const
{
    for (int i = 0; i < 4; ++i)
        if (cell (i).contains (p.toFloat()))
            return i;

    return -1;
}

void PresetBar::paint (juce::Graphics& g)
{
    const float s = (float) getHeight() / 28.0f;

    for (int i = 0; i < 4; ++i)
    {
        // =====================================================================
        // 1. SEGMENT CARD BACKGROUND & BORDER (Hover highlight)
        // =====================================================================
        auto r = cell (i).reduced (0.5f);
        g.setColour (hover == i ? colours.cardHi.brighter (0.08f) : colours.card);
        g.fillRoundedRectangle (r, 8.0f * s);
        g.setColour (colours.line);
        g.drawRoundedRectangle (r, 8.0f * s, 1.0f);

        // =====================================================================
        // 2. SEGMENT CONTENT (Chevrons, Hamburger Menu Icon, or Preset Name)
        // =====================================================================
        const auto c = r.getCentre();
        const auto col = hover == i ? colours.text : colours.dim;

        if (i == 0)
        {
            chevron (g, c, 5.0f * s, 0, col);                          // [<] Previous preset
        }
        else if (i == 2)
        {
            chevron (g, c, 5.0f * s, 1, col);                          // [>] Next preset
        }
        else if (i == 3)
        {
            g.setColour (col);                                         // [=] Main menu (3 horizontal bars)
            for (int k = -1; k <= 1; ++k)
                g.fillRoundedRectangle (c.x - 7.0f * s, c.y + (float) k * 5.0f * s - 1.0f * s,
                                        14.0f * s, 2.0f * s, 1.0f * s);
        }
        else
        {
            // [ Preset Name v ] Narrower horizontal scale (80%) fits longer names cleanly
            g.setColour (colours.text);
            g.setFont (juce::Font (juce::FontOptions ("Avenir", "Light", 16.0f * s)));
            g.drawText (presetName, r.withTrimmedLeft (12.0f * s).withTrimmedRight (28.0f * s),
                        juce::Justification::centredLeft, true);

            chevron (g, { r.getRight() - 16.0f * s, r.getCentreY() }, 4.0f * s, 2, colours.dim, 1.8f * s);
        }
    }
}

// Dispatches clicks to the corresponding PresetBar segment:
// 0 = [<] previous preset, 1 = [ name v ] preset selector, 2 = [>] next preset, 3 = [=] main menu
void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    switch (hitPart (e.getPosition()))
    {
        case 0: step (-1); break;
        case 1: showPresetMenu(); break;
        case 2: step (1); break;
        case 3: showMainMenu(); break;
        default: break;
    }
}

// Updates the active preset display name and backing file path (empty for factory presets), then repaints
void PresetBar::setCurrent (const juce::String& name, const juce::File& file)
{
    presetName = name;
    presetFile = file.getFullPathName();
    repaint();
}

// Applies a map of raw parameter values to the processor's APVTS and notifies the host DAW
void PresetBar::applyValues (const Values& v)
{
    for (const auto& kv : v)
    {
        if (auto* prm = apvts.getParameter (kv.first))
        {
            const float norm = juce::jlimit (0.f, 1.f, prm->convertTo0to1 ((float) kv.second));
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (norm);
            prm->endChangeGesture();
        }
    }
}

// Loads the embedded factory preset at 'index' and updates the active preset readout
void PresetBar::applyFactory (int index)
{
    if (index < 0 || index >= (int) factory.size())
        return;

    const auto& preset = factory[(size_t) index];
    applyValues (preset.values);
    setCurrent (preset.name, juce::File());
}

// Loads a generic XML .preset file from disk and parses its parameter values into 'out'
bool PresetBar::readPreset (const juce::File& f, Values& out)
{
    if (auto xml = juce::XmlDocument::parse (f))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid())
            return false;

        for (int i = 0; i < state.getNumChildren(); ++i)
        {
            const auto child = state.getChild (i);
            const auto id    = child.getProperty ("id").toString();
            if (id.isNotEmpty() && isUserPresetParameter (id) && child.hasProperty ("value"))
                out[id] = (double) child.getProperty ("value");
        }
        return ! out.empty();
    }
    return false;
}

// Serializes the current APVTS state to a generic XML .preset file on disk
bool PresetBar::writePreset (const juce::File& file)
{
    if (auto xml = apvts.copyState().createXml())
        return xml->writeTo (file);

    return false;
}

// Recursively collects .preset files (sorted subdirectories first, then sorted files in 'dir')
static void collectUserPresets (const juce::File& dir, std::vector<juce::File>& out)
{
    if (! dir.isDirectory())
        return;

    auto dirs = dir.findChildFiles (juce::File::findDirectories, false);
    dirs.sort();
    for (const auto& d : dirs)
        collectUserPresets (d, out);

    auto files = dir.findChildFiles (juce::File::findFiles, false, "*.preset");
    files.sort();
    for (const auto& f : files)
        out.push_back (f);
}

// Clears and rescans all user .preset files from the configured preset folder
void PresetBar::refreshUserPresets()
{
    userPresets.clear();
    if (presetFolder.isDirectory())
        collectUserPresets (presetFolder, userPresets);
}

// Recursively populates 'm' with user preset submenus and .preset items (IDs >= 5000)
void PresetBar::addUserItems (juce::PopupMenu& m, const juce::File& dir) const
{
    if (! dir.isDirectory())
        return;

    const auto cur = currentFile();

    // -------------------------------------------------------------------------
    // 1. Subdirectories (Non-empty folders become nested submenus)
    // -------------------------------------------------------------------------
    auto dirs = dir.findChildFiles (juce::File::findDirectories, false);
    dirs.sort();
    for (const auto& d : dirs)
    {
        std::vector<juce::File> inside;
        collectUserPresets (d, inside);
        if (inside.empty())
            continue;

        juce::PopupMenu sub;
        addUserItems (sub, d);
        m.addSubMenu (d.getFileName(), sub, true, nullptr, cur != juce::File() && cur.isAChildOf (d));
    }

    // -------------------------------------------------------------------------
    // 2. Preset Files in Current Directory (ID = 5000 + index in userPresets)
    // -------------------------------------------------------------------------
    auto files = dir.findChildFiles (juce::File::findFiles, false, "*.preset");
    files.sort();
    for (const auto& f : files)
    {
        const auto it = std::find (userPresets.begin(), userPresets.end(), f);
        if (it == userPresets.end())
            continue;

        m.addItem (5000 + (int) (it - userPresets.begin()), f.getFileNameWithoutExtension(), true, f == cur);
    }
}

// Populates 'm' with root-level factory presets followed by category submenus (IDs 1001 .. 1000 + factory.size())
void PresetBar::buildFactoryMenu (juce::PopupMenu& m) const
{
    const bool factoryLoaded = currentFile() == juce::File();

    // =========================================================================
    // 1. ROOT-LEVEL FACTORY PRESETS (Empty category, shown at top of menu)
    // =========================================================================
    for (size_t i = 0; i < factory.size(); ++i)
        if (factory[i].category.isEmpty())
            m.addItem (1001 + (int) i, factory[i].name, true, factoryLoaded && factory[i].name == presetName);

    // =========================================================================
    // 2. CATEGORIZED SUBMENUS (Preserving original bundle category order)
    // =========================================================================
    juce::StringArray cats;
    for (const auto& f : factory)
        if (f.category.isNotEmpty())
            cats.addIfNotAlreadyThere (f.category);

    for (const auto& c : cats)
    {
        juce::PopupMenu sub;
        bool hasCurrent = false;

        for (size_t i = 0; i < factory.size(); ++i)
        {
            if (factory[i].category == c)
            {
                const bool cur = factoryLoaded && factory[i].name == presetName;
                hasCurrent = hasCurrent || cur;
                sub.addItem (1001 + (int) i, factory[i].name, true, cur);
            }
        }

        m.addSubMenu (c, sub, true, nullptr, hasCurrent);
    }
}

// Loads a user .preset file from disk, applies its parameters, and updates the active preset readout
void PresetBar::loadUserFile (const juce::File& f)
{
    Values v;
    if (! readPreset (f, v))
        return;

    applyValues (v);
    setCurrent (f.getFileNameWithoutExtension(), f);
}

// Opens an asynchronous OS save dialog and writes the current state to a user .preset file
void PresetBar::saveUserPreset()
{
    const auto dir = presetFolder;
    dir.createDirectory();

    // Sanitize preset name so characters like '/' don't get interpreted as subdirectories
    const auto defaultName = juce::File::createLegalFileName (presetName.isNotEmpty() ? presetName : "Preset") + ".preset";

    chooser = std::make_unique<juce::FileChooser> ("Save Preset As...", dir.getChildFile (defaultName), "*.preset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                        | juce::FileBrowserComponent::canSelectFiles
                        | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<PresetBar> (this)] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              auto f = fc.getResult();
                              if (f == juce::File())
                                  return;

                              f = f.withFileExtension ("preset");
                              if (safe->writePreset (f))
                              {
                                  safe->setCurrent (f.getFileNameWithoutExtension(), f);
                                  safe->refreshUserPresets();
                              }
                          });
}

// Steps forward (+1) or backward (-1) through the combined list of factory and user presets (with wrap-around)
void PresetBar::step (int dir)
{
    // =========================================================================
    // 1. REFRESH USER PRESETS & COMPUTE TOTAL LIST SIZE (Factory + User)
    // =========================================================================
    refreshUserPresets();
    const int nf = (int) factory.size();
    const int n  = nf + (int) userPresets.size();
    if (n == 0)
        return;

    // =========================================================================
    // 2. LOCATE CURRENT PRESET IN COMBINED INDEX SPACE [0 .. nf + nu - 1]
    // =========================================================================
    int cur = -1;
    const auto file = currentFile();

    if (file != juce::File())
    {
        for (int i = 0; i < (int) userPresets.size(); ++i)
        {
            if (userPresets[(size_t) i] == file)
            {
                cur = nf + i;
                break;
            }
        }
    }
    else
    {
        for (int i = 0; i < nf; ++i)
        {
            if (factory[(size_t) i].name == presetName)
            {
                cur = i;
                break;
            }
        }
    }

    // =========================================================================
    // 3. ADVANCE WITH WRAP-AROUND & APPLY TARGET PRESET
    // =========================================================================
    const int next = cur >= 0 ? ((cur + dir) % n + n) % n : (dir > 0 ? 0 : n - 1);

    if (next < nf)
        applyFactory (next);
    else
        loadUserFile (userPresets[(size_t) (next - nf)]);
}

// Opens the quick preset selector popup menu ("Factory >" and "User >") anchored to the PresetBar
void PresetBar::showPresetMenu()
{
    refreshUserPresets();

    // =========================================================================
    // 1. BUILD FACTORY & USER SUBMENUS
    // =========================================================================
    juce::PopupMenu factoryMenu, userMenu, menu;
    buildFactoryMenu (factoryMenu);
    addUserItems (userMenu, presetFolder);
    menu.setLookAndFeel (&getLookAndFeel());

    if (userPresets.empty())
        userMenu.addItem (-1, "(no user presets)", false, false);

    const bool userCurrent = currentFile() != juce::File()
                          && std::find (userPresets.begin(), userPresets.end(), currentFile()) != userPresets.end();

    menu.addSubMenu ("Factory", factoryMenu, true, nullptr, ! userCurrent);
    menu.addSubMenu ("User", userMenu, true, nullptr, userCurrent);

    // =========================================================================
    // 2. SHOW MENU ASYNCHRONOUSLY & APPLY SELECTED PRESET
    // =========================================================================
    const auto selectorArea = cell (1).getSmallestIntegerContainer();
    const auto selectorBounds = localAreaToGlobal (selectorArea);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                                  .withTargetScreenArea (selectorBounds)
                                                  .withMinimumWidth (selectorArea.getWidth()),
                        [safe = juce::Component::SafePointer<PresetBar> (this)] (int id)
                        {
                            if (safe == nullptr || id <= 0)
                                return;

                            if (id >= 5000 && id - 5000 < (int) safe->userPresets.size())
                                safe->loadUserFile (safe->userPresets[(size_t) (id - 5000)]);
                            else if (id > 1000)
                                safe->applyFactory (id - 1001);
                        });
}

// Opens the full preset management menu anchored to the menu button
void PresetBar::showMainMenu()
{
    presetFolder.createDirectory();   // Ensure preset directory exists before opening file browsers
    refreshUserPresets();

    // =========================================================================
    // 1. BUILD SUBMENUS & TOP-LEVEL MENU ITEMS
    // =========================================================================
    juce::PopupMenu factoryMenu, userMenu, menu;
    buildFactoryMenu (factoryMenu);
    addUserItems (userMenu, presetFolder);
    menu.setLookAndFeel (&getLookAndFeel());

    if (userPresets.empty())
        userMenu.addItem (-1, "(no user presets)", false, false);

    const bool userCurrent = currentFile() != juce::File()
                          && std::find (userPresets.begin(), userPresets.end(), currentFile()) != userPresets.end();

    menu.addItem (1, "Load Preset");
    menu.addItem (2, "Save Preset As...");
    menu.addSeparator();
    menu.addItem (3, "Refresh");
    menu.addSeparator();
    menu.addSubMenu ("Factory", factoryMenu, true, nullptr, ! userCurrent);
    menu.addSeparator();
    menu.addSubMenu ("User", userMenu, true, nullptr, userCurrent);

    // =========================================================================
    // 2. SHOW MENU ASYNCHRONOUSLY & DISPATCH SELECTED ACTION
    // =========================================================================
    const auto menuButtonBounds = localAreaToGlobal (cell (3).getSmallestIntegerContainer());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                                  .withTargetScreenArea (menuButtonBounds),
                        [safe = juce::Component::SafePointer<PresetBar> (this)] (int id)
                        {
                            if (safe == nullptr || id <= 0)
                                return;

                            if (id == 1)
                            {
                                safe->chooser = std::make_unique<juce::FileChooser> ("Load Preset", safe->presetFolder, "*.preset");
                                safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                                            [safe] (const juce::FileChooser& fc)
                                                            {
                                                                if (safe != nullptr && fc.getResult() != juce::File())
                                                                    safe->loadUserFile (fc.getResult());
                                                            });
                            }
                            else if (id == 2)
                            {
                                safe->saveUserPreset();
                            }
                            else if (id == 3)
                            {
                                safe->refreshUserPresets();
                            }
                            else if (id >= 5000 && id - 5000 < (int) safe->userPresets.size())
                            {
                                safe->loadUserFile (safe->userPresets[(size_t) (id - 5000)]);
                            }
                            else if (id > 1000)
                            {
                                safe->applyFactory (id - 1001);
                            }
                        });
}