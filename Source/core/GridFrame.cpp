#include "core/GridFrame.h"

#include <algorithm>

namespace mn
{
int GridLayout::totalWidth() const
{
    int w = 0;
    for (auto& s : slots)
        w += s.width;
    return w;
}

int GridLayout::offsetOf (int slot) const
{
    int w = 0;
    for (int i = 0; i < slot && i < (int) slots.size(); ++i)
        w += slots[(size_t) i].width;
    return w;
}

bool GridLayout::keyToCell (int slot, int x, int y, int& col, int& row) const
{
    if (slot < 0 || slot >= (int) slots.size() || x < 0 || x >= slots[(size_t) slot].width || y < 0 || y >= kRows)
        return false;
    col = offsetOf (slot) + x;
    row = kRows - 1 - y;
    return true;
}

int viewStart (const Page& p, int width)
{
    if (width <= 0 || p.length <= width)
        return 0;
    return (p.playhead / width) * width;
}

int velocityLevel (int v)
{
    return std::clamp (1 + v * 12 / 127, 1, 13);
}

std::vector<uint8_t> renderLevels (const Page& p, int width, bool mono)
{
    std::vector<uint8_t> out ((size_t) std::max (0, width) * kRows, 0);
    const int start = viewStart (p, width);
    for (int c = 0; c < width; ++c)
    {
        const int step = start + c;
        if (step >= p.length)
            continue;
        const bool atHead = step == p.playhead;
        for (int r = 0; r < kRows; ++r)
        {
            int level = 0;
            bool lit = false;
            if (p.kind == PageKind::Controller)
            {
                const int v = p.ccValues[(size_t) step];
                if (v >= 0 && r <= ccToRow (v))
                {
                    lit = true;
                    level = r == ccToRow (v) ? 11 : 4;
                    if (atHead)
                        level = std::min (15, level + 4);
                }
            }
            else
            {
                const int v = p.steps[(size_t) r][(size_t) step];
                if (v > 0)
                {
                    lit = true;
                    level = atHead ? 15 : velocityLevel (v);
                }
            }
            if (! lit && atHead)
                level = 3;
            if (mono)
                level = (lit != atHead) ? 15 : 0;
            out[(size_t) (c * kRows + r)] = (uint8_t) level;
        }
    }
    return out;
}

std::array<uint8_t, 64> quad (const std::vector<uint8_t>& levels, int width, int firstCol)
{
    std::array<uint8_t, 64> q {};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
        {
            const int c = firstCol + x, r = kRows - 1 - y;
            if (c >= 0 && c < width)
                q[(size_t) (y * 8 + x)] = levels[(size_t) (c * kRows + r)];
        }
    return q;
}

void rotateToDevice (int degrees, int x, int y, int& px, int& py)
{
    switch (((degrees % 360) + 360) % 360)
    {
        case 90: px = 7 - y; py = x; break;
        case 180: px = 7 - x; py = 7 - y; break;
        case 270: px = y; py = 7 - x; break;
        default: px = x; py = y; break;
    }
}

void rotateFromDevice (int degrees, int px, int py, int& x, int& y)
{
    switch (((degrees % 360) + 360) % 360)
    {
        case 90: x = py; y = 7 - px; break;
        case 180: x = 7 - px; y = 7 - py; break;
        case 270: x = 7 - py; y = px; break;
        default: x = px; y = py; break;
    }
}

std::array<uint8_t, 64> rotateQuad (const std::array<uint8_t, 64>& q, int degrees)
{
    std::array<uint8_t, 64> out {};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
        {
            int px = 0, py = 0;
            rotateToDevice (degrees, x, y, px, py);
            out[(size_t) (py * 8 + px)] = q[(size_t) (y * 8 + x)];
        }
    return out;
}

std::array<uint8_t, 8> monoQuad (const std::array<uint8_t, 64>& q)
{
    std::array<uint8_t, 8> m {};
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            if (q[(size_t) (y * 8 + x)] >= 8)
                m[(size_t) y] = (uint8_t) (m[(size_t) y] | (1 << x));
    return m;
}
} // namespace mn
