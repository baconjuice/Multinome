// Core tests: note generation, session files, step timing and grid rendering.

#include "core/GridFrame.h"
#include "core/Sequencer.h"
#include "core/Session.h"

#include <cmath>
#include <cstdio>

using namespace mn;

static int failures = 0, checks = 0;
#define CHECK(cond)                                                                                  \
    do {                                                                                             \
        ++checks;                                                                                    \
        if (! (cond)) { ++failures; std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); }  \
    } while (0)

static bool near (double a, double b) { return std::abs (a - b) < 1e-6; }

static void theory()
{
    CHECK (noteName (60) == "C3");
    CHECK (noteName (36) == "C1");
    CHECK (noteName (61) == "C#3");
    CHECK (scaleIndex ("Dorian") == 2);
    CHECK (scaleIndex ("nope") == -1);
    CHECK (nextVelocity (0) == 40 && nextVelocity (40) == 80 && nextVelocity (80) == 127 && nextVelocity (127) == 0);
    CHECK (ccToRow (0) == 0 && ccToRow (127) == 7 && rowToCc (0) == 0 && rowToCc (7) == 127);
    for (int r = 0; r < kRows; ++r)
        CHECK (ccToRow (rowToCc (r)) == r);
}

static void pages()
{
    auto m = Page::make (PageKind::Melodic, "M");
    m.root = 48;
    m.scale = scaleIndex ("Major");
    CHECK (m.melodicNote (0) == 48 && m.melodicNote (2) == 52 && m.melodicNote (6) == 59 && m.melodicNote (7) == 60);
    m.scale = scaleIndex ("Minor Pentatonic");
    CHECK (m.melodicNote (4) == 58 && m.melodicNote (5) == 60 && m.melodicNote (7) == 65);

    auto d = Page::make (PageKind::Drum, "D");
    CHECK (d.channel == 10);
    d.steps[0][0] = 127;
    d.steps[2][0] = 40;
    auto n = d.notesAt (0);
    CHECK (n.size() == 2 && n[0].note == 36 && n[0].velocity == 127 && n[1].note == 42);
    CHECK (d.notesAt (1).empty());

    auto c = Page::make (PageKind::Chord, "C");
    // C major key from C2: I = C maj, ii = D min, vii = B dim, row 7 = C maj an octave up
    CHECK (c.chords[0].root == 48 && chordTypes()[(size_t) c.chords[0].type].name == std::string ("maj"));
    CHECK (c.chords[1].root == 50 && chordTypes()[(size_t) c.chords[1].type].name == std::string ("min"));
    CHECK (chordTypes()[(size_t) c.chords[6].type].name == std::string ("dim"));
    CHECK (c.chords[7].root == 60);
    CHECK ((c.chordNotes (0) == std::vector<int> { 48, 52, 55 }));
    c.chords[0].inversion = 1;
    CHECK ((c.chordNotes (0) == std::vector<int> { 52, 55, 60 }));
    CHECK (c.rowLabel (0) == "C maj /1");
    c.setDiatonicChords (57, scaleIndex ("Minor"));   // A minor
    CHECK (c.chords[0].root == 57 && chordTypes()[(size_t) c.chords[0].type].name == std::string ("min"));
    CHECK (chordTypes()[(size_t) c.chords[2].type].name == std::string ("maj"));   // C major

    auto k = Page::make (PageKind::Controller, "K");
    CHECK (k.ccValues[0] == -1);
    pressStep (k, 7, 3);
    CHECK (k.ccValues[3] == 127);
    pressStep (k, 7, 3);   // same top pad again: column off
    CHECK (k.ccValues[3] == -1);
    pressStep (k, 2, 3);
    CHECK (k.ccValues[3] == rowToCc (2));
    clearStep (k, 0, 3);
    CHECK (k.ccValues[3] == -1);

    pressStep (m, 1, 1);
    pressStep (m, 1, 1);
    CHECK (m.steps[1][1] == 80);
    clearStep (m, 1, 1);
    CHECK (m.steps[1][1] == 0);
    pressStep (m, 8, 1);   // out of range: ignored
}

static void sessions()
{
    auto s = Session::makeDefault();
    s.bpm = 98.5;
    s.swing = 62;
    s.clock = ClockMode::Send;
    s.current = 2;
    s.pages[0].steps[3][5] = 80;
    s.pages[0].drumNames[1] = "Clap";
    s.pages[0].drumNotes[1] = 39;
    s.pages[1].scale = scaleIndex ("Dorian");
    s.pages[1].root = 50;
    s.pages[1].length = 32;
    s.pages[1].division = 2;
    s.pages[1].mute = true;
    s.pages[1].port = "IAC Bus 1";
    s.pages[2].chords[4] = { 61, chordIndex ("min7"), 2 };
    auto k = Page::make (PageKind::Controller, "Cutoff");
    k.cc = 74;
    k.ccValues[9] = 100;
    s.pages.push_back (k);

    const auto json = s.toJson();
    Session t;
    juce::String err;
    CHECK (Session::fromJson (json, t, err));
    CHECK (t.toJson() == json);
    CHECK (near (t.bpm, 98.5) && t.swing == 62 && t.clock == ClockMode::Send && t.current == 2);
    CHECK (t.pages.size() == 4);
    CHECK (t.pages[0].steps[3][5] == 80 && t.pages[0].drumNames[1] == "Clap" && t.pages[0].drumNotes[1] == 39);
    CHECK (t.pages[1].scale == scaleIndex ("Dorian") && t.pages[1].root == 50 && t.pages[1].length == 32);
    CHECK (t.pages[1].division == 2 && t.pages[1].mute && t.pages[1].port == "IAC Bus 1");
    CHECK (t.pages[2].chords[4].root == 61 && t.pages[2].chords[4].type == chordIndex ("min7") && t.pages[2].chords[4].inversion == 2);
    CHECK (t.pages[3].kind == PageKind::Controller && t.pages[3].cc == 74 && t.pages[3].ccValues[9] == 100 && t.pages[3].ccValues[8] == -1);

    CHECK (! Session::fromJson ("{\"bpm\": 120}", t, err));
    CHECK (! Session::fromJson ("not json", t, err));
}

static void fitting()
{
    auto s = Session::makeDefault();
    CHECK (s.pages[0].fitGrids);
    s.pages[1].fitGrids = false;
    s.pages[1].length = 12;
    s.pages[0].playhead = 20;
    CHECK (s.fitToSurface (24));
    CHECK (s.pages[0].length == 24 && s.pages[2].length == 24 && s.pages[1].length == 12);
    CHECK (! s.fitToSurface (24));   // nothing to change
    CHECK (s.fitToSurface (8));
    CHECK (s.pages[0].length == 8 && s.pages[0].playhead < 8);
    CHECK (! s.fitToSurface (0));    // no grids: keep the lengths
    CHECK (s.pages[0].length == 8);
    CHECK (s.fitToSurface (96));     // wider than a pattern: capped
    CHECK (s.pages[0].length == kMaxSteps);

    // saved and loaded; files without the flag follow the grids
    Session t;
    juce::String err;
    CHECK (Session::fromJson (s.toJson(), t, err));
    CHECK (t.pages[0].fitGrids && ! t.pages[1].fitGrids);
    auto v = s.toVar();
    v["pages"][0].getDynamicObject()->removeProperty ("fitGrids");
    CHECK (Session::fromVar (v).pages[0].fitGrids);
}

static void timing()
{
    CHECK (near (swingOffset (50, 1, 100), 0));
    CHECK (near (swingOffset (75, 0, 100), 0));
    CHECK (near (swingOffset (75, 1, 100), 50));
    CHECK (near (swingOffset (66, 3, 100), 32));

    Session s;
    auto p = Page::make (PageKind::Melodic, "M");
    p.length = 4;
    p.gate = 50;
    p.steps[0][0] = 127;
    p.steps[0][1] = 40;
    p.steps[0][3] = 80;
    s.pages.push_back (p);
    auto q = Page::make (PageKind::Drum, "D");
    q.division = 2;
    q.length = 2;
    q.steps[0][1] = 127;
    s.pages.push_back (q);

    std::vector<MidiEvent> ev;
    playSixteenth (s, 0, 100, ev);
    CHECK (s.pages[0].playhead == 0 && s.pages[1].playhead == 0);
    CHECK (ev.size() == 2 && ev[0].isNoteOn() && ev[0].bytes[1] == 48 && ev[0].bytes[0] == 0x90);
    CHECK (ev[1].isNoteOff() && near (ev[1].delayMs, 50));

    ev.clear();
    playSixteenth (s, 1, 100, ev);   // drum page (division 2) doesn't move
    CHECK (s.pages[0].playhead == 1 && s.pages[1].playhead == 0);
    CHECK (ev.size() == 2 && ev[0].bytes[2] == 40);

    ev.clear();
    playSixteenth (s, 2, 100, ev);
    CHECK (s.pages[1].playhead == 1);
    CHECK (ev.size() == 2 && ev[0].bytes[0] == 0x99 && ev[0].bytes[1] == 36);   // drum on channel 10
    CHECK (near (ev[1].delayMs, 180));   // 90 % gate of 2 sixteenths

    ev.clear();
    playSixteenth (s, 4, 100, ev);   // melodic page wraps (length 4)
    CHECK (s.pages[0].playhead == 0 && s.pages[1].playhead == 0);

    // swing: an odd step is shorter, an even one before it longer
    s.swing = 75;
    s.pages[1].mute = true;
    ev.clear();
    playSixteenth (s, 0, 100, ev);
    CHECK (ev.size() == 2 && near (ev[1].delayMs, 75));   // span 150, 50 % gate
    ev.clear();
    playSixteenth (s, 1, 100, ev);
    CHECK (ev.size() == 2 && near (ev[1].delayMs, 25));   // span 50

    // muted pages move but stay silent
    ev.clear();
    playSixteenth (s, 2, 100, ev);
    CHECK (s.pages[1].playhead == 1);
    for (auto& e : ev)
        CHECK (e.page == 0);

    // controller page
    Session c;
    auto k = Page::make (PageKind::Controller, "K");
    k.cc = 74;
    k.channel = 3;
    k.ccValues[0] = 100;
    c.pages.push_back (k);
    ev.clear();
    playSixteenth (c, 0, 100, ev);
    CHECK (ev.size() == 1 && ev[0].bytes[0] == 0xb2 && ev[0].bytes[1] == 74 && ev[0].bytes[2] == 100);
    ev.clear();
    playSixteenth (c, 1, 100, ev);
    CHECK (ev.empty());

    // chord rows sharing a note send it once
    Session h;
    auto ch = Page::make (PageKind::Chord, "C");
    ch.chords[0] = { 60, chordIndex ("maj"), 0 };   // C E G
    ch.chords[1] = { 64, chordIndex ("min"), 0 };   // E G B
    ch.steps[0][0] = 80;
    ch.steps[1][0] = 127;
    h.pages.push_back (ch);
    ev.clear();
    playSixteenth (h, 0, 100, ev);
    int ons = 0;
    for (auto& e : ev)
        if (e.isNoteOn())
        {
            ++ons;
            if (e.bytes[1] == 64)
                CHECK (e.bytes[2] == 127);   // loudest copy kept
        }
    CHECK (ons == 4);   // C E G B
}

static void grid()
{
    GridLayout l;
    l.setSlots ({ { 8, true }, { 16, false } });
    CHECK (l.totalWidth() == 24 && l.offsetOf (1) == 8);
    int col = -1, row = -1;
    CHECK (l.keyToCell (1, 3, 0, col, row) && col == 11 && row == 7);
    CHECK (l.keyToCell (0, 0, 7, col, row) && col == 0 && row == 0);
    CHECK (! l.keyToCell (0, 8, 0, col, row));
    CHECK (! l.keyToCell (1, 0, 8, col, row));   // lower half of a 256
    CHECK (! l.keyToCell (2, 0, 0, col, row));

    auto p = Page::make (PageKind::Melodic, "M");
    p.length = 16;
    p.steps[0][0] = 127;   // bottom-left
    p.steps[7][1] = 40;
    p.playhead = 1;
    auto lv = renderLevels (p, 8, false);
    CHECK (lv[0 * kRows + 0] == 13);
    CHECK (lv[1 * kRows + 7] == 15);   // note at the playhead
    CHECK (lv[1 * kRows + 0] == 3);    // playhead column
    CHECK (lv[2 * kRows + 0] == 0);

    auto q = quad (lv, 8, 0);
    CHECK (q[7 * 8 + 0] == 13);   // bottom-left pad = last row of the quad
    CHECK (q[0 * 8 + 1] == 15);
    auto m = monoQuad (q);
    CHECK (m[7] == 0x01 && m[0] == 0x02);

    auto mono = renderLevels (p, 8, true);
    CHECK (mono[0 * kRows + 0] == 15);
    CHECK (mono[1 * kRows + 7] == 0);    // inverted at the playhead
    CHECK (mono[1 * kRows + 0] == 15);

    // longer than the surface: the window follows the playhead
    p.length = 32;
    p.playhead = 20;
    CHECK (viewStart (p, 16) == 16 && viewStart (p, 32) == 0 && viewStart (p, 0) == 0);
    p.steps[2][17] = 80;
    lv = renderLevels (p, 16, false);
    CHECK (lv[1 * kRows + 2] == velocityLevel (80));
    // steps past the page length stay dark
    p.length = 4;
    p.playhead = 0;
    p.steps[0][5] = 127;
    lv = renderLevels (p, 8, false);
    CHECK (lv[5 * kRows + 0] == 0);
    // quads past the surface width are blank
    q = quad (lv, 8, 8);
    for (auto v : q)
        CHECK (v == 0);

    auto k = Page::make (PageKind::Controller, "K");
    k.ccValues[2] = 127;
    k.ccValues[3] = 0;
    k.playhead = 5;
    lv = renderLevels (k, 8, false);
    CHECK (lv[2 * kRows + 7] == 11 && lv[2 * kRows + 0] == 4);
    CHECK (lv[3 * kRows + 0] == 11 && lv[3 * kRows + 1] == 0);
}

static void rotation()
{
    for (int deg : { 0, 90, 180, 270 })
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
            {
                int px = -1, py = -1, bx = -1, by = -1;
                rotateToDevice (deg, x, y, px, py);
                CHECK (px >= 0 && px < 8 && py >= 0 && py < 8);
                rotateFromDevice (deg, px, py, bx, by);
                CHECK (bx == x && by == y);   // a press lands where its LED is
            }
    int px = 0, py = 0;
    rotateToDevice (90, 0, 0, px, py);
    CHECK (px == 7 && py == 0);   // top-left goes to top-right, like serialosc's 90
    rotateToDevice (180, 0, 0, px, py);
    CHECK (px == 7 && py == 7);

    std::array<uint8_t, 64> q {};
    q[0] = 15;   // top-left
    auto r = rotateQuad (q, 90);
    CHECK (r[7] == 15 && r[0] == 0);
    CHECK (rotateQuad (rotateQuad (q, 90), 270) == q);
    CHECK (rotateQuad (q, 0) == q);
}

int main()
{
    theory();
    pages();
    sessions();
    fitting();
    timing();
    grid();
    rotation();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
