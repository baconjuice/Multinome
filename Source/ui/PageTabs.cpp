#include "ui/PageTabs.h"

namespace ui
{
static const char* kindTag (mn::PageKind k)
{
    switch (k)
    {
        case mn::PageKind::Drum: return "drum";
        case mn::PageKind::Melodic: return "notes";
        case mn::PageKind::Chord: return "chords";
        case mn::PageKind::Controller: return "cc";
    }
    return "";
}

void PageTabs::setTabs (const std::vector<Tab>& t, int cur)
{
    bool same = t.size() == tabs.size() && cur == current;
    for (size_t i = 0; same && i < t.size(); ++i)
        same = t[i].name == tabs[i].name && t[i].kind == tabs[i].kind && t[i].mute == tabs[i].mute;
    tabs = t;
    current = cur;
    if (! same)
        repaint();
}

std::vector<juce::Rectangle<float>> PageTabs::tabRects() const
{
    std::vector<juce::Rectangle<float>> out;
    float x = 0;
    const float h = (float) getHeight();
    const auto f = font (14.0f, true);
    for (auto& t : tabs)
    {
        const float w = juce::jmax (96.0f, juce::GlyphArrangement::getStringWidth (f, t.name) + 64.0f);
        out.push_back ({ x, 0, w, h });
        x += w + 6.0f;
    }
    return out;
}

juce::Rectangle<float> PageTabs::plusRect() const
{
    auto r = tabRects();
    const float x = r.empty() ? 0 : r.back().getRight() + 6.0f;
    return { x, 0, (float) getHeight(), (float) getHeight() };
}

void PageTabs::paint (juce::Graphics& g)
{
    auto rects = tabRects();
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        auto r = rects[i];
        const bool cur = (int) i == current;
        g.setColour (cur ? colours::raised : colours::panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (cur ? colours::faint : colours::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        if (cur)
        {
            g.setColour (colours::amber);
            g.fillRoundedRectangle (r.removeFromBottom (3.0f).reduced (10.0f, 0), 1.5f);
            r = rects[i];
        }
        auto inner = r.reduced (12.0f, 0);
        g.setColour (tabs[i].mute ? colours::faint : (cur ? colours::text : colours::dim));
        g.setFont (font (14.0f, true));
        g.drawText (tabs[i].name, inner.withTrimmedRight (40.0f), juce::Justification::centredLeft, true);
        g.setColour (tabs[i].mute ? colours::alert : colours::faint);
        g.setFont (font (11.0f, true));
        g.drawText (tabs[i].mute ? "mute" : kindTag (tabs[i].kind), inner, juce::Justification::centredRight);
    }
    auto p = plusRect().reduced (0.5f);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (p, 6.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (p, 6.0f, 1.0f);
    g.setColour (colours::dim);
    const auto c = p.getCentre();
    g.fillRect (juce::Rectangle<float> (12.0f, 1.6f).withCentre (c));
    g.fillRect (juce::Rectangle<float> (1.6f, 12.0f).withCentre (c));
}

void PageTabs::mouseDown (const juce::MouseEvent& e)
{
    if (plusRect().contains (e.position))
    {
        juce::PopupMenu m;
        m.addSectionHeader ("add a page");
        m.addItem (1, "Drum  -  a drum sound per row");
        m.addItem (2, "Notes  -  scale degrees per row");
        m.addItem (3, "Chords  -  a chord per row");
        m.addItem (4, "Controller  -  a CC fader per step");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (plusRect().toNearestInt())),
                         [this] (int r) {
                             const mn::PageKind kinds[] { mn::PageKind::Drum, mn::PageKind::Melodic, mn::PageKind::Chord,
                                                          mn::PageKind::Controller };
                             if (r >= 1 && r <= 4 && onAdd)
                                 onAdd (kinds[r - 1]);
                         });
        return;
    }
    auto rects = tabRects();
    for (size_t i = 0; i < rects.size(); ++i)
        if (rects[i].contains (e.position))
        {
            if (e.mods.isPopupMenu())
                showMenu ((int) i);
            else if (onSelect)
                onSelect ((int) i);
            return;
        }
}

void PageTabs::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto rects = tabRects();
    for (size_t i = 0; i < rects.size(); ++i)
        if (rects[i].contains (e.position) && onRename)
            onRename ((int) i);
}

void PageTabs::showMenu (int i)
{
    juce::PopupMenu m;
    m.addItem (1, "Rename...");
    m.addItem (2, "Duplicate");
    m.addItem (3, "Move left", i > 0);
    m.addItem (4, "Move right", i < (int) tabs.size() - 1);
    m.addSeparator();
    m.addItem (5, "Delete", tabs.size() > 1);
    auto rects = tabRects();
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (rects[(size_t) i].toNearestInt())),
                     [this, i] (int r) {
                         if (r == 1 && onRename) onRename (i);
                         if (r == 2 && onDuplicate) onDuplicate (i);
                         if (r == 3 && onMove) onMove (i, -1);
                         if (r == 4 && onMove) onMove (i, 1);
                         if (r == 5 && onDelete) onDelete (i);
                     });
}
} // namespace ui
