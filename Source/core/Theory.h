#pragma once

// Music tables shared by the pages: scales, chord types, note names and the
// General MIDI drum kit used for a new drum page.

#include <array>
#include <string>
#include <vector>

namespace mn
{
struct Scale
{
    const char* name;
    std::vector<int> intervals;
};

const std::vector<Scale>& scales();
int scaleIndex (const std::string& name);   // -1 when unknown

struct ChordType
{
    const char* name;
    std::vector<int> intervals;
};

const std::vector<ChordType>& chordTypes();
int chordIndex (const std::string& name);   // -1 when unknown

// "C3" style names, with middle C (60) = C3 like Ableton.
std::string noteName (int note);
std::string pitchClassName (int pc);

constexpr int kRows = 8;
constexpr std::array<int, kRows> kGmDrumNotes { 36, 38, 42, 46, 41, 43, 47, 49 };
const std::array<std::string, kRows>& gmDrumNames();
} // namespace mn
