#include "Draw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dfz
{
namespace
{
    const Colour white { 1, 1, 1, 1 };
    const Colour green { 0.30f, 0.85f, 0.45f, 1 };
    const Colour amber { 1.00f, 0.72f, 0.20f, 1 };
    const Colour red { 1.00f, 0.30f, 0.30f, 1 };

    std::string fmt (const char* pattern, float v)
    {
        char buf[64];
        std::snprintf (buf, sizeof (buf), pattern, v);
        return buf;
    }

    std::string fmtDb (float v, const char* unit)
    {
        return v <= -199.0f ? std::string ("--") : fmt ("%.1f", v) + unit;
    }

    float luminance (uint32_t argb)
    {
        auto c = Colour::fromArgb (argb);
        return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
    }
}

float Layout::xForFrequency (double hz)
{
    const double t = std::log (hz / minHz) / std::log (maxHz / minHz);
    return (float) (left + t * (right - left));
}

float Layout::topDb = 0.0f;
float Layout::rangeDb = 30.0f;

float Layout::yForDb (float db)
{
    const float t = (topDb - std::clamp (db, bottomDb(), topDb)) / rangeDb;
    return top + t * (bottom - top);
}

void drawGrid (Canvas& c)
{
    using L = Layout;
    c.clear();
    c.fillRoundedRect (0, 0, (float) c.width(), (float) c.height(), 28, { 0.04f, 0.05f, 0.07f, 0.62f });

    // Level lines: 6 dB steps on the standard 30 dB range (minor lines every 3 dB),
    // 1 dB steps on the 6 dB fine-detail zoom, 12 dB steps on the wide ranges.
    const float labelStep = L::rangeDb <= 6 ? 1.0f : (L::rangeDb <= 30 ? 6.0f : 12.0f);
    const float minorStep = labelStep / 2;
    const int steps = (int) std::lround (L::rangeDb / minorStep);

    for (int k = 0; k <= steps; ++k)
    {
        const float db = L::topDb - k * minorStep;
        const float y = L::yForDb (db);
        const bool major = k % 2 == 0;
        c.drawLine ({ L::left, y }, { L::right, y }, 1.2f, white.withAlpha (major ? 0.17f : 0.07f));

        if (major)
        {
            char text[16];
            std::snprintf (text, sizeof (text), "%g", (double) db);
            c.drawText (text, L::left - 14, y + 7, 21, white.withAlpha (0.75f), Align::right);
        }
    }
    c.drawText ("dB", L::left - 14, L::top - 16, 19, white.withAlpha (0.55f), Align::right);

    // Frequency lines: 1-2-5 majors with labels underneath, other decades' steps as minors.
    struct Mark { double hz; const char* label; };
    const Mark majors[] = { { 20, "20" }, { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" },
                            { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" }, { 20000, "20k" } };

    for (double decade = 10; decade <= 10000; decade *= 10)
        for (int m = 1; m <= 9; ++m)
        {
            const double hz = decade * m;
            if (hz < L::minHz || hz > L::maxHz || m == 1 || m == 2 || m == 5)
                continue;
            const float x = L::xForFrequency (hz);
            c.drawLine ({ x, L::top }, { x, L::bottom }, 1.0f, white.withAlpha (0.06f));
        }

    for (auto& mark : majors)
    {
        const float x = L::xForFrequency (mark.hz);
        c.drawLine ({ x, L::top }, { x, L::bottom }, 1.3f, white.withAlpha (0.18f));
        c.drawLine ({ x, L::bottom }, { x, L::bottom + 8 }, 1.6f, white.withAlpha (0.5f));

        // Keep the end labels inside the panel.
        // Keep the end labels inside the plot.
        const Align align = mark.hz <= L::minHz ? Align::left
                          : (mark.hz >= L::maxHz ? Align::right : Align::centre);
        c.drawText (mark.label, x, L::bottom + 34, 23, white.withAlpha (0.85f), align);
    }

    c.drawText ("Hz", L::left - 14, L::bottom + 34, 19, white.withAlpha (0.55f), Align::right);

    // Frame around the plot.
    c.drawPolyline ({ { L::left, L::top }, { L::right, L::top }, { L::right, L::bottom },
                      { L::left, L::bottom }, { L::left, L::top } }, 1.4f, white.withAlpha (0.28f));
}

void drawTrack (Canvas& c, const Track& t)
{
    using L = Layout;
    c.clear();

    const Colour colour = Colour::fromArgb (t.colourArgb);   // exact Cubase colour

    // Bands at the very bottom of the scale are silence: leave them out, so silent
    // ranges don't pile up as lines along the floor.
    const float floorDb = L::bottomDb() + 0.05f * L::rangeDb;

    auto runs = [&] (const std::array<float, kNumBands>& values)
    {
        std::vector<std::vector<Point>> out (1);

        for (int i = 0; i < kNumBands; ++i)
        {
            if (bandFrequency (i) > L::maxHz * 1.02)
                break;

            const bool audible = values[(size_t) i] > floorDb
                              || (i > 0 && values[(size_t) i - 1] > floorDb)
                              || (i + 1 < kNumBands && values[(size_t) i + 1] > floorDb);

            if (audible)
                out.back().push_back ({ L::xForFrequency (bandFrequency (i)), L::yForDb (values[(size_t) i]) });
            else if (! out.back().empty())
                out.emplace_back();
        }

        return out;
    };

    const auto line = runs (t.level);
    const auto peak = runs (t.peak);

    for (auto& run : line)
        c.fillUnder (run, L::bottom, 110.0f, colour, 0.10f);

    // Short peak hold: a fine line in the same colour, just above the main line.
    for (auto& run : peak)
        c.drawPolyline (run, 1.4f, colour.withAlpha (0.6f));

    // The main, pencil-sharp line.
    for (auto& run : line)
        c.drawPolyline (run, t.isMaster ? 3.0f : 2.6f, colour);

    // Legend tag in the strip above the plot: two rows of eight, one place per layer.
    const int slot = t.slot;
    const float cellW = (L::right - L::left) / 8.0f;
    const float tagX = L::left + (float) (slot % 8) * cellW;
    const float tagY = 12.0f + (float) (slot / 8) * 34.0f;

    std::string label = t.isMaster ? "Stereo Out" : t.name;
    while (label.size() > 3 && Canvas::textWidth (label, 21) > cellW - 26)
        label = label.substr (0, label.size() - 2) + ".";

    const float tagW = std::min (cellW - 8, Canvas::textWidth (label, 21) + 24);
    c.fillRoundedRect (tagX, tagY, tagW, 29, 9, colour);
    c.drawText (label, tagX + 12, tagY + 21, 21, luminance (t.colourArgb) > 0.55f ? Colour { 0.05f, 0.05f, 0.06f, 1 } : white);
}

void drawWaiting (Canvas& c)
{
    using L = Layout;
    c.clear();
    c.drawText ("Waiting for Cubase...", (L::left + L::right) / 2, L::yForDb (L::topDb - L::rangeDb / 2), 34, white.withAlpha (0.85f), Align::centre);
    c.drawText ("Put Duck's Fizz Tap in the last insert slot of each track", (L::left + L::right) / 2,
                L::yForDb (L::topDb - L::rangeDb / 2) + 46, 24, white.withAlpha (0.6f), Align::centre);
}

void drawMeterPanel (Canvas& c, const TrackStore& store, bool haveMeter)
{
    c.clear();
    const float w = (float) c.width();
    c.fillRoundedRect (0, 0, w, (float) c.height(), 28, { 0.04f, 0.05f, 0.07f, 0.70f });

    const float pad = 30;
    c.drawText ("Stereo Out", pad, 52, 32, white);
    c.drawText ("mastering check", pad + Canvas::textWidth ("Stereo Out", 32) + 14, 52, 21, white.withAlpha (0.55f));

    if (! haveMeter)
    {
        c.drawText ("Put Duck's Fizz Tap in the last", pad, 120, 23, white.withAlpha (0.8f));
        c.drawText ("insert slot of the Stereo Out and", pad, 152, 23, white.withAlpha (0.8f));
        c.drawText ("set its Role to \"Stereo Out\".", pad, 184, 23, white.withAlpha (0.8f));
        return;
    }

    const auto& m = store.meter();
    float y = 92;

    auto statusDot = [&] (float yy, Colour col) { c.fillRoundedRect (w - pad - 16, yy - 15, 16, 16, 8, col); };

    auto row = [&] (const std::string& label, const std::string& value, Colour status, const std::string& note)
    {
        y += 46;
        c.drawText (label, pad, y, 23, white.withAlpha (0.75f));
        c.drawText (value, w - pad - 30, y, 26, white, Align::right);
        statusDot (y, status);
        if (! note.empty())
            c.drawText (note, pad, y + 22, 17, white.withAlpha (0.45f));
    };

    auto bar = [&] (float minV, float maxV, float v, float okLo, float okHi, Colour col, float centreV)
    {
        y += 30;
        const float bx = pad, bw = w - 2 * pad, bh = 10;
        auto xFor = [&] (float val) { return bx + (std::clamp (val, minV, maxV) - minV) / (maxV - minV) * bw; };
        c.fillRoundedRect (bx, y, bw, bh, 5, white.withAlpha (0.10f));
        c.fillRoundedRect (xFor (okLo), y, xFor (okHi) - xFor (okLo), bh, 5, green.withAlpha (0.25f));
        c.fillRect (xFor (centreV) - 1, y - 4, 2, bh + 8, white.withAlpha (0.4f));
        c.fillRoundedRect (xFor (v) - 4, y - 5, 8, bh + 10, 4, col);
    };

    // Loudness: short-term big, against the streaming target.
    const float st = m.shortTermLufs;
    const Colour stCol = st <= -199 ? white.withAlpha (0.4f) : (st > -9 ? red : (st > -12 ? amber : green));
    y += 40;
    c.drawText (fmtDb (st, ""), pad, y + 22, 64, white);
    c.drawText ("LUFS short-term", pad + Canvas::textWidth (fmtDb (st, ""), 64) + 14, y + 22, 21, white.withAlpha (0.6f));
    y += 20;
    bar (-30, 0, st <= -199 ? -30 : st, -16, -13, stCol, -14);

    row ("Integrated", fmtDb (m.integratedLufs, " LUFS"),
         m.integratedLufs <= -199 ? white.withAlpha (0.3f) : (std::abs (m.integratedLufs + 14) <= 1.0f ? green : amber),
         "streaming aim about -14 (Apple Music -16), resets on play");
    y += 8;
    row ("Momentary", fmtDb (m.momentaryLufs, " LUFS"), white.withAlpha (0.3f), "");

    const float tp = m.truePeakMax;
    row ("True peak max", fmtDb (tp, " dBTP"), tp <= -199 ? white.withAlpha (0.3f) : (tp > 0 ? red : (tp > -1 ? amber : green)),
         "keep below -1 dBTP");
    y += 8;

    row ("Correlation", fmt ("%+.2f", m.correlation), m.correlation < 0 ? red : (m.correlation < 0.3f ? amber : green), "");
    bar (-1, 1, m.correlation, 0.3f, 1.0f, m.correlation < 0 ? red : green, 0);

    const float bal = m.balanceDb;
    row ("Balance (R - L)", fmt ("%+.1f dB", bal), std::abs (bal) <= 0.5f ? green : (std::abs (bal) <= 1.5f ? amber : red), "");
    bar (-6, 6, bal, -0.5f, 0.5f, std::abs (bal) <= 0.5f ? green : amber, 0);

    const float sm = m.sideToMidDb;
    row ("Width (side / mid)", fmtDb (sm, " dB"), sm <= -199 ? white.withAlpha (0.3f) : (sm > -3 ? amber : (sm < -25 ? amber : green)),
         sm > -3 ? "very wide: check mono" : (sm < -25 ? "almost mono" : ""));

    const float bass = m.bassSideToMidDb;
    row ("Bass mono (< 120 Hz)", fmtDb (bass, " dB"), bass <= -20 ? green : (bass <= -10 ? amber : red),
         bass <= -20 ? "" : "keep low end centred");

    if (store.tiltValid())
    {
        const float tilt = store.tiltDbPerOctave();
        row ("Tonal tilt", fmt ("%.1f dB/oct", tilt), (tilt <= -2.5f && tilt >= -6.5f) ? green : amber,
             tilt > -2.5f ? "bright (pink noise = -3)" : (tilt < -6.5f ? "dark (pink noise = -3)" : "balanced, guide -3 to -6"));
    }
}
} // namespace dfz
