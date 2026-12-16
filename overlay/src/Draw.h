#pragma once
// Draws the three kinds of layer: the grid (back), one per track, and the mastering panel.

#include "Canvas.h"
#include "Tracks.h"

namespace dfz
{
struct Layout
{
    static constexpr int width = 1600;
    static constexpr int height = 640;
    static constexpr float left = 104, right = width - 28;
    static constexpr float top = 84, bottom = height - 60;   // legend above, Hz labels below

    /** The level window shown, set from the keyboard. 30 dB tall by default, which is
        the usual reading range; 6 dB is a fine-detail zoom. */
    static float topDb, rangeDb;
    static constexpr float ranges[] = { 6, 30, 60, 90 };
    static float bottomDb() { return topDb - rangeDb; }

    static constexpr int meterWidth = 620;
    static constexpr int meterHeight = 720;

    static constexpr double minHz = 20.0, maxHz = 20000.0;   // the frequency axis shown: 20 Hz to 20 kHz, the usual EQ range
    static float xForFrequency (double hz);
    static float yForDb (float db);
};

void drawGrid (Canvas& c);
void drawTrack (Canvas& c, const Track& t);
void drawMeterPanel (Canvas& c, const TrackStore& store, bool haveMeter);
void drawWaiting (Canvas& c);
} // namespace dfz
