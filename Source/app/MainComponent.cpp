#include "app/MainComponent.h"

#include "core/GridFrame.h"
#include "ui/GridsPanel.h"

using namespace ui;

static const char* kFileExt = ".multinome";

MainComponent::MainComponent()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Multinome";
    o.filenameSuffix = ".settings";
    o.folderName = "Multinome";
    o.osxLibrarySubFolder = "Application Support";
    props.setStorageParameters (o);
    auto* settings = props.getUserSettings();

    // --- transport -----------------------------------------------------------
    playButton.setClickingTogglesState (false);
    playButton.onClick = [this] { togglePlay(); };
    playButton.setTooltip ("Start / stop (space)");
    resetButton.onClick = [this] { engine.reset(); };
    resetButton.setTooltip ("Back to step 1 on every page");
    clearButton.onClick = [this] {
        editPage ([] (mn::Page& p) { p.clear(); });
    };
    clearButton.setTooltip ("Clear every step on this page");

    bpmLabel = makeLabel ("bpm");
    swingLabel = makeLabel ("swing");
    clockLabel = makeLabel ("clock");
    bpmBox.setFont (font (17.0f, true));
    bpmBox.setJustification (juce::Justification::centred);
    bpmBox.setInputRestrictions (6, "0123456789.");
    bpmBox.setTooltip ("Type a tempo (20-300) and press return");
    bpmBox.onReturnKey = bpmBox.onFocusLost = [this] {
        const double v = bpmBox.getText().getDoubleValue();
        if (v >= 20.0 && v <= 300.0)
            editSession ([v] (mn::Session& s) { s.bpm = std::round (v * 10.0) / 10.0; });
        bpmBox.setText ({}, false);   // refilled by the timer
        if (bpmBox.hasKeyboardFocus (false))
            unfocusAllComponents();
    };
    swing.setRange (50, 75, 1);
    swing.setTextValueSuffix (" %");
    swing.setTooltip ("Delays every other 16th. 50 % = straight, 66 % = triplet feel");
    swing.onValueChange = [this] {
        const int v = (int) swing.getValue();
        editSession ([v] (mn::Session& s) { s.swing = v; });
    };
    clockMode.addItemList ({ "internal", "send", "receive" }, 1);
    clockMode.setTooltip ("internal: own tempo   send: also send MIDI clock   receive: follow MIDI clock");
    clockMode.onChange = [this] {
        const mn::ClockMode modes[] { mn::ClockMode::Internal, mn::ClockMode::Send, mn::ClockMode::Receive };
        setClock (modes[juce::jlimit (0, 2, clockMode.getSelectedItemIndex())]);
    };
    clockPort.onChange = [this] {
        const auto name = clockPort.getText();
        mn::ClockMode mode;
        {
            const juce::ScopedLock sl (engine.lock);
            mode = engine.session.clock;
        }
        if (mode == mn::ClockMode::Receive)
        {
            engine.setClockInput (name);
            props.getUserSettings()->setValue ("clockIn", name);
        }
        else
        {
            engine.setClockOutput (name);
            props.getUserSettings()->setValue ("clockOut", name);
        }
    };
    fileButton.onClick = [this] { showFileMenu(); };
    gridsButton.onClick = [this] { showGrids(); };
    gridsButton.setTooltip ("Connected monome grids, LED types and OSC");

    for (juce::Component* c : { (juce::Component*) &playButton, (juce::Component*) &resetButton, (juce::Component*) &clearButton,
                                (juce::Component*) &bpmBox, (juce::Component*) &swing, (juce::Component*) &clockMode,
                                (juce::Component*) &clockPort, (juce::Component*) &fileButton, (juce::Component*) &gridsButton,
                                (juce::Component*) bpmLabel.get(), (juce::Component*) swingLabel.get(),
                                (juce::Component*) clockLabel.get() })
        addAndMakeVisible (*c);

    // --- pages ---------------------------------------------------------------
    tabs.onSelect = [this] (int i) { editSession ([i] (mn::Session& s) { s.current = i; }); grids.redrawAll(); };
    tabs.onAdd = [this] (mn::PageKind k) { addPage (k); };
    tabs.onRename = [this] (int i) { renamePage (i); };
    tabs.onDuplicate = [this] (int i) {
        editSession ([i] (mn::Session& s) {
            auto p = s.pages[(size_t) i];
            p.name = (juce::String (p.name) + " copy").substring (0, 24).toStdString();
            s.pages.insert (s.pages.begin() + i + 1, p);
            s.current = i + 1;
        });
    };
    tabs.onMove = [this] (int i, int d) {
        editSession ([i, d] (mn::Session& s) {
            const int j = i + d;
            if (j < 0 || j >= (int) s.pages.size())
                return;
            std::swap (s.pages[(size_t) i], s.pages[(size_t) j]);
            if (s.current == i) s.current = j;
            else if (s.current == j) s.current = i;
        });
    };
    tabs.onDelete = [this] (int i) {
        juce::String name;
        {
            const juce::ScopedLock sl (engine.lock);
            name = engine.session.pages[(size_t) i].name;
        }
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("Delete page")
                                          .withMessage ("Delete \"" + name + "\"?").withButton ("Delete", 1).withButton ("Cancel", 0)
                                          .withAssociatedComponent (this),
                                      [this, i] (int r) {
                                                if (r == 0)
                                                    return;
                                                engine.flushNotes();
                                                editSession ([i] (mn::Session& s) {
                                                    if (s.pages.size() <= 1 || i >= (int) s.pages.size())
                                                        return;
                                                    s.pages.erase (s.pages.begin() + i);
                                                    s.current = juce::jlimit (0, (int) s.pages.size() - 1, s.current >= i ? s.current - 1 : s.current);
                                                });
                                      });
    };
    addAndMakeVisible (tabs);

    gridView.onPress = [this] (int row, int step) { editPage ([row, step] (mn::Page& p) { mn::pressStep (p, row, step); }); };
    gridView.onClear = [this] (int row, int step) { editPage ([row, step] (mn::Page& p) { mn::clearStep (p, row, step); }); };
    addAndMakeVisible (gridView);

    pagePanel.onEdit = [this] (std::function<void (mn::Page&)> f) { editPage (std::move (f)); };
    pagePanel.onPortsChanged = [this] { engine.flushNotes(); };
    pagePanel.onSendCc = [this] {
        juce::String port;
        uint8_t msg[3] {};
        {
            const juce::ScopedLock sl (engine.lock);
            const auto& p = engine.session.pages[(size_t) engine.session.current];
            if (p.kind != mn::PageKind::Controller)
                return;
            port = p.port;
            msg[0] = (uint8_t) (0xb0 | (juce::jlimit (1, 16, p.channel) - 1));
            msg[1] = (uint8_t) p.cc;
            msg[2] = 64;
        }
        engine.ports.send (port, msg, 3);
        status = "Sent CC " + juce::String (msg[1]) + " on channel " + juce::String ((msg[0] & 0x0f) + 1) + " to " + port;
    };
    panelView.setViewedComponent (&pagePanel, false);
    panelView.setScrollBarsShown (true, false);
    panelView.setScrollBarThickness (8);
    addAndMakeVisible (panelView);

    // --- grids, OSC ----------------------------------------------------------
    grids.prefsFromVar (juce::JSON::parse (settings->getValue ("grids")));
    grids.onKey = [this] (int col, int row, bool down) { gridKey (col, row, down); };
    grids.onDevicesChanged = [this] { lastSurface = -1; saveSettings(); };

    oscBridge.apply (mn::OscBridge::fromVar (juce::JSON::parse (settings->getValue ("osc"))));
    oscBridge.onPlay = [this] { engine.play(); };
    oscBridge.onStop = [this] { engine.stop(); };
    oscBridge.onReset = [this] { engine.reset(); };
    oscBridge.onBpm = [this] (double v) {
        if (v >= 20.0 && v <= 300.0)
            editSession ([v] (mn::Session& s) { s.bpm = v; });
    };
    oscBridge.onPage = [this] (int i) {
        editSession ([i] (mn::Session& s) {
            if (i >= 0 && i < (int) s.pages.size())
                s.current = i;
        });
    };
    engine.onNote = [this] (int page, int note, int vel) { oscBridge.note (page, note, vel); };

    // --- session -------------------------------------------------------------
    refreshPorts();
    engine.setClockOutput (settings->getValue ("clockOut"));
    engine.setClockInput (settings->getValue ("clockIn"));
    const juce::File last (settings->getValue ("file"));
    if (autosaveFile().existsAsFile())
        loadFile (autosaveFile());
    currentFile = last.existsAsFile() ? last : juce::File();
    dirty = settings->getBoolValue ("dirty", false);
    updateTitle();

    setWantsKeyboardFocus (true);
    setSize (1280, 800);
    timerCallback();
    startTimerHz (60);
}

MainComponent::~MainComponent()
{
    stopTimer();
    engine.stop();
    engine.onNote = nullptr;
}

// ---------------------------------------------------------------------------
juce::File MainComponent::autosaveFile() const
{
    return props.getUserSettings()->getFile().getSiblingFile ("Autosave" + juce::String (kFileExt));
}

void MainComponent::saveState()
{
    juce::String json;
    {
        const juce::ScopedLock sl (engine.lock);
        json = engine.session.toJson();
    }
    autosaveFile().replaceWithText (json);
    auto* s = props.getUserSettings();
    s->setValue ("file", currentFile.getFullPathName());
    s->setValue ("dirty", dirty);
    saveSettings();
}

void MainComponent::saveSettings()
{
    auto* s = props.getUserSettings();
    s->setValue ("grids", juce::JSON::toString (grids.prefsToVar(), true));
    s->setValue ("osc", juce::JSON::toString (oscBridge.toVar(), true));
    s->saveIfNeeded();
}

void MainComponent::editSession (std::function<void (mn::Session&)> f)
{
    {
        const juce::ScopedLock sl (engine.lock);
        f (engine.session);
    }
    if (! dirty)
    {
        dirty = true;
        updateTitle();
    }
}

void MainComponent::editPage (std::function<void (mn::Page&)> f)
{
    editSession ([&f] (mn::Session& s) {
        if (s.current >= 0 && s.current < (int) s.pages.size())
            f (s.pages[(size_t) s.current]);
    });
}

void MainComponent::gridKey (int col, int row, bool down)
{
    const auto now = juce::Time::getMillisecondCounter();
    const int key = col * mn::kRows + row;
    const int width = grids.layout().totalWidth();
    editPage ([&] (mn::Page& p) {
        const int step = mn::viewStart (p, width) + col;
        if (step >= p.length)
            return;
        if (down)
        {
            mn::pressStep (p, row, step);
            keyDown[key] = now;
        }
        else if (auto it = keyDown.find (key); it != keyDown.end())
        {
            if (now - it->second >= 500)
                mn::clearStep (p, row, step);
            keyDown.erase (it);
        }
    });
}

// ---------------------------------------------------------------------------
void MainComponent::togglePlay()
{
    if (engine.isPlaying())
        engine.stop();
    else
        engine.play();
}

void MainComponent::setClock (mn::ClockMode m)
{
    engine.stop();
    editSession ([m] (mn::Session& s) { s.clock = m; });
    updateClockPorts();
}

void MainComponent::updateClockPorts()
{
    mn::ClockMode mode;
    {
        const juce::ScopedLock sl (engine.lock);
        mode = engine.session.clock;
    }
    const auto& list = mode == mn::ClockMode::Receive ? inPorts : outPorts;
    const auto cur = mode == mn::ClockMode::Receive ? engine.getClockInput() : engine.getClockOutput();
    clockPort.clear (juce::dontSendNotification);
    clockPort.addItemList (list, 1);
    if (cur.isNotEmpty() && ! list.contains (cur))
        clockPort.addItem (cur + " (not connected)", list.size() + 1);
    clockPort.setText (cur, juce::dontSendNotification);
    clockPort.setTextWhenNothingSelected (mode == mn::ClockMode::Receive ? "clock from..." : "clock to...");
    clockPort.setVisible (mode != mn::ClockMode::Internal);
    clockMode.setSelectedItemIndex (mode == mn::ClockMode::Send ? 1 : mode == mn::ClockMode::Receive ? 2 : 0, juce::dontSendNotification);
    playButton.setEnabled (mode != mn::ClockMode::Receive);
}

void MainComponent::refreshPorts()
{
    auto outs = engine.ports.outputNames();
    auto ins = mn::MidiPorts::inputNames();
    if (outs != outPorts || ins != inPorts)
    {
        if (outs != outPorts)
            engine.ports.refresh();
        outPorts = outs;
        inPorts = ins;
        updateClockPorts();
        // reopen a clock input that has come back
        if (engine.getClockInput().isNotEmpty())
            engine.setClockInput (engine.getClockInput());
    }
}

void MainComponent::addPage (mn::PageKind k)
{
    const int width = lastSurface;
    editSession ([k, width] (mn::Session& s) {
        const char* base = k == mn::PageKind::Drum ? "Drums" : k == mn::PageKind::Melodic ? "Notes" : k == mn::PageKind::Chord ? "Chords" : "CC";
        int n = 1;
        for (auto& p : s.pages)
            n += p.kind == k ? 1 : 0;
        auto page = mn::Page::make (k, n > 1 ? std::string (base) + " " + std::to_string (n) : std::string (base));
        if (! s.pages.empty())
            page.length = s.pages[(size_t) s.current].length;
        s.pages.push_back (page);
        s.fitToSurface (width);
        s.current = (int) s.pages.size() - 1;
    });
}

void MainComponent::renamePage (int i)
{
    juce::String name;
    {
        const juce::ScopedLock sl (engine.lock);
        if (i < 0 || i >= (int) engine.session.pages.size())
            return;
        name = engine.session.pages[(size_t) i].name;
    }
    auto* w = new juce::AlertWindow ("Rename page", {}, juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", name);
    w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, i] (int r) {
                            const auto t = w->getTextEditorContents ("name").trim().substring (0, 24);
                            if (r == 1 && t.isNotEmpty())
                                editSession ([i, t] (mn::Session& s) {
                                    if (i < (int) s.pages.size())
                                        s.pages[(size_t) i].name = t.toStdString();
                                });
                        }),
                        true);
}

// ---------------------------------------------------------------------------
void MainComponent::showFileMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "New session");
    m.addItem (2, "Open...");
    m.addSeparator();
    m.addItem (3, "Save", currentFile != juce::File());
    m.addItem (4, "Save as...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fileButton), [this] (int r) {
        if (r == 1) newSession();
        if (r == 2) openSession();
        if (r == 3) saveSession (false);
        if (r == 4) saveSession (true);
    });
}

void MainComponent::newSession()
{
    auto go = [this] {
        engine.stop();
        {
            const juce::ScopedLock sl (engine.lock);
            const auto clock = engine.session.clock;
            engine.session = mn::Session::makeDefault();
            engine.session.clock = clock;
        }
        currentFile = juce::File();
        dirty = false;
        grids.redrawAll();
        updateTitle();
    };
    if (! dirty)
        return go();
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("New session")
                                      .withMessage ("Start a new session? Changes since the last save will be lost.")
                                      .withButton ("New", 1).withButton ("Cancel", 0).withAssociatedComponent (this),
                                  [go] (int r) { if (r != 0) go(); });
}

void MainComponent::openSession()
{
    chooser = std::make_unique<juce::FileChooser> ("Open a session", currentFile.exists() ? currentFile : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   juce::String ("*") + kFileExt);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f == juce::File())
            return;
        if (loadFile (f))
        {
            currentFile = f;
            dirty = false;
            updateTitle();
        }
    });
}

bool MainComponent::loadFile (const juce::File& f)
{
    mn::Session s;
    juce::String err;
    if (! mn::Session::fromJson (f.loadFileAsString(), s, err))
    {
        status = f.getFileName() + ": " + err;
        return false;
    }
    if (s.pages.empty())
        s = mn::Session::makeDefault();
    engine.stop();
    {
        const juce::ScopedLock sl (engine.lock);
        engine.session = s;
    }
    grids.redrawAll();
    updateClockPorts();
    return true;
}

void MainComponent::saveSession (bool saveAs)
{
    auto write = [this] (juce::File f) {
        f = f.withFileExtension (kFileExt);
        juce::String json;
        {
            const juce::ScopedLock sl (engine.lock);
            json = engine.session.toJson();
        }
        if (! f.replaceWithText (json))
        {
            status = "Couldn't save " + f.getFullPathName();
            return;
        }
        currentFile = f;
        dirty = false;
        status = "Saved " + f.getFileName();
        updateTitle();
    };
    if (! saveAs && currentFile != juce::File())
        return write (currentFile);
    chooser = std::make_unique<juce::FileChooser> ("Save the session",
                                                   currentFile != juce::File() ? currentFile : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Untitled" + juce::String (kFileExt)),
                                                   juce::String ("*") + kFileExt);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [write] (const juce::FileChooser& fc) {
        if (fc.getResult() != juce::File())
            write (fc.getResult());
    });
}

void MainComponent::updateTitle()
{
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
        w->setName ("Multinome  -  " + (currentFile != juce::File() ? currentFile.getFileNameWithoutExtension() : juce::String ("untitled")) + (dirty ? " *" : ""));
}

void MainComponent::showGrids()
{
    auto panel = std::make_unique<GridsPanel> (grids, oscBridge, [this] { saveSettings(); });
    auto* raw = panel.get();
    grids.onDevicesChanged = [this, sp = juce::Component::SafePointer<GridsPanel> (raw)] {
        lastSurface = -1;
        saveSettings();
        if (sp)
            sp->refresh();
    };
    juce::CallOutBox::launchAsynchronously (std::move (panel), gridsButton.getScreenBounds(), nullptr);
}

// ---------------------------------------------------------------------------
bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey)
        return togglePlay(), true;
    if (k == juce::KeyPress ('s', juce::ModifierKeys::commandModifier, 0))
        return saveSession (false), true;
    if (k == juce::KeyPress ('s', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0))
        return saveSession (true), true;
    if (k == juce::KeyPress ('o', juce::ModifierKeys::commandModifier, 0))
        return openSession(), true;
    const auto c = k.getTextCharacter();
    if (c >= '1' && c <= '9' && ! k.getModifiers().isAnyModifierKeyDown())
    {
        const int i = c - '1';
        editSession ([i] (mn::Session& s) {
            if (i < (int) s.pages.size())
                s.current = i;
        });
        return true;
    }
    return false;
}

void MainComponent::timerCallback()
{
    ++frame;
    mn::Page page;
    std::vector<PageTabs::Tab> tabList;
    int current = 0;
    double bpm = 120;
    int sw = 50;
    mn::ClockMode clock;
    {
        const juce::ScopedLock sl (engine.lock);
        auto& s = engine.session;
        if (s.pages.empty())
            s.pages.push_back (mn::Page::make (mn::PageKind::Melodic, "Notes"));
        s.current = juce::jlimit (0, (int) s.pages.size() - 1, s.current);
        current = s.current;
        page = s.pages[(size_t) current];
        for (auto& p : s.pages)
            tabList.push_back ({ juce::String (p.name), p.kind, p.mute });
        bpm = s.bpm;
        sw = s.swing;
        clock = s.clock;
    }
    const bool playing = engine.isPlaying();

    // hardware grids: the current page, only changed quads go out
    const auto layout = grids.layout();
    const int width = layout.totalWidth();
    if (width != lastSurface)
    {
        lastSurface = width;
        grids.redrawAll();
    }
    // pages set to "fit grids" take the surface width (also after a toggle or a file load)
    bool fitted;
    {
        const juce::ScopedLock sl (engine.lock);
        fitted = engine.session.fitToSurface (width);
        if (fitted)
            page = engine.session.pages[(size_t) current];
    }
    if (fitted && ! dirty)
    {
        dirty = true;
        updateTitle();
    }
    if (width > 0)
        grids.draw (mn::renderLevels (page, width, false), width, mn::renderLevels (page, width, true));

    gridView.setPage (page, width, playing);
    tabs.setTabs (tabList, current);
    playButton.setToggleState (playing, juce::dontSendNotification);
    playButton.setButtonText (playing ? "stop" : "play");

    if (frame % 6 == 1)
    {
        pagePanel.show (current, page, outPorts);
        if (! bpmBox.hasKeyboardFocus (false))
        {
            const double shown = clock == mn::ClockMode::Receive && engine.receivedBpm() > 0 ? engine.receivedBpm() : bpm;
            bpmBox.setText (juce::String (shown, 1), false);
            bpmBox.setReadOnly (clock == mn::ClockMode::Receive);
        }
        if (! swing.isMouseButtonDown())
            swing.setValue (sw, juce::dontSendNotification);
        const auto devs = grids.devices();
        int used = 0;
        for (auto& d : devs)
            used += d.prefs.enabled && d.ready ? 1 : 0;
        gridsButton.setButtonText (used == 0 ? "no grids" : used == 1 ? "1 grid" : juce::String (used) + " grids");
        repaint (getLocalBounds().removeFromBottom (26));
    }
    if (frame % 120 == 0)
        refreshPorts();
    if (frame % 600 == 0 && dirty)
        saveState();   // autosave every 10 s while there are changes
}

// ---------------------------------------------------------------------------
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // the wordmark, with four pads in the grid's levels
    auto logo = topBar.withWidth (190.0f).reduced (18.0f, 0);
    const int lv[] { 15, 5, 9, 3 };
    for (int i = 0; i < 4; ++i)
        drawPad (g, juce::Rectangle<float> (logo.getX() + (float) (i % 2) * 11.0f, logo.getCentreY() - 10.0f + (float) (i / 2) * 11.0f, 9.0f, 9.0f), lv[i]);
    g.setColour (colours::text);
    g.setFont (font (19.0f, true));
    g.drawText ("multinome", logo.withTrimmedLeft (30.0f), juce::Justification::centredLeft);

    g.setColour (colours::line);
    g.fillRect (topBar.removeFromBottom (1.0f));

    drawSection (g, gridArea);

    // status line
    auto st = getLocalBounds().removeFromBottom (26).reduced (18, 0).toFloat();
    g.setFont (font (12.0f));
    g.setColour (colours::faint);
    juce::String left = lastSurface > 0 ? "grid surface " + juce::String (lastSurface) + " x 8" : juce::String ("no grids connected");
    if (! grids.serialoscAnswered())
        left = "waiting for serialosc";
    g.drawText (left, st, juce::Justification::centredLeft);
    g.setColour (status.startsWith ("Couldn't") || status.contains (":") ? colours::alert : colours::dim);
    g.drawText (status, st, juce::Justification::centredRight);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (64);
    topBar = top.toFloat();
    top.removeFromLeft (190);
    top = top.reduced (0, 16);

    auto place = [&] (juce::Component& c, int w, int gap = 8) {
        c.setBounds (top.removeFromLeft (w));
        top.removeFromLeft (gap);
    };
    place (playButton, 76);
    place (resetButton, 64);
    place (clearButton, 64, 26);
    place (*bpmLabel, 32, 4);
    place (bpmBox, 72, 22);
    place (*swingLabel, 42, 4);
    place (swing, 110, 22);
    place (*clockLabel, 40, 4);
    place (clockMode, 100);
    place (clockPort, 180);
    top.removeFromRight (18);
    auto right = top;
    gridsButton.setBounds (right.removeFromRight (96));
    right.removeFromRight (8);
    fileButton.setBounds (right.removeFromRight (64));

    area.removeFromBottom (26);
    area = area.reduced (18, 12);
    tabs.setBounds (area.removeFromTop (36));
    area.removeFromTop (12);

    auto side = area.removeFromRight (360);
    area.removeFromRight (14);
    gridArea = area.toFloat();
    gridView.setBounds (area.reduced (10, 16));

    panelView.setBounds (side);
    pagePanel.setSize (side.getWidth() - 10, pagePanel.contentHeight());
}

// ---------------------------------------------------------------------------
void MainComponent::loadDemo (int page)
{
    const juce::ScopedLock sl (engine.lock);
    auto& s = engine.session;
    s = mn::Session::makeDefault();
    auto& d = s.pages[0];
    for (int i = 0; i < 16; i += 4) d.steps[0][(size_t) i] = 127;
    for (int i = 4; i < 16; i += 8) d.steps[1][(size_t) i] = 127;
    for (int i = 2; i < 16; i += 2) d.steps[2][(size_t) i] = (uint8_t) (i % 4 == 2 ? 80 : 40);
    d.steps[3][14] = 80;
    d.steps[4][11] = 40;
    d.steps[5][13] = 80;
    d.playhead = 6;
    auto& m = s.pages[1];
    const int mel[] { 0, -1, 2, 4, -1, 3, 2, -1, 4, 5, 7, -1, 6, 4, 2, 1 };
    for (int i = 0; i < 16; ++i)
        if (mel[i] >= 0) m.steps[(size_t) mel[i]][(size_t) i] = (uint8_t) (i % 4 == 0 ? 127 : 80);
    m.playhead = 6;
    m.scale = mn::scaleIndex ("Dorian");
    m.root = 50;
    auto& c = s.pages[2];
    c.steps[0][0] = 127; c.steps[5][4] = 80; c.steps[3][8] = 80; c.steps[4][12] = 127; c.steps[4][14] = 40;
    c.playhead = 6;
    auto k = mn::Page::make (mn::PageKind::Controller, "Cutoff");
    k.cc = 74;
    for (int i = 0; i < 16; ++i)
        k.ccValues[(size_t) i] = (int8_t) mn::rowToCc ((i * 3) % 8);
    k.length = 32;
    k.playhead = 6;
    s.pages.push_back (k);
    s.current = juce::jlimit (0, (int) s.pages.size() - 1, page);
}
