#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"

class MasterLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MasterLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;
};

class MasterChainAudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit MasterChainAudioProcessorEditor (MasterChainAudioProcessor&);
    ~MasterChainAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Section
    {
        juce::String title;
        int cols = 1, rows = 1;
        std::vector<juce::String> ids;   // "" = prazdna bunka
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<ButtonAttachment> toggleAttachment;
        juce::Rectangle<int> bounds;
    };

    void addSection (const juce::String& title, const juce::String& toggleId, int cols, int rows,
                     std::vector<juce::String> ids);
    void timerCallback() override;
    void matchTarget();
    void drawGrBar (juce::Graphics&, juce::Rectangle<float>, const juce::String& name, float grDb, float rangeDb);

    MasterChainAudioProcessor& proc;
    MasterLookAndFeel lnf;

    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;

    juce::TextButton resetButton { "Reset meter" }, matchButton { "Match target" };
    juce::Label statusLabel;
    SpectrumAnalyzer analyzer { proc };

    juce::Rectangle<int> meterArea, grArea;

    float grDisp[4] {};
    float lufsM = -100.0f, lufsS = -100.0f, lufsI = -100.0f, peakDb = -100.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterChainAudioProcessorEditor)
};
