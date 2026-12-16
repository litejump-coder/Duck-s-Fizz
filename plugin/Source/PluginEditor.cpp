#include "PluginEditor.h"
#include "PluginProcessor.h"

DucksFizzTapEditor::DucksFizzTapEditor (DucksFizzTapProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    roleBox.addItemList (p.roleParam->choices, 1);
    roleBox.setSelectedItemIndex (p.roleParam->getIndex(), juce::dontSendNotification);
    roleBox.onChange = [this]
    {
        *processor.roleParam = roleBox.getSelectedItemIndex();
    };
    addAndMakeVisible (roleBox);

    setSize (380, 230);
    startTimerHz (5);
}

DucksFizzTapEditor::~DucksFizzTapEditor()
{
    stopTimer();
}

void DucksFizzTapEditor::timerCallback()
{
    if (roleBox.getSelectedItemIndex() != processor.roleParam->getIndex())
        roleBox.setSelectedItemIndex (processor.roleParam->getIndex(), juce::dontSendNotification);

    repaint();
}

void DucksFizzTapEditor::paint (juce::Graphics& g)
{
    auto& sender = processor.getSender();

    g.fillAll (juce::Colour (0xff15171c));

    auto area = getLocalBounds().reduced (14);
    auto swatch = area.removeFromLeft (10);
    g.setColour (juce::Colour (sender.getTrackColour()));
    g.fillRoundedRectangle (swatch.toFloat(), 3.0f);
    area.removeFromLeft (12);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("Duck's Fizz Tap", area.removeFromTop (24), juce::Justification::left);

    g.setFont (juce::FontOptions (14.0f));
    g.setColour (juce::Colours::lightgrey);
    g.drawText ("Track: " + sender.getTrackName(), area.removeFromTop (20), juce::Justification::left);
    area.removeFromTop (34); // role box sits here

    if (processor.roleParam->getIndex() == 1)
    {
        const auto& m = sender.getReadings();
        auto fmt = [] (float v, const char* unit)
        {
            return v <= -199.0f ? juce::String ("--") : juce::String (v, 1) + unit;
        };

        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("Short-term " + fmt (m.shortTermLufs, " LUFS") + "   Integrated " + fmt (m.integratedLufs, " LUFS"),
                    area.removeFromTop (18), juce::Justification::left);
        g.drawText ("True peak max " + fmt (m.truePeakMax, " dBTP") + "   Correlation " + juce::String (m.correlation, 2),
                    area.removeFromTop (18), juce::Justification::left);
        g.drawText ("Balance R-L " + juce::String (m.balanceDb, 1) + " dB   Bass side/mid " + fmt (m.bassSideToMidDb, " dB"),
                    area.removeFromTop (18), juce::Justification::left);
    }
    else
    {
        g.drawText ("Put this in the LAST insert slot of the track", area.removeFromTop (18), juce::Justification::left);
    }
}

void DucksFizzTapEditor::resized()
{
    roleBox.setBounds (36, 74, getWidth() - 50, 26);
}
