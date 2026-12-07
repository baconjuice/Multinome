#include "core/Theory.h"

namespace mn
{
const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s {
        { "Major", { 0, 2, 4, 5, 7, 9, 11 } },
        { "Minor", { 0, 2, 3, 5, 7, 8, 10 } },
        { "Dorian", { 0, 2, 3, 5, 7, 9, 10 } },
        { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 } },
        { "Lydian", { 0, 2, 4, 6, 7, 9, 11 } },
        { "Mixolydian", { 0, 2, 4, 5, 7, 9, 10 } },
        { "Locrian", { 0, 1, 3, 5, 6, 8, 10 } },
        { "Harmonic Minor", { 0, 2, 3, 5, 7, 8, 11 } },
        { "Minor Pentatonic", { 0, 3, 5, 7, 10 } },
        { "Major Pentatonic", { 0, 2, 4, 7, 9 } },
        { "Blues", { 0, 3, 5, 6, 7, 10 } },
        { "Whole Tone", { 0, 2, 4, 6, 8, 10 } },
        { "Chromatic", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    };
    return s;
}

int scaleIndex (const std::string& name)
{
    const auto& s = scales();
    for (size_t i = 0; i < s.size(); ++i)
        if (name == s[i].name)
            return (int) i;
    return -1;
}

const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> c {
        { "maj", { 0, 4, 7 } },     { "min", { 0, 3, 7 } },      { "dim", { 0, 3, 6 } },
        { "aug", { 0, 4, 8 } },     { "sus2", { 0, 2, 7 } },     { "sus4", { 0, 5, 7 } },
        { "7", { 0, 4, 7, 10 } },   { "maj7", { 0, 4, 7, 11 } }, { "min7", { 0, 3, 7, 10 } },
        { "m7b5", { 0, 3, 6, 10 } }, { "dim7", { 0, 3, 6, 9 } }, { "add9", { 0, 4, 7, 14 } },
        { "min9", { 0, 3, 7, 10, 14 } }, { "maj9", { 0, 4, 7, 11, 14 } }, { "power", { 0, 7, 12 } },
    };
    return c;
}

int chordIndex (const std::string& name)
{
    const auto& c = chordTypes();
    for (size_t i = 0; i < c.size(); ++i)
        if (name == c[i].name)
            return (int) i;
    return -1;
}

std::string pitchClassName (int pc)
{
    static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((pc % 12) + 12) % 12];
}

std::string noteName (int note)
{
    return pitchClassName (note) + std::to_string (note / 12 - 2);
}

const std::array<std::string, kRows>& gmDrumNames()
{
    static const std::array<std::string, kRows> n { "Kick", "Snare", "Cl Hat", "Op Hat", "Lo Tom", "Mid Tom", "Hi Tom", "Crash" };
    return n;
}
} // namespace mn
