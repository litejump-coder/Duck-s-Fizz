#include "SpectrumSender.h"

namespace
{
    // A readable default palette for when the DAW does not give a track colour.
    constexpr juce::uint32 fallbackPalette[] = {
        0xff4fc3f7, 0xffff8a65, 0xffaed581, 0xffba68c8,
        0xffffd54f, 0xff4db6ac, 0xfff06292, 0xff9575cd,
    };

    // Levels travel as 16-bit hundredths of a dB above -120 dB, so even the 6 dB
    // fine-detail zoom shows smooth lines.
    constexpr float minDb = -120.0f;

    juce::uint16 dbToLevel (float db) noexcept
    {
        return (juce::uint16) juce::jlimit (0, 65535, (int) std::lround ((db - minDb) * 100.0f));
    }

    void writeU16 (juce::MemoryOutputStream& out, juce::uint16 v) { out.writeShort ((short) v); }
    void writeU32 (juce::MemoryOutputStream& out, juce::uint32 v) { out.writeInt ((int) v); }
}

SpectrumSender::SpectrumSender()
    : juce::Thread ("Duck's Fizz sender"),
      instanceId ((juce::uint32) juce::Random::getSystemRandom().nextInt()),
      colour (fallbackPalette[instanceId % std::size (fallbackPalette)])
{
    // Hann window and its coherent gain, so a full-scale sine reads about 0 dBFS.
    float sum = 0.0f;
    for (int i = 0; i < fftSize; ++i)
    {
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1));
        sum += window[(size_t) i];
    }
    windowGain = 2.0f / sum;

    startThread (juce::Thread::Priority::low);
}

SpectrumSender::~SpectrumSender()
{
    stopThread (1000);
}

void SpectrumSender::prepare (double newSampleRate)
{
    sampleRate.store (newSampleRate > 0.0 ? newSampleRate : 48000.0);
    meter.prepare (sampleRate.load());
}

void SpectrumSender::push (const float* left, const float* right, int numSamples) noexcept
{
    if (left == nullptr)
        return;

    if (right == nullptr)
        right = left;

    auto pos = writePos.load (std::memory_order_relaxed);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto idx = (size_t) ((pos + (juce::uint32) i) & (ringSize - 1));
        ringL[idx] = left[i];
        ringR[idx] = right[i];
    }

    writePos.store (pos + (juce::uint32) numSamples, std::memory_order_release);
    lastPushMs.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
}

void SpectrumSender::setTrackName (const juce::String& name)
{
    const juce::ScopedLock sl (nameLock);
    trackName = name.isNotEmpty() ? name : juce::String ("Track");
}

juce::String SpectrumSender::getTrackName() const
{
    const juce::ScopedLock sl (nameLock);
    return trackName;
}

void SpectrumSender::setTrackColour (juce::uint32 argb, bool fromHost)
{
    colour.store (argb | 0xff000000u);
    colourFromHost.store (fromHost);
}

void SpectrumSender::run()
{
    constexpr double frameMs = 1000.0 / framesPerSecond;
    auto next = juce::Time::getMillisecondCounterHiRes();

    while (! threadShouldExit())
    {
        analyse();
        sendPacket();

        if (role.load() == (int) Role::master)
        {
            meter.update();

            if (--meterCountdown <= 0)
            {
                sendMeterPacket();
                meterCountdown = 9; // 10 meter updates a second
            }
        }

        next += frameMs;
        const auto now = juce::Time::getMillisecondCounterHiRes();

        if (next < now)
            next = now; // fell behind: don't try to catch up

        wait (juce::jmax (1, (int) (next - now)));
    }
}

void SpectrumSender::analyse()
{
    const double sr = sampleRate.load();

    if (! juce::exactlyEqual (sr, edgesForRate))
    {
        // Band i is centred on 20 * 1000^(i / (numBands - 1)) Hz; edges sit halfway
        // (in log terms) between neighbouring centres.
        const double binHz = sr / fftSize;
        const double ratio = std::pow (1000.0, 1.0 / (numBands - 1));

        for (int i = 0; i <= numBands; ++i)
        {
            const double edgeHz = 20.0 * std::pow (ratio, (double) i - 0.5);
            bandEdges[(size_t) i] = (int) std::ceil (edgeHz / binHz);
        }

        for (int i = 0; i < numBands; ++i)
            bandCentreBin[(size_t) i] = (float) (20.0 * std::pow (ratio, (double) i) / binHz);

        edgesForRate = sr;
    }

    const bool stale = juce::Time::getMillisecondCounter() - lastPushMs.load() > 250;

    if (stale)
    {
        // The host stopped calling us (e.g. track disabled): show silence, not a frozen frame.
        bandsMid.fill (0);
        bandsSide.fill (0);
        return;
    }

    const auto end = writePos.load (std::memory_order_acquire);
    const auto start = end - (juce::uint32) fftSize;

    for (int i = 0; i < fftSize; ++i)
    {
        const auto idx = (size_t) ((start + (juce::uint32) i) & (ringSize - 1));
        const float l = ringL[idx], r = ringR[idx], w = window[(size_t) i];
        fftMid[(size_t) i] = 0.5f * (l + r) * w;
        fftSide[(size_t) i] = 0.5f * (l - r) * w;
    }

    fft.performFrequencyOnlyForwardTransform (fftMid.data(), true);
    fft.performFrequencyOnlyForwardTransform (fftSide.data(), true);

    const int maxBin = fftSize / 2;

    auto fold = [&] (const std::array<float, fftSize * 2>& mags, std::array<juce::uint16, numBands>& out)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const int lo = juce::jlimit (1, maxBin, bandEdges[(size_t) b]);
            const int hi = juce::jlimit (1, maxBin, bandEdges[(size_t) b + 1]);
            float mag = 0.0f;

            if (hi > lo)
            {
                // Several bins in this band: keep the loudest so peaks stay sharp.
                int best = lo;
                for (int k = lo; k < hi; ++k)
                    if (mags[(size_t) k] > mags[(size_t) best])
                        best = k;

                mag = mags[(size_t) best];

                // A tone rarely sits exactly on a bin, and the window then reads it up to
                // 1.4 dB low. Fit a parabola through the peak and its neighbours (in dB)
                // to read the true level.
                if (best > 1 && best < maxBin - 1)
                {
                    const float a = mags[(size_t) best - 1], c = mags[(size_t) best + 1];

                    if (mag > 0.0f && a > 0.0f && c > 0.0f && mag >= a && mag >= c)
                    {
                        const float la = std::log (a), lb = std::log (mag), lc = std::log (c);
                        const float denom = la - 2.0f * lb + lc;

                        if (denom < 0.0f)
                        {
                            const float offset = 0.5f * (la - lc) / denom;
                            mag = std::exp (lb - 0.25f * (la - lc) * offset);
                        }
                    }
                }
            }
            else
            {
                // Band narrower than one bin (low end): interpolate between bins.
                const float pos = juce::jlimit (1.0f, (float) maxBin - 1.0f, bandCentreBin[(size_t) b]);
                const int k = (int) pos;
                const float frac = pos - (float) k;
                mag = mags[(size_t) k] * (1.0f - frac) + mags[(size_t) k + 1] * frac;
            }

            const float db = juce::Decibels::gainToDecibels (mag * windowGain, minDb - 1.0f);
            out[(size_t) b] = dbToLevel (db);
        }
    };

    fold (fftMid, bandsMid);
    fold (fftSide, bandsSide);
}

void SpectrumSender::sendPacket()
{
    juce::MemoryOutputStream out (1100);
    out.write ("DFZ1", 4);
    out.writeByte (2);

    juce::uint8 flags = 0;
    const int r = role.load();
    if (colourFromHost.load())       flags |= 2;
    if (r == (int) Role::master)     flags |= 4;
    out.writeByte ((char) flags);

    writeU16 (out, (juce::uint16) numBands);
    writeU32 (out, instanceId);
    writeU32 (out, colour.load());
    writeU32 (out, sequence++);
    writeU32 (out, (juce::uint32) sampleRate.load());

    // Track name, cut to 63 bytes on a UTF-8 character boundary.
    auto name = getTrackName();
    while (name.getNumBytesAsUTF8() > 63)
        name = name.dropLastCharacters (1);

    const auto utf8 = name.toRawUTF8();
    const auto nameLen = (int) name.getNumBytesAsUTF8();
    out.writeByte ((char) nameLen);
    out.write (utf8, (size_t) nameLen);

    for (auto v : bandsMid)  writeU16 (out, v);
    for (auto v : bandsSide) writeU16 (out, v);

    if (socket.write ("127.0.0.1", udpPort, out.getData(), (int) out.getDataSize()) > 0)
        framesSent.fetch_add (1, std::memory_order_relaxed);
}

void SpectrumSender::sendMeterPacket()
{
    const auto& m = meter.getReadings();

    juce::MemoryOutputStream out (128);
    out.write ("DFM1", 4);
    out.writeByte (1);
    out.writeByte (0);
    writeU16 (out, 12);
    writeU32 (out, instanceId);

    for (float v : { m.momentaryLufs, m.shortTermLufs, m.integratedLufs,
                     m.truePeakLeft3s, m.truePeakRight3s, m.truePeakMax,
                     m.rmsLeftDb, m.rmsRightDb, m.correlation, m.balanceDb,
                     m.sideToMidDb, m.bassSideToMidDb })
        out.writeFloat (v);

    socket.write ("127.0.0.1", udpPort, out.getData(), (int) out.getDataSize());
}
