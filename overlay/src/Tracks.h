#pragma once
// Keeps the live state of every tap: smoothed level, short peak hold, mastering readings.

#include "Protocol.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace dfz
{
struct Settings
{
    float peakHoldSeconds = 0.35f;   // a "slight" hold: long enough to read, short enough to stay live
    float peakFallDbPerSec = 30.0f;  // after the hold the marker falls this fast
    float releaseDbPerSec = 60.0f;   // the main line rises instantly and falls this fast
    float dropAfterSeconds = 1.5f;   // a tap that stops sending disappears after this
};

struct Track
{
    uint32_t id = 0;
    std::string name;
    uint32_t colourArgb = 0xffffffff;
    bool isMaster = false;
    int slot = -1;                    // which VR layer it is drawn on

    std::array<float, kNumBands> latest {};   // newest values from the plugin
    std::array<float, kNumBands> level {};    // what is drawn
    std::array<float, kNumBands> peak {};
    std::array<float, kNumBands> peakAge {};
    double lastSeen = 0;
    bool changed = true;
};

class TrackStore
{
public:
    explicit TrackStore (Settings s = {}) : settings (s) {}

    void onSpectrum (const SpectrumFrame& frame, double now);
    void onMeter (const MeterFrame& frame, double now);

    /** Applies release, peak hold and drop-out. Call once per drawn frame. */
    void tick (double now, float dt);

    const std::vector<std::unique_ptr<Track>>& tracks() const { return list; }
    const Track* master() const;
    void markAllChanged() { for (auto& t : list) t->changed = true; }

    bool hasMeter (double now) const { return now - meterSeen < settings.dropAfterSeconds; }
    const MeterFrame& meter() const { return meterFrame; }

    /** Spectral tilt of the master in dB per octave (60 Hz .. 12 kHz), averaged over a few seconds. */
    float tiltDbPerOctave() const { return tilt; }
    bool tiltValid() const { return tiltReady; }

    static constexpr int maxSlots = 16;

private:
    Settings settings;
    std::vector<std::unique_ptr<Track>> list;
    MeterFrame meterFrame;
    double meterSeen = -1000;
    float tilt = 0;
    bool tiltReady = false;
};
} // namespace dfz
