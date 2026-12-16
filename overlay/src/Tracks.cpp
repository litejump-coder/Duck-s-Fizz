#include "Tracks.h"

#include <algorithm>
#include <cmath>

namespace dfz
{
void TrackStore::onSpectrum (const SpectrumFrame& f, double now)
{
    auto it = std::find_if (list.begin(), list.end(), [&] (auto& t) { return t->id == f.id; });
    Track* t = nullptr;

    if (it == list.end())
    {
        // Give the new tap the first free layer.
        int slot = -1;
        for (int s = 0; s < maxSlots && slot < 0; ++s)
            if (std::none_of (list.begin(), list.end(), [&] (auto& x) { return x->slot == s; }))
                slot = s;

        if (slot < 0)
            return; // more taps than layers: ignore the extra ones

        auto fresh = std::make_unique<Track>();
        fresh->id = f.id;
        fresh->slot = slot;
        fresh->level.fill (kMinDb);
        fresh->peak.fill (kMinDb);
        t = fresh.get();
        list.push_back (std::move (fresh));
    }
    else
    {
        t = it->get();
    }

    if (t->name != f.name || t->colourArgb != f.colourArgb || t->isMaster != f.isMaster)
        t->changed = true;

    t->name = f.name;
    t->colourArgb = f.colourArgb;   // exactly the colour Cubase gave the track
    t->isMaster = f.isMaster;
    t->latest = f.midDb;
    t->lastSeen = now;
}

void TrackStore::onMeter (const MeterFrame& f, double now)
{
    meterFrame = f;
    meterSeen = now;
}

const Track* TrackStore::master() const
{
    for (auto& t : list)
        if (t->isMaster)
            return t.get();
    return nullptr;
}

void TrackStore::tick (double now, float dt)
{
    list.erase (std::remove_if (list.begin(), list.end(),
                                [&] (auto& t) { return now - t->lastSeen > settings.dropAfterSeconds; }),
                list.end());

    const float release = settings.releaseDbPerSec * dt;
    const float fall = settings.peakFallDbPerSec * dt;

    for (auto& t : list)
    {
        bool moved = false;

        for (size_t i = 0; i < kNumBands; ++i)
        {
            const float target = t->latest[i];
            const float before = t->level[i];
            t->level[i] = target >= before ? target : std::max (target, before - release);

            if (t->level[i] >= t->peak[i])
            {
                t->peak[i] = t->level[i];
                t->peakAge[i] = 0;
            }
            else
            {
                t->peakAge[i] += dt;
                if (t->peakAge[i] > settings.peakHoldSeconds)
                    t->peak[i] = std::max (t->level[i], t->peak[i] - fall);
            }

            moved |= std::abs (t->level[i] - before) > 0.01f || t->peak[i] > t->level[i] + 0.01f;
        }

        t->changed |= moved;
    }

    // Spectral tilt of the master: least-squares slope of level against octaves.
    if (const Track* m = master())
    {
        double sx = 0, sy = 0, sxx = 0, sxy = 0, n = 0, loud = 0;

        for (int i = 0; i < kNumBands; ++i)
        {
            const double f = bandFrequency (i);
            if (f < 60.0 || f > 12000.0)
                continue;

            const double x = std::log2 (f / 1000.0), y = m->latest[(size_t) i];
            sx += x; sy += y; sxx += x * x; sxy += x * y; n += 1; loud += y;
        }

        if (n > 2 && loud / n > -80.0)
        {
            const float slope = (float) ((n * sxy - sx * sy) / (n * sxx - sx * sx));
            const float k = 1.0f - std::exp (-dt / 3.0f);
            tilt = tiltReady ? tilt + (slope - tilt) * k : slope;
            tiltReady = true;
        }
    }
    else
    {
        tiltReady = false;
    }
}
} // namespace dfz
