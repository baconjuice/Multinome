#include "core/Sequencer.h"

#include <algorithm>

namespace mn
{
double swingOffset (int swingPercent, int64_t sixteenth, double sixteenthMs)
{
    if ((sixteenth & 1) == 0)
        return 0.0;
    return (std::clamp (swingPercent, 50, 75) - 50) / 50.0 * sixteenthMs;
}

void playSixteenth (Session& s, int64_t k, double S, std::vector<MidiEvent>& out)
{
    for (int pi = 0; pi < (int) s.pages.size(); ++pi)
    {
        auto& p = s.pages[(size_t) pi];
        const int d = std::max (1, p.division);
        if (k % d != 0)
            continue;
        const int step = (int) ((k / d) % std::max (1, p.length));
        p.playhead = step;
        if (p.mute)
            continue;

        const uint8_t ch = (uint8_t) (std::clamp (p.channel, 1, 16) - 1);
        // Time until this page's next step, with swing on both ends.
        const double span = d * S + swingOffset (s.swing, k + d, S) - swingOffset (s.swing, k, S);

        if (p.kind == PageKind::Controller)
        {
            const int v = p.ccValues[(size_t) step];
            if (v >= 0)
            {
                MidiEvent e;
                e.page = pi;
                e.port = p.port;
                e.bytes[0] = (uint8_t) (0xb0 | ch), e.bytes[1] = (uint8_t) p.cc, e.bytes[2] = (uint8_t) v;
                out.push_back (e);
            }
            continue;
        }

        // A note ends at the gate, and always a little before the next step
        // so a repeated note retriggers cleanly.
        const double len = std::max (1.0, std::min (span * p.gate / 100.0, span - 1.0));
        auto notes = p.notesAt (step);
        // The same note twice in one step (chords that share notes) plays once.
        std::sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.note < b.note || (a.note == b.note && a.velocity > b.velocity); });
        notes.erase (std::unique (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.note == b.note; }), notes.end());
        for (auto& n : notes)
        {
            MidiEvent on;
            on.page = pi;
            on.port = p.port;
            on.bytes[0] = (uint8_t) (0x90 | ch), on.bytes[1] = (uint8_t) n.note, on.bytes[2] = (uint8_t) n.velocity;
            out.push_back (on);
            MidiEvent off = on;
            off.delayMs = len;
            off.bytes[0] = (uint8_t) (0x80 | ch), off.bytes[2] = 0;
            out.push_back (off);
        }
    }
}

void cycleStep (Page& p, int row, int step)
{
    auto& v = p.steps[(size_t) row][(size_t) step];
    v = (uint8_t) nextVelocity (v);
}

void setFader (Page& p, int row, int step)
{
    auto& v = p.ccValues[(size_t) step];
    v = (int8_t) ((v >= 0 && ccToRow (v) == row) ? -1 : rowToCc (row));
}

void clearStep (Page& p, int row, int step)
{
    if (p.kind == PageKind::Controller)
        p.ccValues[(size_t) step] = -1;
    else
        p.steps[(size_t) row][(size_t) step] = 0;
}

void pressStep (Page& p, int row, int step)
{
    if (row < 0 || row >= kRows || step < 0 || step >= kMaxSteps)
        return;
    if (p.kind == PageKind::Controller)
        setFader (p, row, step);
    else
        cycleStep (p, row, step);
}
} // namespace mn
