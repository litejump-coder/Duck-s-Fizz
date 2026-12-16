#pragma once
// Parses the UDP packets sent by the Duck's Fizz Tap plugin (see docs/protocol.md).

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace dfz
{
constexpr int kNumBands = 240;
constexpr int kUdpPort = 47800;
constexpr float kMinDb = -120.0f;   // level 0 in a packet; each step is 0.01 dB

/** Centre frequency of band i (log spaced 20 Hz .. 20 kHz). */
double bandFrequency (int band);

struct SpectrumFrame
{
    uint32_t id = 0;
    uint32_t colourArgb = 0xffffffff;
    bool colourFromDaw = false;
    bool isMaster = false;
    uint32_t sequence = 0;
    uint32_t sampleRate = 0;
    std::string name;
    std::array<float, kNumBands> midDb {};
    std::array<float, kNumBands> sideDb {};
};

struct MeterFrame
{
    uint32_t id = 0;
    float momentaryLufs = -200, shortTermLufs = -200, integratedLufs = -200;
    float truePeakLeft3s = -200, truePeakRight3s = -200, truePeakMax = -200;
    float rmsLeftDb = -200, rmsRightDb = -200;
    float correlation = 0, balanceDb = 0, sideToMidDb = -200, bassSideToMidDb = -200;
};

enum class PacketType { none, spectrum, meter };

/** Works out which packet this is and fills the matching struct. Returns none if invalid. */
PacketType parsePacket (const uint8_t* data, size_t size, SpectrumFrame& spectrum, MeterFrame& meter);

/** Builds a spectrum packet (used by demo mode, which goes through the same path as real data). */
size_t buildSpectrumPacket (const SpectrumFrame& frame, uint8_t* out, size_t capacity);
size_t buildMeterPacket (const MeterFrame& frame, uint8_t* out, size_t capacity);
} // namespace dfz
