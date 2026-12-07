#pragma once

// The session: transport settings plus a list of pages. A page is an 8-row
// step pattern whose rows mean different things per page kind:
//   Drum        one drum sound per row
//   Melodic     scale degrees, bottom row = root
//   Chord       one chord per row
//   Controller  one CC value per step, shown as a fader per column
// Row 0 is the bottom row on the grid and on screen.

#include "core/Theory.h"

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace mn
{
constexpr int kMaxSteps = 64;
inline constexpr const char* kDefaultPort = "Multinome";   // the app's own virtual MIDI output

enum class PageKind { Drum, Melodic, Chord, Controller };
const char* kindName (PageKind);   // "Drum", ...
bool kindFromName (const std::string&, PageKind&);

// Tap cycles a step through these velocities, then back to off.
constexpr std::array<int, 3> kVelocities { 40, 80, 127 };
int nextVelocity (int v);

struct ChordRow
{
    int root = 60;          // MIDI note
    int type = 0;           // index into chordTypes()
    int inversion = 0;      // 0 = root position
};

struct Note
{
    int note, velocity;
};

struct Page
{
    PageKind kind = PageKind::Melodic;
    std::string name;
    std::string port = kDefaultPort;
    int channel = 1;        // 1-16
    bool mute = false;
    int length = 16;        // steps, 1..kMaxSteps
    bool fitGrids = false;  // length follows the width of the connected grids
    int division = 1;       // 16ths per step: 1, 2, 4, 8, 16
    int gate = 90;          // percent of a step, 5..100

    std::array<std::array<uint8_t, kMaxSteps>, kRows> steps {};   // [row][step] velocity, 0 = off

    // Drum
    std::array<int, kRows> drumNotes = kGmDrumNotes;
    std::array<std::string, kRows> drumNames = gmDrumNames();
    // Melodic
    int root = 48;          // MIDI note of the bottom row
    int scale = 0;          // index into scales()
    // Chord
    std::array<ChordRow, kRows> chords {};
    // Controller
    int cc = 1;
    std::array<int8_t, kMaxSteps> ccValues {};   // -1 = send nothing on this step

    // Playback position (written by the engine, read by the UI).
    int playhead = 0;

    static Page make (PageKind kind, const std::string& name);

    std::vector<Note> notesAt (int step) const;
    std::vector<int> chordNotes (int row) const;
    int melodicNote (int row) const;
    std::string rowLabel (int row) const;

    void clear();
    void setDiatonicChords (int keyRoot, int scaleIdx);   // 8 rows: degrees I..VII + I' as triads

    juce::var toVar() const;
    static Page fromVar (const juce::var&);
};

enum class ClockMode { Internal, Send, Receive };

struct Session
{
    double bpm = 120.0;
    int swing = 50;          // percent, 50 = straight, up to 75
    ClockMode clock = ClockMode::Internal;
    std::vector<Page> pages;
    int current = 0;

    static Session makeDefault();

    // Pages that follow the grids take the surface width as their length
    // (up to kMaxSteps). Returns true if any length changed.
    bool fitToSurface (int width);

    juce::var toVar() const;
    static Session fromVar (const juce::var&);

    juce::String toJson() const;
    static bool fromJson (const juce::String&, Session& out, juce::String& error);
};

// Controller page helpers: a fader of 8 rows over 0-127.
int ccToRow (int value);   // 0..7
int rowToCc (int row);     // 0..127
} // namespace mn
