#pragma once

// Page tabs: one per page, the current one lit. "+" adds a page; right-click
// a tab to rename, duplicate, move or delete it. Double-click renames.

#include "core/Session.h"
#include "ui/Look.h"

#include <functional>

namespace ui
{
class PageTabs : public juce::Component
{
public:
    struct Tab
    {
        juce::String name;
        mn::PageKind kind;
        bool mute;
    };

    void setTabs (const std::vector<Tab>&, int current);

    std::function<void (int)> onSelect;
    std::function<void (mn::PageKind)> onAdd;
    std::function<void (int)> onRename, onDuplicate, onDelete;
    std::function<void (int, int)> onMove;   // index, delta

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    std::vector<juce::Rectangle<float>> tabRects() const;
    juce::Rectangle<float> plusRect() const;
    void showMenu (int i);

    std::vector<Tab> tabs;
    int current = 0;
};
} // namespace ui
