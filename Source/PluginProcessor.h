#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"

// Lock-free FIFO: audio vlakno zapisuje vzorky, GUI ich cita pre analyzer
class AnalyzerFifo
{
public:
    void push (const float* samples, int num) noexcept
    {
        const auto w = fifo.write (num);
        if (w.blockSize1 > 0) std::copy (samples, samples + w.blockSize1, data.begin() + w.startIndex1);
        if (w.blockSize2 > 0) std::copy (samples + w.blockSize1, samples + w.blockSize1 + w.blockSize2, data.begin() + w.startIndex2);
    }

    int pull (float* dest, int maxNum) noexcept
    {
        const auto r = fifo.read (maxNum);
        if (r.blockSize1 > 0) std::copy (data.begin() + r.startIndex1, data.begin() + r.startIndex1 + r.blockSize1, dest);
        if (r.blockSize2 > 0) std::copy (data.begin() + r.startIndex2, data.begin() + r.startIndex2 + r.blockSize2, dest + r.blockSize1);
        return r.blockSize1 + r.blockSize2;
    }

private:
    static constexpr int size = 1 << 15;
    juce::AbstractFifo fifo { size };
    std::vector<float> data = std::vector<float> ((size_t) size, 0.0f);
};

class MasterChainAudioProcessor : public juce::AudioProcessor
{
public:
    MasterChainAudioProcessor();
    ~MasterChainAudioProcessor() override = default;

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
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }

    void requestMeterReset() { meterResetRequested.store (true); }

    // hodnoty pre GUI (zapisuje audio vlakno, cita GUI)
    std::atomic<float> grLow { 0.0f }, grMid { 0.0f }, grHigh { 0.0f }, grLimiter { 0.0f };
    std::atomic<float> lufsMomentary { -100.0f }, lufsShort { -100.0f }, lufsIntegrated { -100.0f };
    std::atomic<float> outPeak { 0.0f };

    AnalyzerFifo analyzerIn, analyzerOut;

private:
    void updateParameters();

    juce::AudioProcessorValueTreeState apvts;

    // parametre
    std::atomic<float> *pInGain{}, *pEqOn{}, *pHpFreq{}, *pLowFreq{}, *pLowGain{}, *pMidFreq{}, *pMidGain{}, *pMidQ{},
                       *pHighFreq{}, *pHighGain{},
                       *pMbOn{}, *pXLow{}, *pXHigh{}, *pLowThr{}, *pMidThr{}, *pHighThr{}, *pLowRatio{}, *pMidRatio{},
                       *pHighRatio{}, *pLowMakeup{}, *pMidMakeup{}, *pHighMakeup{}, *pAttack{}, *pRelease{},
                       *pSatOn{}, *pDrive{}, *pSatMix{},
                       *pWidthOn{}, *pWidth{}, *pMonoFreq{},
                       *pLimOn{}, *pLimGain{}, *pCeiling{}, *pLimRelease{};

    double fs = 44100.0;

    // EQ
    mc::BiquadCoeffs cHp, cLow, cMid, cHigh;
    mc::BiquadState sHp[2], sLow[2], sMid[2], sHigh[2];
    float lastEq[8] { -1, -1, -1, -1, -1, -1, -1, -1 };

    // Multiband
    juce::dsp::LinkwitzRileyFilter<float> lr1, lr2, apLow;
    mc::BandCompressor compLow, compMid, compHigh;

    // Stereo
    mc::BiquadCoeffs cSide1, cSide2;
    mc::BiquadState sSide1, sSide2;
    float lastMonoFreq = -1.0f;

    // Limiter + meter
    mc::LookaheadLimiter limiter;
    mc::LoudnessMeter meter;
    std::atomic<bool> meterResetRequested { false };
    std::vector<float> scratchIn, scratchOut;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGainSm, limGainSm;
    juce::SmoothedValue<float> widthSm, driveSm, satMixSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterChainAudioProcessor)
};
