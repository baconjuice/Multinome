#pragma once

// What happens on each 16th note: which MIDI messages each page sends and
// when its notes end. Plain logic, no timers or devices, so it can be tested.

#include "core/Session.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mn
{
struct MidiEvent
{
    double delayMs = 0;     // from the step's own time
    int page = 0;
    std::string port;
    uint8_t bytes[3] {};
    int size = 3;

    bool isNoteOn() const { return (bytes[0] & 0xf0) == 0x90 && bytes[2] > 0; }
    bool isNoteOff() const { return (bytes[0] & 0xf0) == 0x80; }
};

// Swing delays every odd 16th. 50 % = straight, 66 % ≈ triplet feel, 75 % = dotted.
double swingOffset (int swingPercent, int64_t sixteenth, double sixteenthMs);

// Plays 16th number `sixteenth` (0 = first after start/reset): moves the
// playheads of the pages whose division lands on it and appends their events.
void playSixteenth (Session&, int64_t sixteenth, double sixteenthMs, std::vector<MidiEvent>& out);

// Pressing a pad on a note page: off -> 40 -> 80 -> 127 -> off.
void cycleStep (Page&, int row, int step);
// Pressing a pad on a controller page: sets that column's fader, or turns
// the column off when its top pad is pressed again.
void setFader (Page&, int row, int step);
// A long press clears the pad (or the controller column).
void clearStep (Page&, int row, int step);
// What a press does on any page.
void pressStep (Page&, int row, int step);
} // namespace mn
