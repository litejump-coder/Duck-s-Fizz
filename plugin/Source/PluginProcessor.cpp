#include "PluginProcessor.h"
#include "PluginEditor.h"

DucksFizzTapProcessor::DucksFizzTapProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    addParameter (roleParam = new juce::AudioParameterChoice ({ "role", 1 }, "Role",
                                                              juce::StringArray { "Track",
                                                                                  "Stereo Out (master meter)" },
                                                              0));
}

bool DucksFizzTapProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void DucksFizzTapProcessor::prepareToPlay (double sampleRate, int)
{
    sender.prepare (sampleRate);
}

void DucksFizzTapProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Audio passes through unchanged; we only look at it.
    const int channels = buffer.getNumChannels();

    if (channels == 0)
        return;

    const float* left = buffer.getReadPointer (0);
    const float* right = channels > 1 ? buffer.getReadPointer (1) : nullptr;
    const auto role = (SpectrumSender::Role) roleParam->getIndex();

    sender.setRole (role);
    sender.push (left, right, buffer.getNumSamples());

    if (role == SpectrumSender::Role::master)
    {
        // Start integrated loudness and max true peak afresh each time playback starts.
        bool playing = false;

        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
                playing = pos->getIsPlaying();

        if (playing && ! wasPlaying)
            sender.getMeter().requestReset();

        wasPlaying = playing;
        sender.getMeter().process (left, right, buffer.getNumSamples());
    }
}

void DucksFizzTapProcessor::updateTrackProperties (const TrackProperties& properties)
{
    // Cubase tells us the track's name and colour, so each track gets its own colour
    // in the headset without any setup.
    if (properties.name.has_value())
        sender.setTrackName (*properties.name);

    if (properties.colourARGB.has_value())
        sender.setTrackColour (*properties.colourARGB, true);

    if (auto* editor = dynamic_cast<DucksFizzTapEditor*> (getActiveEditor()))
        editor->refresh();
}

void DucksFizzTapProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream (destData, true).writeInt (roleParam->getIndex());
}

void DucksFizzTapProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (sizeInBytes >= 4)
        *roleParam = juce::jlimit (0, 1, juce::MemoryInputStream (data, (size_t) sizeInBytes, false).readInt());
}

juce::AudioProcessorEditor* DucksFizzTapProcessor::createEditor()
{
    return new DucksFizzTapEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DucksFizzTapProcessor();
}
