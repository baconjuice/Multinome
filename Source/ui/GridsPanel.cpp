#include "ui/GridsPanel.h"

namespace ui
{
static constexpr int kW = 560, kRowH = 30;

GridsPanel::GridsPanel (mn::SerialOsc& g, mn::OscBridge& o, std::function<void()> onChanged)
    : grids (g), osc (o), changed (std::move (onChanged))
{
    empty = makeLabel ({}, 13.0f);
    empty->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*empty);

    const auto& s = osc.getSettings();
    oscOn.setToggleState (s.enabled, juce::dontSendNotification);
    oscOn.onClick = [this] { applyOsc(); };
    addAndMakeVisible (oscOn);
    for (auto* t : { &listenPort, &sendHost, &sendPort })
    {
        t->setFont (font (13.5f));
        t->setIndents (8, 5);
        t->onReturnKey = t->onFocusLost = [this] { applyOsc(); };
        addAndMakeVisible (*t);
    }
    listenPort.setInputRestrictions (5, "0123456789");
    sendPort.setInputRestrictions (5, "0123456789");
    listenPort.setText (juce::String (s.listenPort), false);
    sendHost.setText (s.sendHost, false);
    sendPort.setText (juce::String (s.sendPort), false);
    listenLabel = makeLabel ("listen on port", 12.5f);
    sendLabel = makeLabel ("send notes to", 12.5f);
    oscStatus = makeLabel ({}, 12.0f, colours::alert);
    oscHelp = makeLabel ("in: /multinome/play  stop  reset  bpm f  page i      out: /multinome/note page note velocity", 11.5f, colours::faint);
    for (auto* l : { listenLabel.get(), sendLabel.get(), oscStatus.get(), oscHelp.get() })
        addAndMakeVisible (*l);

    refresh();
}

void GridsPanel::refresh()
{
    devRows.clear();
    const auto devs = grids.devices();
    for (size_t i = 0; i < devs.size(); ++i)
    {
        const auto& d = devs[i];
        auto r = std::make_unique<DeviceRow>();
        r->id = d.id;
        r->name = makeLabel (d.type.isEmpty() ? juce::String ("grid") : d.type, 14.0f, colours::text);
        r->detail = makeLabel (d.id + (d.ready ? "   " + juce::String (d.width) + " x " + juce::String (d.height) : juce::String ("   ...")), 12.0f);
        r->leds = std::make_unique<juce::ComboBox>();
        r->leds->addItem ("varibright", 1);
        r->leds->addItem ("on / off", 2);
        r->leds->setSelectedId (d.prefs.mono ? 2 : 1, juce::dontSendNotification);
        if (d.fixedLeds)
        {
            r->leds->setEnabled (false);
            r->leds->setTooltip ("This grid's LEDs are on/off only");
        }
        r->rotation = std::make_unique<juce::ComboBox>();
        for (int a = 0; a < 4; ++a)
            r->rotation->addItem ("rotate " + juce::String (a * 90) + juce::String::fromUTF8 ("\xc2\xb0"), a + 1);
        if (d.prefs.rotation >= 0)
            r->rotation->setSelectedId (d.prefs.rotation / 90 + 1, juce::dontSendNotification);
        r->rotation->setTextWhenNothingSelected ("rotate");
        r->rotation->setTooltip ("Turn the grid's layout to match how it sits on your desk");
        r->enabled = std::make_unique<juce::ToggleButton> ("use");
        r->enabled->setToggleState (d.prefs.enabled, juce::dontSendNotification);
        r->left = std::make_unique<juce::TextButton> ("<");
        r->right = std::make_unique<juce::TextButton> (">");
        r->left->setTooltip ("Move this grid left");
        r->right->setTooltip ("Move this grid right");
        r->left->setEnabled (i > 0 && d.prefs.enabled);
        r->right->setEnabled (i + 1 < devs.size() && d.prefs.enabled && devs[i + 1].prefs.enabled);

        const auto id = d.id;
        auto prefsNow = [this, id] {
            for (auto& x : grids.devices())
                if (x.id == id)
                    return x.prefs;
            return mn::SerialOsc::Prefs {};
        };
        auto* raw = r.get();
        r->leds->onChange = [this, raw, id, prefsNow] {
            auto p = prefsNow();
            p.mono = raw->leds->getSelectedId() == 2;
            grids.setPrefs (id, p);
            if (changed) changed();
        };
        r->rotation->onChange = [this, raw, id, prefsNow] {
            auto p = prefsNow();
            p.rotation = (raw->rotation->getSelectedId() - 1) * 90;
            grids.setPrefs (id, p);
            if (changed) changed();
        };
        r->enabled->onClick = [this, raw, id, prefsNow] {
            auto p = prefsNow();
            p.enabled = raw->enabled->getToggleState();
            grids.setPrefs (id, p);
            if (changed) changed();
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<GridsPanel> (this)] { if (sp) sp->refresh(); });
        };
        r->left->onClick = [this, id] {
            grids.move (id, -1);
            if (changed) changed();
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<GridsPanel> (this)] { if (sp) sp->refresh(); });
        };
        r->right->onClick = [this, id] {
            grids.move (id, 1);
            if (changed) changed();
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<GridsPanel> (this)] { if (sp) sp->refresh(); });
        };
        for (juce::Component* c : { (juce::Component*) r->name.get(), (juce::Component*) r->detail.get(), (juce::Component*) r->leds.get(), (juce::Component*) r->rotation.get(),
                                    (juce::Component*) r->enabled.get(), (juce::Component*) r->left.get(), (juce::Component*) r->right.get() })
            addAndMakeVisible (*c);
        devRows.push_back (std::move (r));
    }

    if (devs.empty())
        empty->setText (grids.serialoscAnswered() ? "serialosc is running, but no grids are plugged in."
                                                  : "No answer from serialosc yet. Is it installed and running?\nmonome.org/docs/serialosc/setup",
                        juce::dontSendNotification);
    else
        empty->setText ({}, juce::dontSendNotification);

    const int gridRows = juce::jmax (1, (int) devRows.size());
    setSize (kW, 24 + 38 + gridRows * (kRowH * 2 + 8) + 12 + 210);
    resized();
    repaint();
}

void GridsPanel::applyOsc()
{
    mn::OscBridge::Settings s;
    s.enabled = oscOn.getToggleState();
    s.listenPort = juce::jlimit (1, 65535, listenPort.getText().getIntValue());
    s.sendHost = sendHost.getText().trim().isEmpty() ? juce::String ("127.0.0.1") : sendHost.getText().trim();
    s.sendPort = juce::jlimit (1, 65535, sendPort.getText().getIntValue());
    oscStatus->setText (osc.apply (s), juce::dontSendNotification);
    if (changed) changed();
}

void GridsPanel::resized()
{
    auto area = getLocalBounds().toFloat().reduced (12.0f);
    const int gridRows = juce::jmax (1, (int) devRows.size());
    gridsRect = area.removeFromTop (30.0f + (float) (gridRows * (kRowH * 2 + 8)) + 8.0f);
    area.removeFromTop (12.0f);
    oscRect = area;

    auto g = gridsRect.reduced (14.0f, 0).withTrimmedTop (30.0f);
    if (devRows.empty())
        empty->setBounds (g.toNearestInt());
    for (auto& r : devRows)
    {
        auto line = g.removeFromTop ((float) kRowH * 2);
        g.removeFromTop (8.0f);
        auto right = line.removeFromRight (250.0f);
        r->name->setBounds (line.removeFromTop ((float) kRowH).toNearestInt());
        r->detail->setBounds (line.toNearestInt());
        auto top = right.removeFromTop ((float) kRowH);
        r->right->setBounds (top.removeFromRight (30.0f).toNearestInt());
        top.removeFromRight (4.0f);
        r->left->setBounds (top.removeFromRight (30.0f).toNearestInt());
        top.removeFromRight (8.0f);
        r->leds->setBounds (top.toNearestInt());
        right.removeFromTop (4.0f);
        r->enabled->setBounds (right.removeFromLeft (70.0f).toNearestInt());
        r->rotation->setBounds (right.withTrimmedLeft (8.0f).reduced (0, 1).toNearestInt());
    }

    auto o = oscRect.reduced (14.0f, 0).withTrimmedTop (30.0f);
    oscOn.setBounds (o.removeFromTop ((float) kRowH).toNearestInt());
    o.removeFromTop (8.0f);
    auto l1 = o.removeFromTop ((float) kRowH);
    listenLabel->setBounds (l1.removeFromLeft (110.0f).toNearestInt());
    listenPort.setBounds (l1.removeFromLeft (90.0f).toNearestInt());
    o.removeFromTop (8.0f);
    auto l2 = o.removeFromTop ((float) kRowH);
    sendLabel->setBounds (l2.removeFromLeft (110.0f).toNearestInt());
    sendHost.setBounds (l2.removeFromLeft (160.0f).toNearestInt());
    l2.removeFromLeft (6.0f);
    sendPort.setBounds (l2.removeFromLeft (90.0f).toNearestInt());
    o.removeFromTop (8.0f);
    oscStatus->setBounds (o.removeFromTop ((float) kRowH * 0.7f).toNearestInt());
    oscHelp->setBounds (o.removeFromTop ((float) kRowH).toNearestInt());
}

void GridsPanel::paint (juce::Graphics& g)
{
    drawSection (g, gridsRect, "grids, joined left to right");
    drawSection (g, oscRect, "osc");
}
} // namespace ui
