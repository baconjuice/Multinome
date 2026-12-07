#include "ui/GridView.h"

#include "core/GridFrame.h"

namespace ui
{
using mn::kRows;

void GridView::setPage (const mn::Page& p, int surfaceWidth, bool isPlaying)
{
    // repaint only when something visible changed
    const bool same = p.kind == page.kind && p.length == page.length && p.playhead == page.playhead && p.steps == page.steps
                      && p.ccValues == page.ccValues && surfaceWidth == surface && isPlaying == playing && p.root == page.root
                      && p.scale == page.scale && p.drumNames == page.drumNames && p.cc == page.cc && p.mute == page.mute;
    bool sameChords = true;
    for (int r = 0; r < kRows && same; ++r)
        sameChords = sameChords && p.chords[(size_t) r].root == page.chords[(size_t) r].root
                     && p.chords[(size_t) r].type == page.chords[(size_t) r].type
                     && p.chords[(size_t) r].inversion == page.chords[(size_t) r].inversion;
    page = p;
    surface = surfaceWidth;
    playing = isPlaying;
    if (! (same && sameChords))
        repaint();
}

GridView::Geometry GridView::geometry() const
{
    Geometry g;
    g.perLine = juce::jmin (32, juce::jmax (1, page.length));
    g.lines = (page.length + g.perLine - 1) / g.perLine;
    auto area = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
    area.removeFromLeft ((float) kLabelWidth);
    area.removeFromTop (20.0f);   // step numbers
    const float n = (float) g.perLine;
    const float wPad = area.getWidth() / (n + (n - 1.0f) * 0.25f + (float) ((g.perLine - 1) / 4) * 0.25f);
    const float rowsTotal = (float) (kRows * g.lines);
    const float lines = (float) g.lines;
    const float hPad = (area.getHeight() - (lines - 1.0f) * 30.0f - 16.0f) / (rowsTotal + (rowsTotal - lines) * 0.25f);
    g.pad = juce::jlimit (8.0f, 44.0f, juce::jmin (wPad, hPad));
    g.gap = g.pad * 0.25f;
    g.blockGap = 30.0f;
    // centre the pads in the area
    const float usedW = (float) g.perLine * g.pad + (float) (g.perLine - 1) * g.gap + (float) ((g.perLine - 1) / 4) * g.gap;
    const float usedH = (float) (kRows * g.lines) * g.pad + (float) ((kRows - 1) * g.lines) * g.gap + (float) (g.lines - 1) * g.blockGap;
    g.x0 = area.getX() + juce::jmax (0.0f, (area.getWidth() - usedW) * 0.5f);
    g.y0 = area.getY() + juce::jmax (0.0f, (area.getHeight() - 16.0f - usedH) * 0.5f);
    return g;
}

juce::Rectangle<float> GridView::Geometry::cell (int step, int row) const
{
    const int line = step / perLine, c = step % perLine;
    const float x = x0 + (float) c * (pad + gap) + (float) (c / 4) * gap;   // a little air every 4 steps
    const float blockH = (float) kRows * pad + (float) (kRows - 1) * gap;
    const float y = y0 + (float) line * (blockH + blockGap) + (float) (kRows - 1 - row) * (pad + gap);
    return { x, y, pad, pad };
}

bool GridView::hit (juce::Point<float> p, int& row, int& step) const
{
    const auto g = geometry();
    for (int s = 0; s < page.length; ++s)
        for (int r = 0; r < kRows; ++r)
            if (g.cell (s, r).expanded (g.gap * 0.5f).contains (p))
                return row = r, step = s, true;
    return false;
}

void GridView::paint (juce::Graphics& g)
{
    const auto geo = geometry();
    // levels for the whole page, as a surface as wide as the page (no windowing on screen)
    mn::Page shown = page;
    auto levels = mn::renderLevels (shown, page.length, false);

    for (int line = 0; line < geo.lines; ++line)
    {
        // row labels, beside each block
        for (int r = 0; r < kRows; ++r)
        {
            auto c = geo.cell (line * geo.perLine, r);
            auto lr = juce::Rectangle<float> (4.0f + 8.0f, c.getY(), (float) kLabelWidth - 14.0f, c.getHeight());
            g.setColour (colours::dim);
            g.setFont (font (juce::jmin (13.0f, geo.pad * 0.55f + 4.0f)));
            g.drawText (juce::String (page.rowLabel (r)), lr, juce::Justification::centredRight, true);
        }
        // step numbers above each block
        for (int c = 0; c < geo.perLine; ++c)
        {
            const int s = line * geo.perLine + c;
            if (s >= page.length || s % 4 != 0)
                continue;
            auto cell = geo.cell (s, kRows - 1);
            g.setColour (s == page.playhead && playing ? colours::amber : colours::faint);
            g.setFont (font (11.0f, true));
            g.drawText (juce::String (s + 1), cell.withY (cell.getY() - 18.0f).withHeight (14.0f).withWidth (40.0f),
                        juce::Justification::centredLeft);
        }
    }

    for (int s = 0; s < page.length; ++s)
        for (int r = 0; r < kRows; ++r)
            drawPad (g, geo.cell (s, r), levels[(size_t) (s * kRows + r)]);

    // the steps the hardware grids are showing
    if (surface > 0 && surface < page.length)
    {
        const int start = mn::viewStart (page, surface);
        const int end = juce::jmin (page.length, start + surface) - 1;
        for (int s = start; s <= end;)
        {
            const int lineEnd = juce::jmin (end, (s / geo.perLine + 1) * geo.perLine - 1);
            auto a = geo.cell (s, 0), b = geo.cell (lineEnd, 0);
            auto bar = juce::Rectangle<float> (a.getX(), a.getBottom() + 6.0f, b.getRight() - a.getX(), 3.0f);
            g.setColour (colours::amber.withAlpha (0.55f));
            g.fillRoundedRectangle (bar, 1.5f);
            s = lineEnd + 1;
        }
    }

    if (page.mute)
    {
        g.setColour (colours::background.withAlpha (0.45f));
        g.fillRect (getLocalBounds().withTrimmedLeft (kLabelWidth));
        g.setColour (colours::alert);
        g.setFont (font (13.0f, true));
        g.drawText ("muted", getLocalBounds().removeFromTop (20).withTrimmedRight (12), juce::Justification::centredRight);
    }
}

void GridView::mouseDown (const juce::MouseEvent& e)
{
    int row = 0, step = 0;
    downRow = downStep = -1;
    if (! hit (e.position, row, step))
        return;
    if (e.mods.isPopupMenu())
    {
        if (onClear)
            onClear (row, step);
        return;
    }
    downRow = row, downStep = step;
    downTime = juce::Time::getMillisecondCounter();
    if (onPress)
        onPress (row, step);
}

void GridView::mouseUp (const juce::MouseEvent&)
{
    if (downRow >= 0 && juce::Time::getMillisecondCounter() - downTime >= 500 && onClear)
        onClear (downRow, downStep);
    downRow = downStep = -1;
}
} // namespace ui
