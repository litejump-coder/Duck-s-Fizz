#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class DucksFizzTapProcessor;

/** A small panel: which track name and colour are sent, the role picker, and (for the
    master) the meter readings. */
class DucksFizzTapEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit DucksFizzTapEditor (DucksFizzTapProcessor&);
    ~DucksFizzTapEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { repaint(); }

private:
    void timerCallback() override;

    DucksFizzTapProcessor& processor;
    juce::ComboBox roleBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DucksFizzTapEditor)
};
