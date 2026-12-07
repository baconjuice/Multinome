#pragma once

// What the monome grids show. All connected grids are joined left to right
// into one wide 8-row surface. A page longer than that surface is shown a
// window at a time, following the playhead.
//
// LED levels (0-15) on varibright grids:
//   notes        5 / 9 / 13 by velocity
//   note at the playhead 15
//   playhead column 3 on empty pads
//   controller fader: body 4, top 11 (brighter at the playhead)
// Grids with on/off LEDs (40h, older editions) show notes lit and the
// playhead column inverted.

#include "core/Session.h"

#include <array>
#include <cstdint>
#include <vector>

namespace mn
{
struct GridSlot
{
    int width = 8;          // columns
    bool mono = false;      // on/off LEDs only
};

class GridLayout
{
public:
    void setSlots (std::vector<GridSlot> s) { slots = std::move (s); }
    const std::vector<GridSlot>& getSlots() const { return slots; }

    int totalWidth() const;
    int offsetOf (int slot) const;

    // Grid key (x, y with y = 0 at the top) on a slot -> surface column and row
    // (row 0 at the bottom). False for keys outside the 8 rows used.
    bool keyToCell (int slot, int x, int y, int& col, int& row) const;

private:
    std::vector<GridSlot> slots;
};

// First page step shown at surface column 0.
int viewStart (const Page&, int surfaceWidth);

// Levels for a surface `width` columns wide: [col * kRows + row], row 0 = bottom.
std::vector<uint8_t> renderLevels (const Page&, int width, bool mono);

// One 8x8 quad for /grid/led/level/map, row-major from the top-left.
std::array<uint8_t, 64> quad (const std::vector<uint8_t>& levels, int width, int firstCol);
// The same quad as 8 row bitmasks for /grid/led/map (bit 0 = left column).
std::array<uint8_t, 8> monoQuad (const std::array<uint8_t, 64>& q);

int velocityLevel (int velocity);

// Rotation done in the app, for grids whose driver rotates LEDs but not keys
// (the 40h). An 8x8 quad turned by 0/90/180/270 degrees, the same way
// serialosc turns a grid: logical pad (x, y) shows at physical
// toDevice (x, y), and a physical key press maps back with fromDevice.
void rotateToDevice (int degrees, int x, int y, int& px, int& py);
void rotateFromDevice (int degrees, int px, int py, int& x, int& y);
std::array<uint8_t, 64> rotateQuad (const std::array<uint8_t, 64>& q, int degrees);
} // namespace mn
