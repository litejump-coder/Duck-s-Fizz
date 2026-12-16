#include "Demo.h"

#include "Net.h"
#include "Protocol.h"

#include <algorithm>
#include <cmath>

namespace dfz
{
namespace
{
    struct FakeTrack
    {
        uint32_t id;
        const char* name;
        uint32_t colour;   // colours like Cubase's preset palette
        double lowHz, highHz, slope, level, pulseHz;
        double partials;   // base pitch for harmonic peaks (0 = noise-like)
    };

    const FakeTrack fakeTracks[] = {
        { 101, "Kick",       0xffe04a3f, 35,   6000,  -9, -14, 2.0, 55 },
        { 102, "Bass",       0xffef8b2c, 40,   3000,  -8, -16, 1.0, 82.4 },
        { 103, "Lead Vox",   0xffe8d33f, 150,  12000, -5, -22, 0.5, 220 },
        { 104, "Hi-Hats",    0xff35c2d6, 3000, 20000, -2, -36, 4.0, 0 },
        { 105, "Synth Pad",  0xff9a62e0, 180,  9000,  -6, -26, 0.25, 130.8 },
    };

    double hash (int a, int b)
    {
        uint32_t h = (uint32_t) a * 374761393u + (uint32_t) b * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return ((h ^ (h >> 16)) & 0xffff) / 65535.0;
    }

    double trackDb (const FakeTrack& t, double hz, double time, int band, unsigned seq)
    {
        const double octaves = std::log2 (hz / std::sqrt (t.lowHz * t.highHz));
        double db = t.level + t.slope * std::abs (octaves) * 0.8;

        if (hz < t.lowHz) db -= 24 * std::log2 (t.lowHz / hz);
        if (hz > t.highHz) db -= 24 * std::log2 (hz / t.highHz);

        // Rhythm: a fast attack, then decay, at the track's pulse rate.
        const double phase = std::fmod (time * t.pulseHz, 1.0);
        db += 9.0 * std::exp (-phase * 6.0) - 4.0;

        // Harmonic peaks (the sharp lines a real instrument makes).
        if (t.partials > 0)
            for (int k = 1; k <= 24; ++k)
            {
                const double f = t.partials * k * (1.0 + 0.003 * std::sin (time * 0.7 + k));
                const double dist = std::abs (std::log2 (hz / f)) * 60.0;
                db += 16.0 * std::exp (-dist * dist) * std::pow (0.9, k);
            }

        db += 3.0 * (hash (band, (int) seq) - 0.5);   // a little analyser noise
        return db;
    }
}

void Demo::sendFrame (double time)
{
    ++sequence;
    std::array<double, kNumBands> masterPower {};
    uint8_t packet[2048];

    for (auto& t : fakeTracks)
    {
        SpectrumFrame f;
        f.id = t.id;
        f.name = t.name;
        f.colourArgb = t.colour;
        f.colourFromDaw = true;
        f.sequence = sequence;
        f.sampleRate = 48000;

        for (int i = 0; i < kNumBands; ++i)
        {
            const double db = std::clamp (trackDb (t, bandFrequency (i), time, i, sequence + t.id), -96.0, 0.0);
            f.midDb[(size_t) i] = (float) db;
            f.sideDb[(size_t) i] = (float) (db - 12.0);
            masterPower[(size_t) i] += std::pow (10.0, db / 10.0);
        }

        UdpReceiver::sendLocal (kUdpPort, packet, buildSpectrumPacket (f, packet, sizeof (packet)));
    }

    SpectrumFrame master;
    master.id = 100;
    master.name = "Stereo Out";
    master.colourArgb = 0xffd8dde6;
    master.colourFromDaw = true;
    master.isMaster = true;
    master.sequence = sequence;
    master.sampleRate = 48000;

    for (int i = 0; i < kNumBands; ++i)
    {
        master.midDb[(size_t) i] = (float) std::clamp (10.0 * std::log10 (masterPower[(size_t) i] + 1e-12), -96.0, 0.0);
        master.sideDb[(size_t) i] = master.midDb[(size_t) i] - 11.0f;
    }

    UdpReceiver::sendLocal (kUdpPort, packet, buildSpectrumPacket (master, packet, sizeof (packet)));

    if (--meterCountdown <= 0)
    {
        meterCountdown = 9;
        MeterFrame m;
        m.id = 100;
        m.shortTermLufs = (float) (-13.6 + 0.8 * std::sin (time * 0.4));
        m.momentaryLufs = (float) (m.shortTermLufs + 1.5 * std::sin (time * 3.1));
        m.integratedLufs = -14.2f;
        m.truePeakMax = -1.3f;
        m.truePeakLeft3s = -1.6f;
        m.truePeakRight3s = -1.8f;
        m.rmsLeftDb = -16.0f;
        m.rmsRightDb = -16.3f;
        m.correlation = (float) (0.62 + 0.1 * std::sin (time));
        m.balanceDb = (float) (-0.3 + 0.2 * std::sin (time * 0.3));
        m.sideToMidDb = -11.0f;
        m.bassSideToMidDb = -27.0f;
        UdpReceiver::sendLocal (kUdpPort, packet, buildMeterPacket (m, packet, sizeof (packet)));
    }
}
} // namespace dfz
