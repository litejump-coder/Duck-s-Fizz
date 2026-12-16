#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>

#include "MasterMeter.h"

/**
    Collects audio on the audio thread, then on its own thread (90 times a
    second) runs mid and side FFTs, folds them into log-spaced bands and sends one
    small UDP datagram to the Duck's Fizz bridge on this computer.

    The audio thread only copies samples into a ring buffer: no locks, no
    allocation, no network calls.
*/
class SpectrumSender : private juce::Thread
{
public:
    static constexpr int fftOrder = 12;              // 4096 points
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int numBands = 240;
    static constexpr int ringSize = fftSize * 2;     // power of two
    static constexpr int udpPort = 47800;
    static constexpr double framesPerSecond = 90.0;   // matches common headset refresh

    SpectrumSender();
    ~SpectrumSender() override;

    void prepare (double sampleRate);

    /** Audio thread. Mono input is treated as left = right. */
    void push (const float* left, const float* right, int numSamples) noexcept;

    void setTrackName (const juce::String& name);
    void setTrackColour (juce::uint32 argb, bool fromHost);
    enum class Role { track = 0, master = 1 };
    void setRole (Role r) noexcept { role.store ((int) r); }

    /** Audio thread: feeds the mastering meter (only used when the role is master). */
    MasterMeter& getMeter() noexcept { return meter; }
    const MasterMeter::Readings& getReadings() const noexcept { return meter.getReadings(); }

    juce::String getTrackName() const;
    juce::uint32 getTrackColour() const noexcept { return colour.load(); }
    bool isSending() const noexcept { return framesSent.load() > 0; }

private:
    void run() override;
    void analyse();
    void sendPacket();
    void sendMeterPacket();

    // ring buffer (written by audio thread)
    std::array<float, ringSize> ringL {}, ringR {};
    std::atomic<juce::uint32> writePos { 0 };
    std::atomic<double> sampleRate { 48000.0 };

    // analysis (owned by sender thread)
    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, fftSize * 2> fftMid {}, fftSide {};
    std::array<juce::uint16, numBands> bandsMid {}, bandsSide {};
    std::array<int, numBands + 1> bandEdges {};      // FFT bin index of each band edge
    std::array<float, numBands> bandCentreBin {};
    double edgesForRate = 0.0;
    float windowGain = 1.0f;

    juce::DatagramSocket socket { false };
    juce::uint32 instanceId;
    juce::uint32 sequence = 0;

    juce::CriticalSection nameLock;
    juce::String trackName { "Track" };
    std::atomic<juce::uint32> colour;
    std::atomic<bool> colourFromHost { false };
    std::atomic<int> role { 0 };
    MasterMeter meter;
    int meterCountdown = 0;
    std::atomic<juce::uint32> lastPushMs { 0 };
    std::atomic<int> framesSent { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumSender)
};
