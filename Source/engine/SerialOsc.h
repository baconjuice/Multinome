#pragma once

// monome grids through serialosc, over OSC on localhost.
//
// serialosc listens on 12002 and reports each grid as /serialosc/device or
// /serialosc/add (id, type, port). Each grid gets its own OSC receive port
// and prefix here, so keys and /sys replies can't get mixed up between grids.
// LEDs go out as whole 8x8 quads (/grid/led/level/map, or /grid/led/map with
// row bitmasks for on/off grids), and only when a quad changed.

#include "core/GridFrame.h"

#include <juce_osc/juce_osc.h>

#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace mn
{
class SerialOsc : private juce::OSCReceiver::Listener<juce::OSCReceiver::MessageLoopCallback>, private juce::Timer
{
public:
    struct Prefs
    {
        bool mono = false;      // on/off LEDs
        bool enabled = true;
        int order = 0;          // left to right
        int rotation = -1;      // 0, 90, 180, 270; -1 = keep what serialosc has
    };

    struct Info
    {
        juce::String id, type;
        int width = 0, height = 0;
        bool ready = false;     // size known
        bool fixedLeds = false; // older grid that can only do on/off
        Prefs prefs;
    };

    SerialOsc();

    // Set before construction for headless runs, so they don't take the grids
    // from a Multinome that is already running.
    static inline bool offline = false;

    // 40h kits and the 2007-2010 "series" grids (ids like m64-0123 or m64_0242)
    // have single-brightness LEDs; their drivers only light level 15 from level maps.
    static bool onOffOnly (const juce::String& id, const juce::String& type);
    ~SerialOsc() override;

    // Grids in the order they're joined; disabled grids last.
    std::vector<Info> devices() const;
    GridLayout layout() const;   // enabled + ready grids, left to right
    bool serialoscAnswered() const { return answered; }

    void setPrefs (const juce::String& id, const Prefs&);
    void move (const juce::String& id, int delta);   // reorder
    juce::var prefsToVar() const;
    void prefsFromVar (const juce::var&);

    // Draw a surface (renderLevels output) on the grids. Only changed quads are sent.
    void draw (const std::vector<uint8_t>& levels, int width, const std::vector<uint8_t>& monoLevels);
    void redrawAll();   // next draw sends every quad

    std::function<void (int col, int row, bool down)> onKey;   // surface coordinates
    std::function<void()> onDevicesChanged;

private:
    struct Device;

    void oscMessageReceived (const juce::OSCMessage&) override;
    void timerCallback() override;
    void query();
    void added (const juce::String& id, const juce::String& type, int port);
    void removed (const juce::String& id);
    void deviceMessage (Device&, const juce::OSCMessage&);
    std::vector<Device*> ordered (bool onlyActive) const;
    Prefs& prefsFor (const juce::String& id, const juce::String& type);
    void changed();

    juce::OSCReceiver receiver;
    juce::OSCSender serialosc;
    int listenPort = 0;
    bool answered = false;
    std::vector<std::unique_ptr<Device>> devs;
    std::map<juce::String, Prefs> prefs;
    int nextPrefix = 0;
};
} // namespace mn
