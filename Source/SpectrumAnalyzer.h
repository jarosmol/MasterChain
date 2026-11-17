#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

// Spektralny analyzer: vstup (sivo), vystup (modro), krivka EQ (zlto),
// deliace frekvencie multibandu. Logaritmicka os 20 Hz – 20 kHz,
// sklon 4.5 dB/okt (ako v mastering analyzeroch), aby hudba vyzerala "rovno".
class SpectrumAnalyzer : public juce::Component
{
public:
    explicit SpectrumAnalyzer (MasterChainAudioProcessor&);

    void update();   // volat z GUI timera
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int fftOrder = 13;
    static constexpr int fftSize = 1 << fftOrder;

    struct Channel
    {
        std::vector<float> history = std::vector<float> ((size_t) fftSize, 0.0f);
        int writePos = 0;
        std::vector<float> smoothedDb = std::vector<float> ((size_t) fftSize / 2 + 1, -120.0f);
    };

    void pullAndAnalyse (AnalyzerFifo&, Channel&);
    juce::Path buildPath (const Channel&, juce::Rectangle<float> area, bool closed) const;
    float freqToX (float f, juce::Rectangle<float> area) const;
    float xToFreq (float x, juce::Rectangle<float> area) const;
    float dbToY (float db, juce::Rectangle<float> area) const;
    double sampleRate() const;

    MasterChainAudioProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
    std::vector<float> pullBuffer = std::vector<float> ((size_t) fftSize, 0.0f);

    Channel inCh, outCh;
    juce::Rectangle<float> plot;

    static constexpr float minFreq = 20.0f, maxFreq = 20000.0f;
    static constexpr float minDb = -84.0f, maxDb = 0.0f, eqRangeDb = 12.0f, tiltDbPerOct = 4.5f;
};
