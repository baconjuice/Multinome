#pragma once

// The main window: transport bar, page tabs, the on-screen grid, the page
// settings and a status line. It also ties the hardware grids and the OSC
// bridge to the engine, and keeps the session saved.

#include "engine/Engine.h"
#include "engine/OscBridge.h"
#include "engine/SerialOsc.h"
#include "ui/GridView.h"
#include "ui/Look.h"
#include "ui/PagePanel.h"
#include "ui/PageTabs.h"

class MainComponent : public juce::Component, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void saveState();   // on quit
    // For headless screenshots (--render): fills the default session with a demo pattern.
    void loadDemo (int page);
    void refreshNow() { frame = 0; timerCallback(); }

private:
    void timerCallback() override;

    void editSession (std::function<void (mn::Session&)> f);
    void editPage (std::function<void (mn::Page&)> f);
    void gridKey (int col, int row, bool down);

    void togglePlay();
    void setClock (mn::ClockMode);
    void updateClockPorts();
    void refreshPorts();
    void addPage (mn::PageKind);
    void renamePage (int i);

    void showFileMenu();
    void newSession();
    void openSession();
    void saveSession (bool saveAs);
    bool loadFile (const juce::File&);
    juce::File autosaveFile() const;
    void updateTitle();

    void showGrids();
    void saveSettings();

    mn::Engine engine;
    mn::SerialOsc grids;
    mn::OscBridge oscBridge;
    mutable juce::ApplicationProperties props;

    juce::TextButton playButton { "play" }, resetButton { "reset" }, clearButton { "clear" };
    juce::TextEditor bpmBox;
    juce::Slider swing { juce::Slider::LinearBar, juce::Slider::TextBoxLeft };
    juce::ComboBox clockMode, clockPort;
    juce::TextButton fileButton { "file" }, gridsButton { "grids" };
    std::unique_ptr<juce::Label> bpmLabel, swingLabel, clockLabel;

    ui::PageTabs tabs;
    ui::GridView gridView;
    ui::PagePanel pagePanel;
    juce::Viewport panelView;
    juce::TooltipWindow tooltips { this, 600 };

    juce::Rectangle<float> topBar, gridArea;
    juce::String status;
    juce::File currentFile;
    bool dirty = false;
    int frame = 0;
    int lastSurface = -1;
    juce::StringArray outPorts, inPorts;
    std::map<int, juce::uint32> keyDown;   // col * 8 + row -> press time
    std::unique_ptr<juce::FileChooser> chooser;
};
