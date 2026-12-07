#pragma once

// The on-screen grid: the current page drawn as amber pads at the same LED
// levels the hardware shows, with row labels on the left. Pages longer than
// 32 steps wrap onto a second block. A bracket under the pads marks the
// steps the monome grids are showing.
//
// Click a pad = press on the grid. Hold (or right-click) = clear.

#include "core/Session.h"
#include "ui/Look.h"

#include <functional>

namespace ui
{
class GridView : public juce::Component
{
public:
    void setPage (const mn::Page& p, int surfaceWidth, bool playing);

    std::function<void (int row, int step)> onPress, onClear;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Geometry
    {
        int perLine = 16, lines = 1;
        float pad = 20, gap = 6, blockGap = 26, x0 = 0, y0 = 0;
        juce::Rectangle<float> cell (int step, int row) const;
    };
    Geometry geometry() const;
    bool hit (juce::Point<float>, int& row, int& step) const;

    mn::Page page;
    int surface = 0;
    bool playing = false;
    int downRow = -1, downStep = -1;
    juce::uint32 downTime = 0;
    static constexpr int kLabelWidth = 96;
};
} // namespace ui
