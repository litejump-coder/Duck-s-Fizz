#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <vector>

/**
    Mastering meter for the stereo out: loudness (EBU R128 / ITU-R BS.1770-4:
    momentary, short-term, integrated), 4x oversampled true peak, L/R balance,
    phase correlation, side-to-mid ratio and a "bass mono" check (side energy
    below 120 Hz).

    process() runs on the audio thread: it only filters and sums, and every
    100 ms hands a small summary to the sender thread through a lock-free FIFO.
    update() runs on the sender thread and turns those summaries into readings.
*/
class MasterMeter
{
public:
    struct Readings
    {
        float momentaryLufs = -200.0f, shortTermLufs = -200.0f, integratedLufs = -200.0f;
        float truePeakLeft3s = -200.0f, truePeakRight3s = -200.0f, truePeakMax = -200.0f;
        float rmsLeftDb = -200.0f, rmsRightDb = -200.0f;
        float correlation = 0.0f;      // -1 (out of phase) .. +1 (mono)
        float balanceDb = 0.0f;        // right minus left, dB
        float sideToMidDb = -200.0f;   // whole spectrum
        float bassSideToMidDb = -200.0f; // below 120 Hz
    };

    MasterMeter();

    /** Audio thread (also from prepareToPlay). */
    void prepare (double sampleRate);
    void process (const float* left, const float* right, int numSamples) noexcept;
    void requestReset() noexcept { resetRequested.store (true); }

    /** Sender thread. */
    void update();
    const Readings& getReadings() const noexcept { return readings; }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;

        float process (float x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return (float) y;
        }

        void reset() noexcept { z1 = z2 = 0; }
    };

    struct SubBlock   // 100 ms of summed squares
    {
        double kLeft = 0, kRight = 0;         // K-weighted
        double left = 0, right = 0, cross = 0;
        double mid = 0, side = 0, bassMid = 0, bassSide = 0;
        float truePeakLeft = 0, truePeakRight = 0;
        int samples = 0;
    };

    static constexpr int tpPhases = 4;
    static constexpr int tpTapsPerPhase = 16;
    float truePeak (std::array<float, tpTapsPerPhase>& history, int& pos, float x) noexcept;

    // audio-thread state
    double sampleRate = 48000.0;
    int subBlockLength = 4800;
    std::array<Biquad, 2> kShelf, kHighPass, bassLowMid, bassLowSide;
    std::array<float, tpPhases * tpTapsPerPhase> tpCoeffs {};
    std::array<float, tpTapsPerPhase> tpHistL {}, tpHistR {};
    int tpPosL = 0, tpPosR = 0;
    SubBlock current;

    // hand-over
    juce::AbstractFifo fifo { 64 };
    std::array<SubBlock, 64> fifoData {};
    std::atomic<bool> resetRequested { false };

    // sender-thread state
    std::vector<SubBlock> recent;     // last 30 sub-blocks (3 s)
    static constexpr int histBins = 800;   // -70 .. +10 LUFS in 0.1 LU steps
    std::array<juce::uint32, histBins> histCount {};
    std::array<double, histBins> histPower {};
    float truePeakMaxLinear = 0.0f;
    Readings readings;

    JUCE_DECLARE_NON_COPYABLE (MasterMeter)
};
