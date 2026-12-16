#include "MasterMeter.h"

namespace
{
    constexpr double pi = juce::MathConstants<double>::pi;

    float powerToDb (double power) noexcept
    {
        return power > 1.0e-20 ? (float) (10.0 * std::log10 (power)) : -200.0f;
    }

    float powerToLufs (double meanSquareSum) noexcept
    {
        return meanSquareSum > 1.0e-20 ? (float) (-0.691 + 10.0 * std::log10 (meanSquareSum)) : -200.0f;
    }
}

MasterMeter::MasterMeter()
{
    // 4x true-peak interpolator: windowed-sinc low-pass split into 4 phases.
    constexpr int numTaps = tpPhases * tpTapsPerPhase;
    const double centre = (numTaps - 1) / 2.0;
    const double cutoff = 0.95; // relative to the original Nyquist

    for (int n = 0; n < numTaps; ++n)
    {
        const double t = (n - centre) / tpPhases;
        const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (pi * cutoff * t) / (pi * cutoff * t);
        const double x = (double) n / (numTaps - 1);
        const double blackmanHarris = 0.35875 - 0.48829 * std::cos (2 * pi * x)
                                    + 0.14128 * std::cos (4 * pi * x) - 0.01168 * std::cos (6 * pi * x);
        tpCoeffs[(size_t) n] = (float) (cutoff * sinc * blackmanHarris);
    }

    // Each phase should pass DC at unity gain.
    for (int p = 0; p < tpPhases; ++p)
    {
        float sum = 0.0f;
        for (int k = 0; k < tpTapsPerPhase; ++k)
            sum += tpCoeffs[(size_t) (p + tpPhases * k)];
        for (int k = 0; k < tpTapsPerPhase; ++k)
            tpCoeffs[(size_t) (p + tpPhases * k)] /= sum;
    }

    recent.reserve (32);
    prepare (48000.0);
}

void MasterMeter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    subBlockLength = juce::jmax (1, (int) std::lround (sampleRate * 0.1));

    // ITU-R BS.1770 K-weighting, recomputed for the actual sample rate.
    {
        const double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
        const double k = std::tan (pi * f0 / sampleRate);
        const double vh = std::pow (10.0, gainDb / 20.0);
        const double vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;

        for (auto& f : kShelf)
        {
            f.b0 = (vh + vb * k / q + k * k) / a0;
            f.b1 = 2.0 * (k * k - vh) / a0;
            f.b2 = (vh - vb * k / q + k * k) / a0;
            f.a1 = 2.0 * (k * k - 1.0) / a0;
            f.a2 = (1.0 - k / q + k * k) / a0;
            f.reset();
        }
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan (pi * f0 / sampleRate);
        const double a0 = 1.0 + k / q + k * k;

        for (auto& f : kHighPass)
        {
            f.b0 = 1.0; f.b1 = -2.0; f.b2 = 1.0;
            f.a1 = 2.0 * (k * k - 1.0) / a0;
            f.a2 = (1.0 - k / q + k * k) / a0;
            f.reset();
        }
    }
    {
        // Two cascaded 120 Hz Butterworth low-passes (24 dB/oct) for the bass mono check.
        const double w0 = 2.0 * pi * 120.0 / sampleRate;
        const double alpha = std::sin (w0) / (2.0 * 0.7071067811865476);
        const double cosw = std::cos (w0);
        const double a0 = 1.0 + alpha;

        auto setUp = [&] (Biquad& f)
        {
            f.b0 = (1.0 - cosw) / 2.0 / a0;
            f.b1 = (1.0 - cosw) / a0;
            f.b2 = f.b0;
            f.a1 = -2.0 * cosw / a0;
            f.a2 = (1.0 - alpha) / a0;
            f.reset();
        };

        for (auto& f : bassLowMid)  setUp (f);
        for (auto& f : bassLowSide) setUp (f);
    }

    tpHistL.fill (0.0f);
    tpHistR.fill (0.0f);
    tpPosL = tpPosR = 0;
    current = {};
}

float MasterMeter::truePeak (std::array<float, tpTapsPerPhase>& history, int& pos, float x) noexcept
{
    history[(size_t) pos] = x;
    float peak = 0.0f;

    for (int p = 0; p < tpPhases; ++p)
    {
        float y = 0.0f;
        int idx = pos;

        for (int k = 0; k < tpTapsPerPhase; ++k)
        {
            y += tpCoeffs[(size_t) (p + tpPhases * k)] * history[(size_t) idx];
            idx = idx == 0 ? tpTapsPerPhase - 1 : idx - 1;
        }

        peak = juce::jmax (peak, std::abs (y));
    }

    pos = (pos + 1) % tpTapsPerPhase;
    return juce::jmax (peak, std::abs (x));
}

void MasterMeter::process (const float* left, const float* right, int numSamples) noexcept
{
    if (left == nullptr)
        return;

    if (right == nullptr)
        right = left;

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = left[i], r = right[i];

        const float kl = kHighPass[0].process (kShelf[0].process (l));
        const float kr = kHighPass[1].process (kShelf[1].process (r));
        const float m = 0.5f * (l + r), s = 0.5f * (l - r);
        const float bm = bassLowMid[1].process (bassLowMid[0].process (m));
        const float bs = bassLowSide[1].process (bassLowSide[0].process (s));

        current.kLeft += (double) kl * kl;
        current.kRight += (double) kr * kr;
        current.left += (double) l * l;
        current.right += (double) r * r;
        current.cross += (double) l * r;
        current.mid += (double) m * m;
        current.side += (double) s * s;
        current.bassMid += (double) bm * bm;
        current.bassSide += (double) bs * bs;
        current.truePeakLeft = juce::jmax (current.truePeakLeft, truePeak (tpHistL, tpPosL, l));
        current.truePeakRight = juce::jmax (current.truePeakRight, truePeak (tpHistR, tpPosR, r));

        if (++current.samples >= subBlockLength)
        {
            const auto scope = fifo.write (1);

            if (scope.blockSize1 > 0)
                fifoData[(size_t) scope.startIndex1] = current;

            current = {};
        }
    }
}

void MasterMeter::update()
{
    if (resetRequested.exchange (false))
    {
        histCount.fill (0);
        histPower.fill (0.0);
        truePeakMaxLinear = 0.0f;
        recent.clear();
    }

    bool changed = false;

    for (;;)
    {
        SubBlock block;
        {
            const auto scope = fifo.read (1);

            if (scope.blockSize1 <= 0)
                break;

            block = fifoData[(size_t) scope.startIndex1];
        }

        if (recent.size() >= 30)
            recent.erase (recent.begin());

        recent.push_back (block);
        truePeakMaxLinear = juce::jmax (truePeakMaxLinear, block.truePeakLeft, block.truePeakRight);
        changed = true;

        // Every 100 ms a new 400 ms gating block completes (75 % overlap, as BS.1770 asks).
        if (recent.size() >= 4)
        {
            double kSum = 0;
            int samples = 0;

            for (size_t i = recent.size() - 4; i < recent.size(); ++i)
            {
                kSum += recent[i].kLeft + recent[i].kRight;
                samples += recent[i].samples;
            }

            const double power = kSum / juce::jmax (1, samples);
            const float lufs = powerToLufs (power);

            if (lufs >= -70.0f)
            {
                const int bin = juce::jlimit (0, histBins - 1, (int) ((lufs + 70.0f) * 10.0f));
                ++histCount[(size_t) bin];
                histPower[(size_t) bin] += power;
            }
        }
    }

    if (! changed)
        return;

    auto sumOver = [this] (size_t count, auto getter)
    {
        double sum = 0;
        int samples = 0;
        const size_t first = recent.size() > count ? recent.size() - count : 0;

        for (size_t i = first; i < recent.size(); ++i)
        {
            sum += getter (recent[i]);
            samples += recent[i].samples;
        }

        return samples > 0 ? sum / samples : 0.0;
    };

    auto kPower = [] (const SubBlock& b) { return b.kLeft + b.kRight; };

    readings.momentaryLufs = recent.size() >= 4 ? powerToLufs (sumOver (4, kPower)) : -200.0f;
    readings.shortTermLufs = recent.size() >= 30 ? powerToLufs (sumOver (30, kPower)) : -200.0f;

    // Integrated: absolute gate -70 LUFS, then relative gate 10 LU below that mean.
    {
        double power = 0;
        juce::uint64 count = 0;

        for (int i = 0; i < histBins; ++i)
        {
            power += histPower[(size_t) i];
            count += histCount[(size_t) i];
        }

        if (count > 0)
        {
            const float relativeGate = powerToLufs (power / (double) count) - 10.0f;
            const int firstBin = juce::jlimit (0, histBins, (int) std::ceil ((relativeGate + 70.0f) * 10.0f));
            power = 0;
            count = 0;

            for (int i = firstBin; i < histBins; ++i)
            {
                power += histPower[(size_t) i];
                count += histCount[(size_t) i];
            }

            readings.integratedLufs = count > 0 ? powerToLufs (power / (double) count) : -200.0f;
        }
        else
        {
            readings.integratedLufs = -200.0f;
        }
    }

    float tpl = 0.0f, tpr = 0.0f;
    for (auto& b : recent)
    {
        tpl = juce::jmax (tpl, b.truePeakLeft);
        tpr = juce::jmax (tpr, b.truePeakRight);
    }

    auto linToDb = [] (float x) { return x > 1.0e-10f ? 20.0f * std::log10 (x) : -200.0f; };
    readings.truePeakLeft3s = linToDb (tpl);
    readings.truePeakRight3s = linToDb (tpr);
    readings.truePeakMax = linToDb (truePeakMaxLinear);

    // Balance, correlation and mid/side over the last 300 ms; bass check over 1 s.
    const double l = sumOver (3, [] (const SubBlock& b) { return b.left; });
    const double r = sumOver (3, [] (const SubBlock& b) { return b.right; });
    const double lr = sumOver (3, [] (const SubBlock& b) { return b.cross; });
    const double mid = sumOver (3, [] (const SubBlock& b) { return b.mid; });
    const double side = sumOver (3, [] (const SubBlock& b) { return b.side; });
    const double bassMid = sumOver (10, [] (const SubBlock& b) { return b.bassMid; });
    const double bassSide = sumOver (10, [] (const SubBlock& b) { return b.bassSide; });

    readings.rmsLeftDb = powerToDb (l);
    readings.rmsRightDb = powerToDb (r);
    readings.balanceDb = (l > 1.0e-12 && r > 1.0e-12) ? (float) (10.0 * std::log10 (r / l)) : 0.0f;
    readings.correlation = (l > 1.0e-12 && r > 1.0e-12) ? (float) (lr / std::sqrt (l * r)) : 0.0f;
    readings.sideToMidDb = (mid > 1.0e-12) ? powerToDb (side / mid) : -200.0f;
    readings.bassSideToMidDb = (bassMid > 1.0e-12) ? powerToDb (bassSide / bassMid) : -200.0f;
}
