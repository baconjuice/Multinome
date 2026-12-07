#pragma once

// The "grids & osc" call-out: the grids serialosc reports, in the order
// they're joined left to right, with their LED type; and the OSC bridge.

#include "engine/OscBridge.h"
#include "engine/SerialOsc.h"
#include "ui/Look.h"

namespace ui
{
class GridsPanel : public juce::Component
{
public:
    GridsPanel (mn::SerialOsc&, mn::OscBridge&, std::function<void()> onChanged);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct DeviceRow
    {
        juce::String id;
        std::unique_ptr<juce::Label> name, detail;
        std::unique_ptr<juce::ComboBox> leds, rotation;
        std::unique_ptr<juce::ToggleButton> enabled;
        std::unique_ptr<juce::TextButton> left, right;
    };

    void applyOsc();

    mn::SerialOsc& grids;
    mn::OscBridge& osc;
    std::function<void()> changed;
    std::vector<std::unique_ptr<DeviceRow>> devRows;
    std::unique_ptr<juce::Label> empty;

    juce::ToggleButton oscOn { "osc remote + note output" };
    juce::TextEditor listenPort, sendHost, sendPort;
    std::unique_ptr<juce::Label> listenLabel, sendLabel, oscStatus, oscHelp;
    juce::Rectangle<float> gridsRect, oscRect;
};
} // namespace ui
