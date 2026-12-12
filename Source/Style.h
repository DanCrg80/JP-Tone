#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// =============================================================================
// UI THEME, COLOR PALETTE & CUSTOM LOOK AND FEEL
// =============================================================================
// Visual language: dark window, rounded cards with small uppercase titles,
// single teal accent, arc-ring knobs with a pointer, pill toggles, and frameless value boxes.
namespace pluginStyle
{
    // =============================================================================
    // 1. COLOR PALETTE
    // =============================================================================
    inline juce::Colour C (int r, int g, int b) { return juce::Colour ((juce::uint8) r, (juce::uint8) g, (juce::uint8) b); }

    // Base surfaces, borders, text, and primary accents
    inline const juce::Colour kBg     = C (15, 17, 22),
                            kCard   = C (24, 27, 35),
                            kCardHi = C (33, 37, 48),
                            kLine   = C (42, 48, 62),
                            kTrack  = C (46, 52, 68),
                            kText   = C (233, 236, 243),
                            kDim    = C (139, 148, 168),
                            kAccent = C (54, 209, 196),
                            kBassAccent = C (170, 120, 255),
                            kDeepTeal = C (45, 82, 89),
                            kMeter0 = kDeepTeal,
                            kMeter40 = C (49, 201, 183),
                            kMeter80 = C (242, 118, 17),
                            kMeter100 = C (145, 3, 15),
                            kClipLedEdge = C (64, 0, 5),
                            kAmber  = C (245, 165, 36),
                            kMeterHot = C (255, 116, 124),
                            kPlot   = C (12, 14, 19);

    // =============================================================================
    // 2. PRIMITIVE DRAWING HELPERS (Rounded containers & titled section cards)
    // =============================================================================
    inline void roundBox (juce::Graphics& g, juce::Rectangle<float> r, float corner,
                        juce::Colour fill, juce::Colour edge, float edgeW = 1.0f)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        if (edgeW > 0.f)
        {
            g.setColour (edge);
            g.drawRoundedRectangle (r.reduced (edgeW * 0.5f), corner, edgeW);
        }
    }

    // Draws a rounded card container with a centred uppercase title
    inline void card (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
    {
        roundBox (g, r.toFloat(), 12.f, kCard, kLine);
        g.setColour (kText);
        g.setFont (juce::Font (juce::FontOptions ("Avenir", "Light", 20.f)));
        g.drawText (title.toUpperCase(), r.getX() + 16, r.getY() + 8, r.getWidth() - 32, 20,
                    juce::Justification::centred, false);
    }

    // =============================================================================
    // 3. CUSTOM LOOK AND FEEL
    // =============================================================================
    struct LookAndFeel : juce::LookAndFeel_V4
    {
        LookAndFeel()
        {
            // Labels & frameless knob value boxes
            setColour (juce::Label::textColourId, kDim);
            setColour (juce::Slider::textBoxTextColourId, kText);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxHighlightColourId, kAccent.withAlpha (0.4f));

            // Standard buttons (active/toggled state uses teal fill with dark text)
            setColour (juce::TextButton::buttonColourId, kCard);
            setColour (juce::TextButton::textColourOffId, kText);
            setColour (juce::TextButton::textColourOnId, kBg);

            // ComboBoxes & PopupMenus
            setColour (juce::ComboBox::backgroundColourId, kCard);
            setColour (juce::ComboBox::textColourId, kText);
            setColour (juce::ComboBox::outlineColourId, kLine);
            setColour (juce::ComboBox::arrowColourId, kDim);
            setColour (juce::PopupMenu::backgroundColourId, kCard);
            setColour (juce::PopupMenu::textColourId, kText);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent);
            setColour (juce::PopupMenu::highlightedTextColourId, kBg);

            // TextEditors
            setColour (juce::TextEditor::backgroundColourId, kPlot);
            setColour (juce::TextEditor::textColourId, kText);
            setColour (juce::TextEditor::outlineColourId, kLine);
        }

        // -------------------------------------------------------------------------
        // 3a. Typography
        // -------------------------------------------------------------------------
        static juce::Font valueFont() { return juce::Font (juce::FontOptions (11.0f, juce::Font::plain)); }

        // Knob typography
        static juce::Font knobLabelFont() { return juce::Font (juce::FontOptions ("Avenir", "Light", 20.f)); }
        static juce::Font knobValueFont() { return juce::Font (juce::FontOptions ("Avenir", "Light", 16.f)); }

        // Graph typography
        static juce::Font graphScaleFont() { return juce::Font (juce::FontOptions ("Avenir", "Light", 12.f)); }

        // Preset Bar typography
        juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions ("Avenir", "Light", 20.f)); }
        juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions ("Avenir", "Light", 20.f)); }

        void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                                bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                const juce::String& text, const juce::String& shortcutKeyText,
                                const juce::Drawable* icon, const juce::Colour* textColour) override
        {
            LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, isHighlighted, false, hasSubMenu,
                                               text, shortcutKeyText, icon, textColour);

            if (isSeparator)
                return;

            auto itemArea = area.reduced (1);
            itemArea.reduce (juce::jmin (5, area.getWidth() / 20), 0);
            const auto maxFontHeight = (float) itemArea.getHeight() / 1.3f;
            auto iconArea = itemArea.removeFromLeft (juce::roundToInt (maxFontHeight)).toFloat();

            if (icon != nullptr)
            {
                itemArea.removeFromLeft (juce::roundToInt (maxFontHeight * 0.5f));
            }
            else if (isTicked)
            {
                const auto tickColour = isHighlighted && isActive
                                      ? findColour (juce::PopupMenu::highlightedTextColourId)
                                      : (textColour == nullptr ? findColour (juce::PopupMenu::textColourId)
                                                               : *textColour)
                                            .withMultipliedAlpha (isActive ? 1.0f : 0.5f);
                g.setColour (tickColour);
                const auto tickBounds = iconArea.reduced (iconArea.getWidth() * 0.275f,
                                                          iconArea.getHeight() * 0.125f);
                const auto tick = getTickShape (1.0f);
                g.fillPath (tick, tick.getTransformToScaleToFit (tickBounds, true));
            }

            if (hasSubMenu)
            {
                const auto arrowHeight = 0.6f * getPopupMenuFont().getAscent();
                const auto arrowArea = itemArea.removeFromRight ((int) arrowHeight).toFloat();
                const auto backgroundColour = isHighlighted && isActive
                                            ? findColour (juce::PopupMenu::highlightedBackgroundColourId)
                                            : findColour (juce::PopupMenu::backgroundColourId);
                const auto arrowColour = isHighlighted && isActive
                                       ? findColour (juce::PopupMenu::highlightedTextColourId)
                                       : (textColour == nullptr ? findColour (juce::PopupMenu::textColourId)
                                                                : *textColour)
                                             .withMultipliedAlpha (isActive ? 1.0f : 0.5f);

                g.setColour (backgroundColour);
                g.fillRect (arrowArea.withX (arrowArea.getX() - 2.0f)
                                     .withWidth (arrowArea.getWidth() + 2.0f));

                const auto arrowSize = arrowHeight * 0.75f;
                const auto arrowLeft = arrowArea.getCentreX() - arrowSize * 0.3f;
                const auto centreY = arrowArea.getCentreY();
                juce::Path arrow;
                arrow.startNewSubPath (arrowLeft, centreY - arrowSize * 0.5f);
                arrow.lineTo (arrowLeft + arrowSize * 0.6f, centreY);
                arrow.lineTo (arrowLeft, centreY + arrowSize * 0.5f);
                g.setColour (arrowColour);
                g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved,
                                                            juce::PathStrokeType::rounded));
            }
        }

        // Knob labels and value readouts keep their assigned font.
        juce::Font getLabelFont (juce::Label& l) override
        {
            if (l.getComponentID() == "value" || l.getComponentID() == "knob-label"
                || dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr)
                return l.getFont();

            return juce::Font (juce::FontOptions (12.f));
        }

        // Frameless knob text box; displays a dark plot background and teal border only while editing
        juce::Label* createSliderTextBox (juce::Slider& s) override
        {
            auto* l = LookAndFeel_V4::createSliderTextBox (s);
            l->setJustificationType (juce::Justification::centred);
            l->setFont (knobValueFont());
            l->setColour (juce::Label::textColourId, kText);
            l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::backgroundWhenEditingColourId, kPlot);
            l->setColour (juce::Label::outlineWhenEditingColourId, kAccent);
            l->setColour (juce::TextEditor::textColourId, kText);
            l->setColour (juce::TextEditor::highlightColourId, kAccent.withAlpha (0.45f));
            return l;
        }

        // -------------------------------------------------------------------------
        // 3b. Rotary Knobs (Background arc track + teal value arc + pointer cap)
        // -------------------------------------------------------------------------
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                            float pos, float a0, float a1, juce::Slider& s) override
        {
            const float rad = juce::jmin (w, h) * 0.5f - 4.f;
            const float cx = x + w * 0.5f;
            const float cy = y + h * 0.5f;
            const float ang = a0 + pos * (a1 - a0);
            const bool hot = s.isMouseOverOrDragging();

            // Inactive background track arc
            juce::Path track;
            track.addCentredArc (cx, cy, rad, rad, 0.f, a0, a1, true);
            g.setColour (kTrack);
            g.strokePath (track, juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

            // Active teal value arc
            if (pos > 0.004f)
            {
                juce::Path val;
                val.addCentredArc (cx, cy, rad, rad, 0.f, a0, ang, true);
                g.setColour (hot ? kAccent.brighter (0.25f) : kAccent);
                g.strokePath (val, juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
            }

            // Inner knob cap & indicator pointer line
            const float ir = rad - 8.f;
            g.setColour (hot ? kCardHi.brighter (0.1f) : kCardHi);
            g.fillEllipse (cx - ir, cy - ir, 2 * ir, 2 * ir);
            g.setColour (kLine);
            g.drawEllipse (cx - ir, cy - ir, 2 * ir, 2 * ir, 1.f);

            g.setColour (kText);
            juce::Path pointer;
            pointer.startNewSubPath (cx + std::sin (ang) * ir * 0.35f, cy - std::cos (ang) * ir * 0.35f);
            pointer.lineTo (cx + std::sin (ang) * ir * 0.9f, cy - std::cos (ang) * ir * 0.9f);
            g.strokePath (pointer, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::butt));
        }

        // -------------------------------------------------------------------------
        // 3c. Buttons & ComboBoxes (Pill toggles, rounded buttons & downward chevron)
        // -------------------------------------------------------------------------
        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
        {
            const bool on = b.getToggleState();
            auto r = b.getLocalBounds().toFloat();
            const auto onColour = b.isColourSpecified (juce::ToggleButton::tickColourId)
                                ? b.findColour (juce::ToggleButton::tickColourId) : kAccent;
            roundBox (g, r, r.getHeight() * 0.5f, hover ? kCardHi : kCard, on ? onColour : kLine, on ? 1.5f : 1.f);
            g.setColour (on ? onColour : kDim);
            g.setFont (knobLabelFont());
            g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
        {
            const bool on = b.getToggleState();
            roundBox (g, b.getLocalBounds().toFloat(), 8.f,
                    on ? kAccent : (down ? kAccent.withAlpha (0.3f) : (hover ? kCardHi : kCard)),
                    on ? kAccent : kLine);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (12.f)); }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
        {
            auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h);
            roundBox (g, r, 8.f, kCard, kLine);

            // Downward chevron arrow on the right
            juce::Path p;
            const float cx = w - 14.f, cy = h * 0.5f;
            p.startNewSubPath (cx - 4.f, cy - 2.f);
            p.lineTo (cx, cy + 2.f);
            p.lineTo (cx + 4.f, cy - 2.f);
            g.setColour (kDim);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };
}
