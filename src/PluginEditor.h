#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "PluginProcessor.h"

class HoverGrid16AudioProcessorEditor final : public juce::AudioProcessorEditor,
                                              private juce::Timer
{
public:
    explicit HoverGrid16AudioProcessorEditor (HoverGrid16AudioProcessor&);
    ~HoverGrid16AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class GridComponent;

    void timerCallback() override;
    void layoutChanged();
    void rootChanged();
    void audioModeChanged();

    HoverGrid16AudioProcessor& processor;

    std::unique_ptr<juce::LookAndFeel_V4> lookAndFeel;
    juce::ComboBox layoutBox;
    juce::ComboBox rootBox;
    juce::ComboBox audioModeBox;
    std::unique_ptr<GridComponent> grid;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoverGrid16AudioProcessorEditor)
};
