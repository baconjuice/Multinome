#include "core/Session.h"

#include <algorithm>
#include <cmath>

namespace mn
{
const char* kindName (PageKind k)
{
    switch (k)
    {
        case PageKind::Drum: return "Drum";
        case PageKind::Melodic: return "Melodic";
        case PageKind::Chord: return "Chord";
        case PageKind::Controller: return "Controller";
    }
    return "Melodic";
}

bool kindFromName (const std::string& s, PageKind& k)
{
    for (auto c : { PageKind::Drum, PageKind::Melodic, PageKind::Chord, PageKind::Controller })
        if (s == kindName (c))
            return k = c, true;
    return false;
}

int nextVelocity (int v)
{
    for (size_t i = 0; i < kVelocities.size(); ++i)
        if (v < kVelocities[i])
            return kVelocities[i];
    return 0;
}

int ccToRow (int value) { return std::clamp ((int) std::lround (value * (kRows - 1) / 127.0), 0, kRows - 1); }
int rowToCc (int row) { return std::clamp ((int) std::lround (row * 127.0 / (kRows - 1)), 0, 127); }

// ---------------------------------------------------------------------------
Page Page::make (PageKind kind, const std::string& name)
{
    Page p;
    p.kind = kind;
    p.name = name;
    p.ccValues.fill (-1);
    p.fitGrids = true;
    if (kind == PageKind::Drum)
        p.channel = 10;
    if (kind == PageKind::Chord)
        p.setDiatonicChords (48, 0);
    return p;
}

void Page::clear()
{
    for (auto& r : steps)
        r.fill (0);
    ccValues.fill (-1);
}

int Page::melodicNote (int row) const
{
    const auto& iv = scales()[(size_t) std::clamp (scale, 0, (int) scales().size() - 1)].intervals;
    const int n = (int) iv.size();
    return std::clamp (root + 12 * (row / n) + iv[(size_t) (row % n)], 0, 127);
}

std::vector<int> Page::chordNotes (int row) const
{
    const auto& c = chords[(size_t) row];
    const auto& iv = chordTypes()[(size_t) std::clamp (c.type, 0, (int) chordTypes().size() - 1)].intervals;
    std::vector<int> notes;
    for (int i : iv)
        notes.push_back (c.root + i);
    const int inv = c.inversion % (int) notes.size();
    for (int i = 0; i < inv; ++i)
        notes[(size_t) i] += 12;
    std::sort (notes.begin(), notes.end());
    for (auto& n : notes)
        n = std::clamp (n, 0, 127);
    return notes;
}

std::vector<Note> Page::notesAt (int step) const
{
    std::vector<Note> out;
    if (kind == PageKind::Controller)
        return out;
    for (int r = 0; r < kRows; ++r)
    {
        const int v = steps[(size_t) r][(size_t) step];
        if (v == 0)
            continue;
        switch (kind)
        {
            case PageKind::Drum: out.push_back ({ drumNotes[(size_t) r], v }); break;
            case PageKind::Melodic: out.push_back ({ melodicNote (r), v }); break;
            case PageKind::Chord:
                for (int n : chordNotes (r))
                    out.push_back ({ n, v });
                break;
            case PageKind::Controller: break;
        }
    }
    return out;
}

std::string Page::rowLabel (int row) const
{
    switch (kind)
    {
        case PageKind::Drum: return drumNames[(size_t) row];
        case PageKind::Melodic: return noteName (melodicNote (row));
        case PageKind::Chord:
        {
            const auto& c = chords[(size_t) row];
            std::string s = pitchClassName (c.root) + " " + chordTypes()[(size_t) c.type].name;
            if (c.inversion > 0)
                s += " /" + std::to_string (c.inversion);
            return s;
        }
        case PageKind::Controller: return std::to_string (rowToCc (row));
    }
    return {};
}

void Page::setDiatonicChords (int keyRoot, int scaleIdx)
{
    const auto& iv = scales()[(size_t) std::clamp (scaleIdx, 0, (int) scales().size() - 1)].intervals;
    const int n = (int) iv.size();
    auto degree = [&] (int d) { return iv[(size_t) (d % n)] + 12 * (d / n); };
    for (int r = 0; r < kRows; ++r)
    {
        const int d = r % n + (r / n) * n;   // row 7 on a 7-note scale = the octave
        const int base = degree (d), third = degree (d + 2) - base, fifth = degree (d + 4) - base;
        std::string type = "maj";
        if (third == 3 && fifth == 7) type = "min";
        else if (third == 3 && fifth == 6) type = "dim";
        else if (third == 4 && fifth == 8) type = "aug";
        else if (third == 2 && fifth == 7) type = "sus2";
        else if (third == 5 && fifth == 7) type = "sus4";
        chords[(size_t) r] = { std::clamp (keyRoot + base, 0, 120), std::max (0, chordIndex (type)), 0 };
    }
}

// ---------------------------------------------------------------------------
static juce::var intArray (const int* v, size_t n)
{
    juce::Array<juce::var> a;
    for (size_t i = 0; i < n; ++i)
        a.add (v[i]);
    return a;
}

juce::var Page::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("kind", kindName (kind));
    o->setProperty ("name", juce::String (name));
    o->setProperty ("port", juce::String (port));
    o->setProperty ("channel", channel);
    o->setProperty ("mute", mute);
    o->setProperty ("length", length);
    o->setProperty ("fitGrids", fitGrids);
    o->setProperty ("division", division);
    o->setProperty ("gate", gate);

    juce::Array<juce::var> rows;
    for (auto& r : steps)
    {
        juce::Array<juce::var> a;
        for (auto v : r)
            a.add ((int) v);
        rows.add (a);
    }
    o->setProperty ("steps", rows);

    switch (kind)
    {
        case PageKind::Drum:
        {
            o->setProperty ("drumNotes", intArray (drumNotes.data(), drumNotes.size()));
            juce::Array<juce::var> names;
            for (auto& s : drumNames)
                names.add (juce::String (s));
            o->setProperty ("drumNames", names);
            break;
        }
        case PageKind::Melodic:
            o->setProperty ("root", root);
            o->setProperty ("scale", scales()[(size_t) scale].name);
            break;
        case PageKind::Chord:
        {
            juce::Array<juce::var> cs;
            for (auto& c : chords)
            {
                auto* co = new juce::DynamicObject();
                co->setProperty ("root", c.root);
                co->setProperty ("type", chordTypes()[(size_t) c.type].name);
                co->setProperty ("inversion", c.inversion);
                cs.add (juce::var (co));
            }
            o->setProperty ("chords", cs);
            break;
        }
        case PageKind::Controller:
        {
            o->setProperty ("cc", cc);
            juce::Array<juce::var> a;
            for (auto v : ccValues)
                a.add ((int) v);
            o->setProperty ("ccValues", a);
            break;
        }
    }
    return juce::var (o);
}

static int clampInt (const juce::var& v, int lo, int hi, int def)
{
    return v.isVoid() ? def : std::clamp ((int) v, lo, hi);
}

Page Page::fromVar (const juce::var& v)
{
    PageKind kind = PageKind::Melodic;
    kindFromName (v["kind"].toString().toStdString(), kind);
    Page p = make (kind, v["name"].toString().toStdString());
    if (v["port"].isString())
        p.port = v["port"].toString().toStdString();
    p.channel = clampInt (v["channel"], 1, 16, p.channel);
    p.mute = (bool) v["mute"];
    p.length = clampInt (v["length"], 1, kMaxSteps, p.length);
    p.fitGrids = v["fitGrids"].isVoid() || (bool) v["fitGrids"];
    p.division = clampInt (v["division"], 1, 16, 1);
    p.gate = clampInt (v["gate"], 5, 100, p.gate);

    if (auto* rows = v["steps"].getArray())
        for (int r = 0; r < std::min (kRows, rows->size()); ++r)
            if (auto* a = (*rows)[r].getArray())
                for (int s = 0; s < std::min (kMaxSteps, a->size()); ++s)
                    p.steps[(size_t) r][(size_t) s] = (uint8_t) std::clamp ((int) (*a)[s], 0, 127);

    if (auto* a = v["drumNotes"].getArray())
        for (int r = 0; r < std::min (kRows, a->size()); ++r)
            p.drumNotes[(size_t) r] = std::clamp ((int) (*a)[r], 0, 127);
    if (auto* a = v["drumNames"].getArray())
        for (int r = 0; r < std::min (kRows, a->size()); ++r)
            p.drumNames[(size_t) r] = (*a)[r].toString().toStdString();

    p.root = clampInt (v["root"], 0, 127, p.root);
    if (v["scale"].isString())
        p.scale = std::max (0, scaleIndex (v["scale"].toString().toStdString()));

    if (auto* a = v["chords"].getArray())
        for (int r = 0; r < std::min (kRows, a->size()); ++r)
        {
            auto& c = p.chords[(size_t) r];
            const auto& cv = (*a)[r];
            c.root = clampInt (cv["root"], 0, 127, c.root);
            c.type = std::max (0, chordIndex (cv["type"].toString().toStdString()));
            c.inversion = clampInt (cv["inversion"], 0, 4, 0);
        }

    p.cc = clampInt (v["cc"], 0, 127, p.cc);
    if (auto* a = v["ccValues"].getArray())
        for (int s = 0; s < std::min (kMaxSteps, a->size()); ++s)
            p.ccValues[(size_t) s] = (int8_t) std::clamp ((int) (*a)[s], -1, 127);
    return p;
}

// ---------------------------------------------------------------------------
static const char* clockName (ClockMode c)
{
    return c == ClockMode::Send ? "send" : c == ClockMode::Receive ? "receive" : "internal";
}

Session Session::makeDefault()
{
    Session s;
    s.pages.push_back (Page::make (PageKind::Drum, "Drums"));
    s.pages.push_back (Page::make (PageKind::Melodic, "Melody"));
    s.pages.push_back (Page::make (PageKind::Chord, "Chords"));
    return s;
}

bool Session::fitToSurface (int width)
{
    if (width <= 0)
        return false;
    const int len = std::min (width, kMaxSteps);
    bool changed = false;
    for (auto& p : pages)
        if (p.fitGrids && p.length != len)
        {
            p.length = len;
            p.playhead %= len;
            changed = true;
        }
    return changed;
}

juce::var Session::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "multinome-session");
    o->setProperty ("version", 1);
    o->setProperty ("bpm", bpm);
    o->setProperty ("swing", swing);
    o->setProperty ("clock", clockName (clock));
    o->setProperty ("current", current);
    juce::Array<juce::var> ps;
    for (auto& p : pages)
        ps.add (p.toVar());
    o->setProperty ("pages", ps);
    return juce::var (o);
}

Session Session::fromVar (const juce::var& v)
{
    Session s;
    s.bpm = v["bpm"].isVoid() ? 120.0 : std::clamp ((double) v["bpm"], 20.0, 300.0);
    s.swing = clampInt (v["swing"], 50, 75, 50);
    const auto c = v["clock"].toString();
    s.clock = c == "send" ? ClockMode::Send : c == "receive" ? ClockMode::Receive : ClockMode::Internal;
    if (auto* ps = v["pages"].getArray())
        for (auto& p : *ps)
            s.pages.push_back (Page::fromVar (p));
    s.current = s.pages.empty() ? 0 : clampInt (v["current"], 0, (int) s.pages.size() - 1, 0);
    return s;
}

juce::String Session::toJson() const
{
    return juce::JSON::toString (toVar(), juce::JSON::FormatOptions{}.withSpacing (juce::JSON::Spacing::multiLine));
}

bool Session::fromJson (const juce::String& text, Session& out, juce::String& error)
{
    juce::var v;
    auto r = juce::JSON::parse (text, v);
    if (r.failed())
        return error = "Not a session file: " + r.getErrorMessage(), false;
    if (v["format"].toString() != "multinome-session")
        return error = "Not a Multinome session file.", false;
    out = fromVar (v);
    return true;
}
} // namespace mn
