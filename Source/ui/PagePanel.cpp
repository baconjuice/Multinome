#include "ui/PagePanel.h"

namespace ui
{
using mn::kRows;
static constexpr int kRowH = 28, kRowGap = 6, kTitleH = 30, kPad = 14;
static const int kDivisions[] { 1, 2, 4, 8, 16 };

static juce::String ccName (int cc)
{
    switch (cc)
    {
        case 1: return "mod wheel";
        case 2: return "breath";
        case 5: return "portamento";
        case 7: return "volume";
        case 10: return "pan";
        case 11: return "expression";
        case 64: return "sustain";
        case 71: return "resonance";
        case 72: return "release";
        case 73: return "attack";
        case 74: return "cutoff";
        case 91: return "reverb";
        case 93: return "chorus";
        default: return {};
    }
}

// ---------------------------------------------------------------------------
void PagePanel::addRow (int section, const juce::String& label, std::vector<juce::Component*> comps, std::vector<float> widths)
{
    Row r;
    r.section = section;
    r.label = makeLabel (label, 12.5f);
    addAndMakeVisible (*r.label);
    r.comps = std::move (comps);
    r.widths = widths.empty() ? std::vector<float> (r.comps.size(), 1.0f) : std::move (widths);
    rows.push_back (std::move (r));
}

juce::ComboBox* PagePanel::combo (const juce::StringArray& items, int firstId)
{
    auto* c = own (std::make_unique<juce::ComboBox>());
    c->addItemList (items, firstId);
    return c;
}

juce::ComboBox* PagePanel::noteCombo (int lo, int hi, bool withNumbers)
{
    auto* c = own (std::make_unique<juce::ComboBox>());
    for (int n = lo; n <= hi; ++n)
        c->addItem (withNumbers ? juce::String (n) + "  " + mn::noteName (n) : juce::String (mn::noteName (n)), n + 1);
    return c;
}

juce::TextEditor* PagePanel::textBox()
{
    auto* t = own (std::make_unique<juce::TextEditor>());
    t->setFont (font (13.5f));
    t->setIndents (8, 5);
    t->setJustification (juce::Justification::centredLeft);
    return t;
}

juce::Slider* PagePanel::bar (double lo, double hi, const juce::String& suffix)
{
    auto* s = own (std::make_unique<juce::Slider> (juce::Slider::LinearBar, juce::Slider::TextBoxLeft));
    s->setRange (lo, hi, 1.0);
    s->setTextValueSuffix (suffix);
    s->setColour (juce::Slider::textBoxTextColourId, colours::text);
    s->setVelocityBasedMode (false);
    return s;
}

// ---------------------------------------------------------------------------
void PagePanel::show (int idx, const mn::Page& p, const juce::StringArray& portNames)
{
    if (idx != index || p.kind != kind || portNames != ports || owned.empty())
    {
        index = idx;
        kind = p.kind;
        ports = portNames;
        rebuild (p);
    }
    sync (p);
}

void PagePanel::sync (const mn::Page& p)
{
    for (auto& s : syncers)
        s (p);
}

void PagePanel::rebuild (const mn::Page& p)
{
    rows.clear();
    syncers.clear();
    owned.clear();
    sections = { "page", {} };

    // --- common -------------------------------------------------------------
    auto* name = textBox();
    name->onReturnKey = name->onFocusLost = [this, name] {
        const auto t = name->getText().trim().substring (0, 24);
        if (t.isNotEmpty())
            edit ([t] (mn::Page& pg) { pg.name = t.toStdString(); });
    };
    syncers.push_back ([name] (const mn::Page& pg) {
        if (! name->hasKeyboardFocus (true))
            name->setText (pg.name, false);
    });
    addRow (0, "name", { name });

    juce::StringArray portItems = ports;
    if (! portItems.contains (p.port))
        portItems.add (juce::String (p.port) + " (not connected)");
    auto* port = combo (portItems);
    port->onChange = [this, port] {
        const auto t = port->getText().upToFirstOccurrenceOf (" (not connected)", false, false);
        edit ([t] (mn::Page& pg) { pg.port = t.toStdString(); });
        if (onPortsChanged) onPortsChanged();
    };
    syncers.push_back ([port] (const mn::Page& pg) {
        for (int i = 0; i < port->getNumItems(); ++i)
            if (port->getItemText (i).upToFirstOccurrenceOf (" (not connected)", false, false) == juce::String (pg.port))
                port->setSelectedItemIndex (i, juce::dontSendNotification);
    });
    addRow (0, "midi out", { port });

    juce::StringArray chans;
    for (int c = 1; c <= 16; ++c)
        chans.add ("ch " + juce::String (c));
    auto* chan = combo (chans);
    chan->onChange = [this, chan] {
        const int c = chan->getSelectedId();
        edit ([c] (mn::Page& pg) { pg.channel = c; });
        if (onPortsChanged) onPortsChanged();
    };
    syncers.push_back ([chan] (const mn::Page& pg) { chan->setSelectedId (pg.channel, juce::dontSendNotification); });

    auto* mute = own (std::make_unique<juce::ToggleButton> ("mute"));
    mute->onClick = [this, mute] {
        const bool m = mute->getToggleState();
        edit ([m] (mn::Page& pg) { pg.mute = m; });
        if (m && onPortsChanged) onPortsChanged();
    };
    syncers.push_back ([mute] (const mn::Page& pg) { mute->setToggleState (pg.mute, juce::dontSendNotification); });
    addRow (0, "channel", { chan, mute }, { 1.0f, 0.8f });

    auto* len = bar (1, mn::kMaxSteps, " steps");
    len->onValueChange = [this, len] {
        const int v = (int) len->getValue();
        edit ([v] (mn::Page& pg) { pg.length = v; });
    };
    auto* fit = own (std::make_unique<juce::ToggleButton> ("fit grids"));
    fit->setTooltip ("The length follows the width of the connected grids");
    fit->onClick = [this, fit] {
        const bool f = fit->getToggleState();
        edit ([f] (mn::Page& pg) { pg.fitGrids = f; });
    };
    syncers.push_back ([len, fit] (const mn::Page& pg) {
        if (! len->isMouseButtonDown())
            len->setValue (pg.length, juce::dontSendNotification);
        len->setEnabled (! pg.fitGrids);
        fit->setToggleState (pg.fitGrids, juce::dontSendNotification);
    });
    addRow (0, "length", { len, fit }, { 1.0f, 0.8f });

    auto* div = combo ({ "1/16", "1/8", "1/4", "1/2", "1 bar" });
    div->onChange = [this, div] {
        const int d = kDivisions[juce::jlimit (0, 4, div->getSelectedItemIndex())];
        edit ([d] (mn::Page& pg) { pg.division = d; });
    };
    syncers.push_back ([div] (const mn::Page& pg) {
        for (int i = 0; i < 5; ++i)
            if (kDivisions[i] == pg.division)
                div->setSelectedItemIndex (i, juce::dontSendNotification);
    });
    addRow (0, "step size", { div });

    if (p.kind != mn::PageKind::Controller)
    {
        auto* gate = bar (5, 100, " %");
        gate->onValueChange = [this, gate] {
            const int v = (int) gate->getValue();
            edit ([v] (mn::Page& pg) { pg.gate = v; });
        };
        syncers.push_back ([gate] (const mn::Page& pg) {
            if (! gate->isMouseButtonDown())
                gate->setValue (pg.gate, juce::dontSendNotification);
        });
        addRow (0, "gate", { gate });
    }

    // --- per kind -----------------------------------------------------------
    juce::StringArray scaleNames;
    for (auto& s : mn::scales())
        scaleNames.add (s.name);

    switch (p.kind)
    {
        case mn::PageKind::Drum:
        {
            sections.set (1, "drum sounds");
            for (int r = kRows - 1; r >= 0; --r)
            {
                auto* nm = textBox();
                nm->onReturnKey = nm->onFocusLost = [this, nm, r] {
                    const auto t = nm->getText().trim().substring (0, 12);
                    edit ([t, r] (mn::Page& pg) { pg.drumNames[(size_t) r] = t.toStdString(); });
                };
                auto* note = noteCombo (0, 127, true);
                note->onChange = [this, note, r] {
                    const int n = note->getSelectedId() - 1;
                    edit ([n, r] (mn::Page& pg) { pg.drumNotes[(size_t) r] = n; });
                };
                syncers.push_back ([nm, note, r] (const mn::Page& pg) {
                    if (! nm->hasKeyboardFocus (true))
                        nm->setText (pg.drumNames[(size_t) r], false);
                    note->setSelectedId (pg.drumNotes[(size_t) r] + 1, juce::dontSendNotification);
                });
                addRow (1, "row " + juce::String (r + 1), { nm, note }, { 1.0f, 0.9f });
            }
            break;
        }
        case mn::PageKind::Melodic:
        {
            sections.set (1, "notes");
            auto* root = noteCombo (12, 96, false);
            root->onChange = [this, root] {
                const int n = root->getSelectedId() - 1;
                edit ([n] (mn::Page& pg) { pg.root = n; });
            };
            syncers.push_back ([root] (const mn::Page& pg) { root->setSelectedId (pg.root + 1, juce::dontSendNotification); });
            addRow (1, "bottom row", { root });

            auto* scale = combo (scaleNames);
            scale->onChange = [this, scale] {
                const int s = scale->getSelectedItemIndex();
                edit ([s] (mn::Page& pg) { pg.scale = s; });
            };
            syncers.push_back ([scale] (const mn::Page& pg) { scale->setSelectedItemIndex (pg.scale, juce::dontSendNotification); });
            addRow (1, "scale", { scale });
            break;
        }
        case mn::PageKind::Chord:
        {
            sections.set (1, "chords");
            juce::StringArray keys;
            for (int k = 0; k < 12; ++k)
                keys.add (mn::pitchClassName (k));
            auto* key = combo (keys);
            key->setSelectedItemIndex (chordKey, juce::dontSendNotification);
            key->onChange = [this, key] { chordKey = key->getSelectedItemIndex(); };
            auto* scale = combo (scaleNames);
            scale->setSelectedItemIndex (chordScale, juce::dontSendNotification);
            scale->onChange = [this, scale] { chordScale = scale->getSelectedItemIndex(); };
            auto* fill = own (std::make_unique<juce::TextButton> ("fill"));
            fill->setTooltip ("Set the 8 rows to the key's chords: I to VII, then I an octave up");
            fill->onClick = [this] {
                const int k = 48 + chordKey, s = chordScale;
                edit ([k, s] (mn::Page& pg) { pg.setDiatonicChords (k, s); });
            };
            addRow (1, "key", { key, scale, fill }, { 0.55f, 1.3f, 0.6f });

            juce::StringArray types;
            for (auto& c : mn::chordTypes())
                types.add (c.name);
            for (int r = kRows - 1; r >= 0; --r)
            {
                auto* root = noteCombo (24, 96, false);
                root->onChange = [this, root, r] {
                    const int n = root->getSelectedId() - 1;
                    edit ([n, r] (mn::Page& pg) { pg.chords[(size_t) r].root = n; });
                };
                auto* type = combo (types);
                type->onChange = [this, type, r] {
                    const int t = type->getSelectedItemIndex();
                    edit ([t, r] (mn::Page& pg) { pg.chords[(size_t) r].type = t; });
                };
                auto* inv = combo ({ "root", "inv 1", "inv 2", "inv 3" });
                inv->onChange = [this, inv, r] {
                    const int i = inv->getSelectedItemIndex();
                    edit ([i, r] (mn::Page& pg) { pg.chords[(size_t) r].inversion = i; });
                };
                syncers.push_back ([root, type, inv, r] (const mn::Page& pg) {
                    const auto& c = pg.chords[(size_t) r];
                    root->setSelectedId (c.root + 1, juce::dontSendNotification);
                    type->setSelectedItemIndex (c.type, juce::dontSendNotification);
                    inv->setSelectedItemIndex (c.inversion, juce::dontSendNotification);
                });
                addRow (1, "row " + juce::String (r + 1), { root, type, inv }, { 0.8f, 0.9f, 0.8f });
            }
            break;
        }
        case mn::PageKind::Controller:
        {
            sections.set (1, "controller");
            juce::StringArray ccs;
            for (int c = 0; c < 128; ++c)
            {
                const auto n = ccName (c);
                ccs.add ("CC " + juce::String (c) + (n.isEmpty() ? "" : "  " + n));
            }
            auto* cc = combo (ccs);
            cc->onChange = [this, cc] {
                const int c = cc->getSelectedItemIndex();
                edit ([c] (mn::Page& pg) { pg.cc = c; });
            };
            syncers.push_back ([cc] (const mn::Page& pg) { cc->setSelectedItemIndex (pg.cc, juce::dontSendNotification); });
            auto* learn = own (std::make_unique<juce::TextButton> ("map"));
            learn->setTooltip ("Sends this CC once, so you can map it in your DAW: turn on MIDI Map mode, click the control, then press this");
            learn->onClick = [this] { if (onSendCc) onSendCc(); };
            addRow (1, "sends", { cc, learn }, { 1.0f, 0.32f });
            auto* hint = own (makeLabel ("Each column is a fader. Press a pad to set the value; press the top pad again to send nothing on that step. Map sends the CC once for your DAW's MIDI map.", 12.0f));
            hint->setJustificationType (juce::Justification::topLeft);
            hint->setMinimumHorizontalScale (1.0f);
            addRow (1, {}, { hint });
            break;
        }
    }
    setSize (getWidth(), contentHeight());
    resized();
    repaint();
}

static bool isTall (const std::vector<juce::Component*>& comps)
{
    return comps.size() == 1 && dynamic_cast<juce::Label*> (comps[0]) != nullptr;
}

int PagePanel::contentHeight() const
{
    int h = 0;
    for (int s = 0; s < sections.size(); ++s)
    {
        int n = 0;
        for (auto& r : rows)
            n += r.section == s ? (isTall (r.comps) ? 2 : 1) : 0;
        if (n > 0)
            h += kTitleH + n * (kRowH + kRowGap) + kPad - kRowGap + 4 + 12;
    }
    return h;
}

// ---------------------------------------------------------------------------
void PagePanel::resized()
{
    sectionRects.clear();
    auto area = getLocalBounds().toFloat();
    for (int s = 0; s < sections.size(); ++s)
    {
        int n = 0;
        for (auto& r : rows)
            n += r.section == s ? (isTall (r.comps) ? 2 : 1) : 0;
        if (n == 0)
            continue;
        const float h = (float) (kTitleH + n * (kRowH + kRowGap) + kPad - kRowGap + 4);
        sectionRects.push_back (area.removeFromTop (h));
        area.removeFromTop (12.0f);

        auto inner = sectionRects.back().reduced ((float) kPad, 0).withTrimmedTop ((float) kTitleH);
        for (auto& r : rows)
        {
            if (r.section != s)
                continue;
            const bool tall = isTall (r.comps);
            auto line = inner.removeFromTop ((float) (tall ? kRowH * 2 + kRowGap : kRowH));
            inner.removeFromTop ((float) kRowGap);
            if (r.label->getText().isNotEmpty())
                r.label->setBounds (line.removeFromLeft (78.0f).toNearestInt());
            else
                r.label->setBounds ({});
            float total = 0;
            for (auto w : r.widths)
                total += w;
            const float gap = 6.0f, avail = line.getWidth() - gap * (float) (r.comps.size() - 1);
            for (size_t i = 0; i < r.comps.size(); ++i)
            {
                const float w = avail * r.widths[i] / total;
                r.comps[i]->setBounds (line.removeFromLeft (w).toNearestInt());
                line.removeFromLeft (gap);
            }
        }
    }
}

void PagePanel::paint (juce::Graphics& g)
{
    int k = 0;
    for (int s = 0; s < sections.size() && k < (int) sectionRects.size(); ++s)
    {
        bool any = false;
        for (auto& r : rows)
            any = any || r.section == s;
        if (any)
            drawSection (g, sectionRects[(size_t) k++], sections[s]);
    }
}
} // namespace ui
