// Feeds known test signals through the analysis code and checks the numbers.
// It also listens on the bridge port, so it checks the real UDP packets.

#include "MasterMeter.h"
#include "SpectrumSender.h"

#include <cstdio>

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
        if (! ok)
            ++failures;
    }

    bool near (float a, float b, float tol) { return std::abs (a - b) <= tol; }

    void runMeter (MasterMeter& meter, double sr, double seconds,
                   std::function<std::pair<float, float> (int)> signal)
    {
        const int total = (int) (sr * seconds);
        std::vector<float> l (512), r (512);

        for (int start = 0; start < total; start += 512)
        {
            for (int i = 0; i < 512; ++i)
            {
                auto [a, b] = signal (start + i);
                l[(size_t) i] = a;
                r[(size_t) i] = b;
            }

            meter.process (l.data(), r.data(), 512);
            meter.update();
        }
    }

    float bandDbAt (const juce::uint8* bands, int n, double hz)
    {
        const int i = (int) std::lround (std::log (hz / 20.0) / std::log (1000.0) * (n - 1));
        return -120.0f + 0.01f * (float) (bands[2 * i] | (bands[2 * i + 1] << 8));
    }
}

int main()
{
    const double sr = 48000.0;
    const double twoPi = juce::MathConstants<double>::twoPi;

    // 1. Loudness: 1 kHz sine at 0 dBFS in both channels reads about 0 LUFS (BS.1770 reference).
    {
        MasterMeter meter;
        meter.prepare (sr);
        runMeter (meter, sr, 4.0, [&] (int n) {
            const float v = (float) std::sin (twoPi * 1000.0 * n / sr);
            return std::pair { v, v };
        });
        const auto& m = meter.getReadings();
        check (near (m.shortTermLufs, 0.0f, 0.2f), "1 kHz 0 dBFS stereo sine short-term = " + juce::String (m.shortTermLufs, 2) + " LUFS (expect 0)");
        check (near (m.integratedLufs, 0.0f, 0.2f), "integrated = " + juce::String (m.integratedLufs, 2) + " LUFS (expect 0)");
        check (near (m.correlation, 1.0f, 0.01f), "correlation = " + juce::String (m.correlation, 3) + " (expect +1)");
        check (near (m.balanceDb, 0.0f, 0.05f), "balance = " + juce::String (m.balanceDb, 2) + " dB (expect 0)");
        check (m.sideToMidDb < -100.0f, "side/mid = " + juce::String (m.sideToMidDb, 1) + " dB (expect none)");
    }

    // 2. True peak: sine at fs/4 with 45 degree phase has sample peaks at -3 dB but a true peak of 0 dBTP.
    {
        MasterMeter meter;
        meter.prepare (sr);
        runMeter (meter, sr, 1.0, [&] (int n) {
            const float v = (float) std::sin (twoPi * 0.25 * n + juce::MathConstants<double>::pi / 4.0);
            return std::pair { v, v };
        });
        const auto& m = meter.getReadings();
        check (near (m.truePeakMax, 0.0f, 0.3f), "fs/4 sine true peak = " + juce::String (m.truePeakMax, 2) + " dBTP (expect 0; sample peak is -3)");
    }

    // 3. Out of phase, louder on the right, bass in the sides.
    {
        MasterMeter meter;
        meter.prepare (sr);
        runMeter (meter, sr, 2.0, [&] (int n) {
            const float v = (float) std::sin (twoPi * 60.0 * n / sr);
            return std::pair { 0.25f * v, -0.5f * v };
        });
        const auto& m = meter.getReadings();
        check (m.correlation < -0.99f, "inverted channels correlation = " + juce::String (m.correlation, 3) + " (expect -1)");
        check (near (m.balanceDb, 6.02f, 0.1f), "right 6 dB louder: balance = " + juce::String (m.balanceDb, 2) + " dB");
        check (m.bassSideToMidDb > 5.0f, "60 Hz mostly in the sides: bass side/mid = " + juce::String (m.bassSideToMidDb, 1) + " dB (expect > 0, i.e. warn)");
    }

    // 4. Spectrum packet over UDP: 1 kHz sine at -6 dBFS shows a sharp line at -6 dB.
    {
        juce::DatagramSocket listener (false);
        check (listener.bindToPort (SpectrumSender::udpPort, "127.0.0.1"), "listening on UDP port 47800");

        SpectrumSender sender;
        sender.prepare (sr);
        sender.setTrackName ("Kick drum");
        sender.setTrackColour (0xffe0457b, true);

        std::vector<float> buf (480);
        for (int block = 0; block < 30; ++block)
        {
            for (int i = 0; i < 480; ++i)
                buf[(size_t) i] = (float) (0.5 * std::sin (twoPi * 1000.0 * (block * 480 + i) / sr));
            sender.push (buf.data(), buf.data(), 480);
        }

        juce::Thread::sleep (60);
        // Keep audio flowing so the sender does not treat the input as stopped.
        for (int i = 0; i < 480; ++i)
            buf[(size_t) i] = (float) (0.5 * std::sin (twoPi * 1000.0 * (30 * 480 + i) / sr));
        sender.push (buf.data(), buf.data(), 480);

        char data[2048];
        int got = 0;
        for (int tries = 0; tries < 20 && got <= 0; ++tries)
            if (listener.waitUntilReady (true, 100) == 1)
                got = listener.read (data, sizeof (data), false);

        check (got > 25 && std::memcmp (data, "DFZ1", 4) == 0, "received a spectrum packet (" + juce::String (got) + " bytes)");

        if (got > 25)
        {
            const auto* p = reinterpret_cast<const juce::uint8*> (data);
            const int n = p[6] | (p[7] << 8);
            const juce::uint32 colour = (juce::uint32) (p[12] | (p[13] << 8) | (p[14] << 16) | (p[15] << 24));
            const int nameLen = p[24];
            const juce::String name (juce::CharPointer_UTF8 ((const char*) p + 25), (size_t) nameLen);
            const auto* mid = p + 25 + nameLen;

            check (p[4] == 2, "protocol version 2");
            check (n == 240, "240 bands");
            check (got == 25 + nameLen + 4 * n, "packet size matches 16-bit levels");
            check (colour == 0xffe0457b, "exact track colour passed through: " + juce::String::toHexString ((int) colour));
            check ((p[5] & 2) != 0, "colour flagged as coming from the DAW");
            check (name == "Kick drum", "track name: " + name);

            const float at1k = bandDbAt (mid, n, 1000.0);
            const float at500 = bandDbAt (mid, n, 500.0);
            const float at2k = bandDbAt (mid, n, 2000.0);
            check (near (at1k, -6.02f, 0.25f), "1 kHz band = " + juce::String (at1k, 2) + " dB (expect -6.02; 1 kHz sits between FFT bins)");
            check (at500 < -80.0f && at2k < -80.0f, "an octave away it is below -80 dB (sharp): 500 Hz "
                       + juce::String (at500, 1) + ", 2 kHz " + juce::String (at2k, 1));
        }
    }

    std::printf ("\n%s (%d failed)\n", failures == 0 ? "ALL PASSED" : "SOME FAILED", failures);
    return failures == 0 ? 0 : 1;
}
