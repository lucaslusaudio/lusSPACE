#pragma once
// Menu de presets, janelinhas de nome/apagar e o canto de redimensionar, nas cores do plugin.

#include "Theme.h"

namespace ui
{
class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::popover);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::headerTextColourId, col::muted);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::onFill);
        setColour (juce::PopupMenu::highlightedTextColourId, col::amber);
        setColour (juce::AlertWindow::backgroundColourId, col::popover);
        setColour (juce::AlertWindow::textColourId, col::text);
        setColour (juce::AlertWindow::outlineColourId, col::border);
        setColour (juce::TextEditor::backgroundColourId, col::ink);
        setColour (juce::TextEditor::textColourId, col::bright);
        setColour (juce::TextEditor::outlineColourId, col::border);
        setColour (juce::TextEditor::focusedOutlineColourId, col::amber);
        setColour (juce::TextEditor::highlightColourId, col::blue);
        setColour (juce::CaretComponent::caretColourId, col::amber);
        setColour (juce::TextButton::buttonColourId, col::pill);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::ComboBox::outlineColourId, col::border);
    }

    juce::Font getPopupMenuFont() override { return font (W::regular, 13); }
    juce::Font getAlertWindowTitleFont() override { return font (W::bold, 15); }
    juce::Font getAlertWindowMessageFont() override { return font (W::regular, 13); }
    juce::Font getAlertWindowFont() override { return font (W::regular, 13); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (W::medium, 13); }

    int getPopupMenuBorderSize() override { return 6; }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (col::popover);
        g.setColour (col::track);
        g.drawRect (0, 0, w, h);
    }
    void getIdealPopupMenuItemSize (const juce::String& s, bool separator, int, int& w, int& h) override
    {
        h = separator ? 11 : 27;
        w = separator ? 50 : juce::roundToInt (textWidth (getPopupMenuFont(), s)) + 70;
    }
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool separator, bool active, bool over, bool ticked,
                            bool sub, const juce::String& s, const juce::String& right, const juce::Drawable*, const juce::Colour*) override
    {
        const auto r = area.toFloat();
        if (separator)
        {
            g.setColour (col::border);
            g.fillRect (r.reduced (6, 0).withSizeKeepingCentre (r.getWidth() - 12, 1));
            return;
        }
        if (over && active) { g.setColour (col::onFill); g.fillRect (r); }
        const auto c = ! active ? col::axis : over || ticked ? col::amber : col::text;
        g.setColour (c);
        const float y = r.getCentreY();
        juce::Path p;
        if (ticked) { p.startNewSubPath (r.getX() + 12, y); p.lineTo (r.getX() + 15, y + 3.2f); p.lineTo (r.getX() + 21, y - 3.8f); }
        if (sub) { p.startNewSubPath (r.getRight() - 16, y - 4); p.lineTo (r.getRight() - 12, y); p.lineTo (r.getRight() - 16, y + 4); }
        g.strokePath (p, juce::PathStrokeType (1.4f));
        text (g, s, r.withTrimmedLeft (30).withTrimmedRight (right.isEmpty() ? 12.0f : 52.0f), getPopupMenuFont(), c);
        text (g, right, r.withTrimmedRight (14), font (W::regular, 11), active ? col::muted : col::axis, juce::Justification::centredRight);
    }
    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& s) override
    {
        text (g, s, area.toFloat().withTrimmedLeft (12), font (W::bold, 10, 0.2f), col::muted);
    }

    void drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging) override
    {
        g.setColour (over || dragging ? col::soft : col::notch);
        const float x = (float) w, y = (float) h, k = (float) juce::jmin (w, h) / 18.0f;
        for (float d : { 14.0f, 10.0f, 6.0f })
            g.drawLine (x - 5 * k, y - d * k, x - d * k, y - 5 * k, 1.2f * k);
    }
};
} // namespace ui
