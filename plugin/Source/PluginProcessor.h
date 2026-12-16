#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SpectrumSender.h"

/**
    Duck's Fizz Tap: an insert that passes audio through untouched and sends the
    track's spectrum (with its Cubase track name and colour) to the bridge.
*/
class DucksFizzTapProcessor : public juce::AudioProcessor
{
public:
    DucksFizzTapProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void updateTrackProperties (const TrackProperties& properties) override;

    SpectrumSender& getSender() noexcept { return sender; }
    juce::AudioParameterChoice* roleParam = nullptr;

private:
    SpectrumSender sender;
    bool wasPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DucksFizzTapProcessor)
};
