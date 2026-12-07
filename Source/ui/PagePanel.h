#pragma once

// Settings for the current page: the common ones (name, MIDI out, channel,
// length, division, gate, mute) and the ones for its kind (drum sounds,
// root and scale, chords, CC number).
//
// Edits go through onEdit, which applies them to the live page under the
// engine's lock. sync() refreshes the controls from the page without
// rebuilding them.

#include "core/Session.h"
#include "ui/Look.h"

#include <functional>

namespace ui
{
class PagePanel : public juce::Component
{
public:
    std::function<void (std::function<void (mn::Page&)>)> onEdit;
    std::function<void()> onPortsChanged;   // a port or channel changed: end sounding notes
    std::function<void()> onSendCc;         // controller page: send its CC once, for MIDI mapping

    // Rebuilds when the page index, kind or port list changed; otherwise just syncs values.
    void show (int index, const mn::Page&, const juce::StringArray& ports);

    int contentHeight() const;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        int section;
        std::unique_ptr<juce::Label> label;
        std::vector<juce::Component*> comps;
        std::vector<float> widths;   // relative
    };

    void rebuild (const mn::Page&);
    void sync (const mn::Page&);
    void edit (std::function<void (mn::Page&)> f) { if (onEdit) onEdit (std::move (f)); }

    template <typename C> C* own (std::unique_ptr<C> c)
    {
        auto* raw = c.get();
        addAndMakeVisible (*raw);
        owned.push_back (std::move (c));
        return raw;
    }
    void addRow (int section, const juce::String& label, std::vector<juce::Component*> comps, std::vector<float> widths = {});
    juce::ComboBox* combo (const juce::StringArray& items, int firstId = 1);
    juce::ComboBox* noteCombo (int lo, int hi, bool withNumbers);
    juce::TextEditor* textBox();
    juce::Slider* bar (double lo, double hi, const juce::String& suffix);

    int index = -1;
    mn::PageKind kind = mn::PageKind::Melodic;
    juce::StringArray ports;
    juce::StringArray sections;
    std::vector<juce::Rectangle<float>> sectionRects;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Row> rows;
    std::vector<std::function<void (const mn::Page&)>> syncers;
    int chordKey = 0, chordScale = 0;
};
} // namespace ui
