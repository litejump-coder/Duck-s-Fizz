#include "Protocol.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace dfz
{
namespace
{
    uint16_t u16 (const uint8_t* p) { return (uint16_t) (p[0] | (p[1] << 8)); }
    uint32_t u32 (const uint8_t* p) { return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24); }

    float f32 (const uint8_t* p)
    {
        const uint32_t bits = u32 (p);
        float f;
        std::memcpy (&f, &bits, 4);
        return f;
    }

    void put16 (uint8_t* p, uint16_t v) { p[0] = (uint8_t) v; p[1] = (uint8_t) (v >> 8); }
    void put32 (uint8_t* p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t) (v >> (8 * i)); }

    void putF (uint8_t* p, float f)
    {
        uint32_t bits;
        std::memcpy (&bits, &f, 4);
        put32 (p, bits);
    }

    uint16_t dbToLevel (float db)
    {
        return (uint16_t) std::clamp ((int) std::lround ((db - kMinDb) * 100.0f), 0, 65535);
    }
}

double bandFrequency (int band)
{
    return 20.0 * std::pow (1000.0, (double) band / (kNumBands - 1));
}

PacketType parsePacket (const uint8_t* p, size_t size, SpectrumFrame& s, MeterFrame& m)
{
    if (size < 12)
        return PacketType::none;

    if (std::memcmp (p, "DFZ1", 4) == 0)
    {
        if (size < 25 || p[4] != 2)
            return PacketType::none;

        const int n = u16 (p + 6);
        const size_t nameLen = p[24];

        if (n != kNumBands || size < 25 + nameLen + 4 * (size_t) n)
            return PacketType::none;

        s.colourFromDaw = (p[5] & 2) != 0;
        s.isMaster = (p[5] & 4) != 0;
        s.id = u32 (p + 8);
        s.colourArgb = u32 (p + 12) | 0xff000000u;
        s.sequence = u32 (p + 16);
        s.sampleRate = u32 (p + 20);
        s.name.assign ((const char*) p + 25, nameLen);

        const uint8_t* mid = p + 25 + nameLen;
        const uint8_t* side = mid + 2 * n;

        for (int i = 0; i < n; ++i)
        {
            s.midDb[(size_t) i] = kMinDb + 0.01f * u16 (mid + 2 * i);
            s.sideDb[(size_t) i] = kMinDb + 0.01f * u16 (side + 2 * i);
        }

        return PacketType::spectrum;
    }

    if (std::memcmp (p, "DFM1", 4) == 0)
    {
        const int count = u16 (p + 6);

        if (p[4] != 1 || count < 12 || size < 12 + 4 * (size_t) count)
            return PacketType::none;

        m.id = u32 (p + 8);
        const uint8_t* f = p + 12;
        float* fields[] = { &m.momentaryLufs, &m.shortTermLufs, &m.integratedLufs,
                            &m.truePeakLeft3s, &m.truePeakRight3s, &m.truePeakMax,
                            &m.rmsLeftDb, &m.rmsRightDb, &m.correlation, &m.balanceDb,
                            &m.sideToMidDb, &m.bassSideToMidDb };

        for (int i = 0; i < 12; ++i)
        {
            const float v = f32 (f + 4 * i);
            *fields[i] = std::isfinite (v) ? v : -200.0f;
        }

        return PacketType::meter;
    }

    return PacketType::none;
}

size_t buildSpectrumPacket (const SpectrumFrame& s, uint8_t* out, size_t capacity)
{
    const size_t nameLen = std::min<size_t> (s.name.size(), 63);
    const size_t total = 25 + nameLen + 4 * kNumBands;

    if (capacity < total)
        return 0;

    std::memcpy (out, "DFZ1", 4);
    out[4] = 2;
    out[5] = (uint8_t) ((s.colourFromDaw ? 2 : 0) | (s.isMaster ? 4 : 0));
    put16 (out + 6, kNumBands);
    put32 (out + 8, s.id);
    put32 (out + 12, s.colourArgb);
    put32 (out + 16, s.sequence);
    put32 (out + 20, s.sampleRate);
    out[24] = (uint8_t) nameLen;
    std::memcpy (out + 25, s.name.data(), nameLen);

    for (int i = 0; i < kNumBands; ++i)
    {
        put16 (out + 25 + nameLen + 2 * (size_t) i, dbToLevel (s.midDb[(size_t) i]));
        put16 (out + 25 + nameLen + 2 * (size_t) (kNumBands + i), dbToLevel (s.sideDb[(size_t) i]));
    }

    return total;
}

size_t buildMeterPacket (const MeterFrame& m, uint8_t* out, size_t capacity)
{
    if (capacity < 60)
        return 0;

    std::memcpy (out, "DFM1", 4);
    out[4] = 1;
    out[5] = 0;
    put16 (out + 6, 12);
    put32 (out + 8, m.id);

    const float fields[] = { m.momentaryLufs, m.shortTermLufs, m.integratedLufs,
                             m.truePeakLeft3s, m.truePeakRight3s, m.truePeakMax,
                             m.rmsLeftDb, m.rmsRightDb, m.correlation, m.balanceDb,
                             m.sideToMidDb, m.bassSideToMidDb };

    for (int i = 0; i < 12; ++i)
        putF (out + 12 + 4 * i, fields[i]);

    return 60;
}
} // namespace dfz
