#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    using APF  = juce::AudioParameterFloat;
    using APB  = juce::AudioParameterBool;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::NormalisableRange<float> freqRange (float lo, float hi)
    {
        juce::NormalisableRange<float> r (lo, hi, 0.1f);
        r.setSkewForCentre (std::sqrt (lo * hi));
        return r;
    }

    juce::NormalisableRange<float> skewed (float lo, float hi, float step, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    Attr dbAttr()
    {
        return Attr().withLabel ("dB")
                     .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
    }

    Attr hzAttr()
    {
        return Attr().withLabel ("Hz")
                     .withStringFromValueFunction ([] (float v, int)
                     {
                         if (v < 1.0f)    return juce::String ("Off");
                         if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " Hz";
                         return juce::String (v / 1000.0f, 2) + " kHz";
                     })
                     .withValueFromStringFunction ([] (const juce::String& s)
                     {
                         const auto v = s.getFloatValue();
                         return s.containsIgnoreCase ("k") ? v * 1000.0f : v;
                     });
    }

    Attr msAttr()
    {
        return Attr().withLabel ("ms")
                     .withStringFromValueFunction ([] (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + " ms"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
    }

    Attr ratioAttr()
    {
        return Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + ":1"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
    }

    Attr pctAttr()
    {
        return Attr().withLabel ("%")
                     .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
    }

    Attr lufsAttr()
    {
        return Attr().withLabel ("LUFS")
                     .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " LUFS"; })
                     .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout MasterChainAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto id = [] (const char* s) { return juce::ParameterID { s, 1 }; };

    // Vstup
    p.push_back (std::make_unique<APF> (id ("inGain"), "Input", juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr()));

    // EQ
    p.push_back (std::make_unique<APB> (id ("eqOn"), "EQ On", true));
    p.push_back (std::make_unique<APF> (id ("hpFreq"),   "Low Cut",   freqRange (10.0f, 300.0f),     20.0f,   hzAttr()));
    p.push_back (std::make_unique<APF> (id ("lowFreq"),  "Low Freq",  freqRange (30.0f, 500.0f),     100.0f,  hzAttr()));
    p.push_back (std::make_unique<APF> (id ("lowGain"),  "Low Gain",  juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, dbAttr()));
    p.push_back (std::make_unique<APF> (id ("midFreq"),  "Mid Freq",  freqRange (150.0f, 10000.0f),  1000.0f, hzAttr()));
    p.push_back (std::make_unique<APF> (id ("midGain"),  "Mid Gain",  juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, dbAttr()));
    p.push_back (std::make_unique<APF> (id ("midQ"),     "Mid Q",     skewed (0.2f, 5.0f, 0.01f, 1.0f), 0.7f));
    p.push_back (std::make_unique<APF> (id ("highFreq"), "High Freq", freqRange (1500.0f, 18000.0f), 8000.0f, hzAttr()));
    p.push_back (std::make_unique<APF> (id ("highGain"), "High Gain", juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, dbAttr()));

    // Multiband kompresor
    p.push_back (std::make_unique<APB> (id ("mbOn"), "Multiband On", true));
    p.push_back (std::make_unique<APF> (id ("xLow"),  "X-Over Low",  freqRange (50.0f, 600.0f),    200.0f,  hzAttr()));
    p.push_back (std::make_unique<APF> (id ("xHigh"), "X-Over High", freqRange (1000.0f, 10000.0f), 3000.0f, hzAttr()));

    for (auto [key, name] : { std::pair { "low", "Low" }, std::pair { "mid", "Mid" }, std::pair { "high", "High" } })
    {
        const juce::String k (key), n (name);
        p.push_back (std::make_unique<APF> (juce::ParameterID { k + "Thresh", 1 }, n + " Thresh",
                                            juce::NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -20.0f, dbAttr()));
        p.push_back (std::make_unique<APF> (juce::ParameterID { k + "Ratio", 1 }, n + " Ratio",
                                            skewed (1.0f, 10.0f, 0.1f, 3.0f), 1.5f, ratioAttr()));
        p.push_back (std::make_unique<APF> (juce::ParameterID { k + "Makeup", 1 }, n + " Makeup",
                                            juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, dbAttr()));
    }

    p.push_back (std::make_unique<APF> (id ("attack"),  "Attack",  skewed (0.5f, 100.0f, 0.1f, 15.0f),  20.0f,  msAttr()));
    p.push_back (std::make_unique<APF> (id ("release"), "Release", skewed (10.0f, 1000.0f, 1.0f, 150.0f), 150.0f, msAttr()));

    // Saturacia
    p.push_back (std::make_unique<APB> (id ("satOn"), "Saturation On", false));
    p.push_back (std::make_unique<APF> (id ("drive"),  "Drive", juce::NormalisableRange<float> (0.0f, 18.0f, 0.1f), 3.0f, dbAttr()));
    p.push_back (std::make_unique<APF> (id ("satMix"), "Mix",   juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, pctAttr()));

    // Stereo
    p.push_back (std::make_unique<APB> (id ("widthOn"), "Stereo On", true));
    p.push_back (std::make_unique<APF> (id ("width"),    "Width",     juce::NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, pctAttr()));
    p.push_back (std::make_unique<APF> (id ("monoFreq"), "Mono Bass", juce::NormalisableRange<float> (0.0f, 300.0f, 1.0f), 120.0f, hzAttr()));

    // Limiter
    p.push_back (std::make_unique<APB> (id ("limOn"), "Limiter On", true));
    p.push_back (std::make_unique<APF> (id ("limGain"),    "Gain",       juce::NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f, dbAttr()));
    p.push_back (std::make_unique<APF> (id ("ceiling"),    "Ceiling",    juce::NormalisableRange<float> (-6.0f, 0.0f, 0.1f), -1.0f, dbAttr()));
    p.push_back (std::make_unique<APF> (id ("limRelease"), "Lim Release", skewed (1.0f, 1000.0f, 1.0f, 80.0f), 80.0f, msAttr()));
    p.push_back (std::make_unique<APF> (id ("targetLufs"), "Target",     juce::NormalisableRange<float> (-24.0f, -5.0f, 0.5f), -14.0f, lufsAttr()));

    return { p.begin(), p.end() };
}

//==============================================================================
MasterChainAudioProcessor::MasterChainAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    auto get = [this] (const char* pid)
    {
        auto* v = apvts.getRawParameterValue (pid);
        jassert (v != nullptr);
        return v;
    };

    pInGain = get ("inGain");
    pEqOn = get ("eqOn"); pHpFreq = get ("hpFreq"); pLowFreq = get ("lowFreq"); pLowGain = get ("lowGain");
    pMidFreq = get ("midFreq"); pMidGain = get ("midGain"); pMidQ = get ("midQ");
    pHighFreq = get ("highFreq"); pHighGain = get ("highGain");
    pMbOn = get ("mbOn"); pXLow = get ("xLow"); pXHigh = get ("xHigh");
    pLowThr = get ("lowThresh"); pMidThr = get ("midThresh"); pHighThr = get ("highThresh");
    pLowRatio = get ("lowRatio"); pMidRatio = get ("midRatio"); pHighRatio = get ("highRatio");
    pLowMakeup = get ("lowMakeup"); pMidMakeup = get ("midMakeup"); pHighMakeup = get ("highMakeup");
    pAttack = get ("attack"); pRelease = get ("release");
    pSatOn = get ("satOn"); pDrive = get ("drive"); pSatMix = get ("satMix");
    pWidthOn = get ("widthOn"); pWidth = get ("width"); pMonoFreq = get ("monoFreq");
    pLimOn = get ("limOn"); pLimGain = get ("limGain"); pCeiling = get ("ceiling"); pLimRelease = get ("limRelease");
}

bool MasterChainAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet();
}

void MasterChainAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;

    for (int c = 0; c < 2; ++c)
    {
        sHp[c].reset(); sLow[c].reset(); sMid[c].reset(); sHigh[c].reset();
    }
    std::fill (std::begin (lastEq), std::end (lastEq), -1.0f);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    lr1.prepare (spec);
    lr2.prepare (spec);
    apLow.prepare (spec);
    apLow.setType (juce::dsp::LinkwitzRileyFilterType::allpass);

    compLow.prepare (fs); compMid.prepare (fs); compHigh.prepare (fs);

    sSide1.reset(); sSide2.reset();
    lastMonoFreq = -1.0f;

    limiter.prepare (fs, 2.0);
    setLatencySamples (limiter.getLatency());

    meter.prepare (fs);

    scratchIn.assign ((size_t) juce::jmax (samplesPerBlock, 8192), 0.0f);
    scratchOut.assign (scratchIn.size(), 0.0f);

    inGainSm.reset (fs, 0.05);  inGainSm.setCurrentAndTargetValue (mc::dbToGain (pInGain->load()));
    limGainSm.reset (fs, 0.05); limGainSm.setCurrentAndTargetValue (mc::dbToGain (pLimGain->load()));
    widthSm.reset (fs, 0.05);   widthSm.setCurrentAndTargetValue (pWidth->load() * 0.01f);
    driveSm.reset (fs, 0.05);   driveSm.setCurrentAndTargetValue (mc::dbToGain (pDrive->load()));
    satMixSm.reset (fs, 0.05);  satMixSm.setCurrentAndTargetValue (pSatMix->load() * 0.01f);

    updateParameters();
}

void MasterChainAudioProcessor::updateParameters()
{
    // EQ – koeficienty len pri zmene
    const float eq[8] { pHpFreq->load(), pLowFreq->load(), pLowGain->load(), pMidFreq->load(),
                        pMidGain->load(), pMidQ->load(), pHighFreq->load(), pHighGain->load() };

    if (! std::equal (std::begin (eq), std::end (eq), std::begin (lastEq)))
    {
        cHp   = mc::design::highPass  (fs, eq[0], 0.7071);
        cLow  = mc::design::lowShelf  (fs, eq[1], 0.7071, eq[2]);
        cMid  = mc::design::peak      (fs, eq[3], eq[5], eq[4]);
        cHigh = mc::design::highShelf (fs, eq[6], 0.7071, eq[7]);
        std::copy (std::begin (eq), std::end (eq), std::begin (lastEq));
    }

    // Multiband
    const float xl = pXLow->load();
    const float xh = std::max (pXHigh->load(), xl * 1.5f);
    lr1.setCutoffFrequency (xl);
    apLow.setCutoffFrequency (xh);
    lr2.setCutoffFrequency (xh);

    const float atk = pAttack->load(), rel = pRelease->load();
    compLow.set  (pLowThr->load(),  pLowRatio->load(),  atk * 1.5f, rel * 1.5f, pLowMakeup->load()); // basy pomalsie
    compMid.set  (pMidThr->load(),  pMidRatio->load(),  atk,        rel,        pMidMakeup->load());
    compHigh.set (pHighThr->load(), pHighRatio->load(), atk * 0.6f, rel * 0.7f, pHighMakeup->load()); // vysky rychlejsie

    // Mono bass – Butterworth 4. radu (2 biquady) na side signale
    const float mf = pMonoFreq->load();
    if (mf != lastMonoFreq)
    {
        if (mf >= 20.0f)
        {
            cSide1 = mc::design::highPass (fs, mf, 0.5412);
            cSide2 = mc::design::highPass (fs, mf, 1.3066);
        }
        lastMonoFreq = mf;
    }

    limiter.set (pCeiling->load(), pLimRelease->load());

    inGainSm.setTargetValue  (mc::dbToGain (pInGain->load()));
    limGainSm.setTargetValue (mc::dbToGain (pLimGain->load()));
    widthSm.setTargetValue   (pWidth->load() * 0.01f);
    driveSm.setTargetValue   (mc::dbToGain (pDrive->load()));
    satMixSm.setTargetValue  (pSatMix->load() * 0.01f);
}

void MasterChainAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    if (buffer.getNumChannels() < 2)
        return;

    if (meterResetRequested.exchange (false))
        meter.reset();

    updateParameters();

    const bool eqOn    = pEqOn->load()    > 0.5f;
    const bool mbOn    = pMbOn->load()    > 0.5f;
    const bool satOn   = pSatOn->load()   > 0.5f;
    const bool widthOn = pWidthOn->load() > 0.5f;
    const bool limOn   = pLimOn->load()   > 0.5f;
    const bool monoOn  = lastMonoFreq >= 20.0f;

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);

    float minGrLow = 0.0f, minGrMid = 0.0f, minGrHigh = 0.0f, minLim = 1.0f, peak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inG = inGainSm.getNextValue();
        const float limG = limGainSm.getNextValue();
        const float width = widthSm.getNextValue();
        const float drive = driveSm.getNextValue();
        const float satMix = satMixSm.getNextValue();

        const bool toAnalyzer = i < (int) scratchIn.size();
        if (toAnalyzer)
            scratchIn[(size_t) i] = 0.5f * (L[i] + R[i]);

        float x[2] { L[i] * inG, R[i] * inG };

        // 1) EQ
        if (eqOn)
        {
            for (int c = 0; c < 2; ++c)
            {
                float v = sHp[c].process (cHp, x[c]);
                v = sLow[c].process (cLow, v);
                v = sMid[c].process (cMid, v);
                x[c] = sHigh[c].process (cHigh, v);
            }
        }

        // 2) Multiband kompresia (3 pasma, Linkwitz-Riley, linkovany stereo detektor)
        if (mbOn)
        {
            float lo[2], mi[2], hi[2];
            for (int c = 0; c < 2; ++c)
            {
                float rest;
                lr1.processSample (c, x[c], lo[c], rest);
                lr2.processSample (c, rest, mi[c], hi[c]);
                lo[c] = apLow.processSample (c, lo[c]); // fazova kompenzacia
            }

            const float gL = compLow.process  (std::max (std::abs (lo[0]), std::abs (lo[1])));
            const float gM = compMid.process  (std::max (std::abs (mi[0]), std::abs (mi[1])));
            const float gH = compHigh.process (std::max (std::abs (hi[0]), std::abs (hi[1])));

            for (int c = 0; c < 2; ++c)
                x[c] = lo[c] * gL + mi[c] * gM + hi[c] * gH;

            minGrLow  = std::min (minGrLow,  compLow.getGainReductionDb());
            minGrMid  = std::min (minGrMid,  compMid.getGainReductionDb());
            minGrHigh = std::min (minGrHigh, compHigh.getGainReductionDb());
        }

        // 3) Saturacia (jemna tanh, pri nizkych urovniach unity gain)
        if (satOn)
        {
            for (int c = 0; c < 2; ++c)
            {
                const float wet = std::tanh (x[c] * drive) / drive;
                x[c] += satMix * (wet - x[c]);
            }
        }

        // 4) Stereo sirka + mono basy
        if (widthOn)
        {
            const float mid = 0.5f * (x[0] + x[1]);
            float side = 0.5f * (x[0] - x[1]) * width;
            if (monoOn)
                side = sSide2.process (cSide2, sSide1.process (cSide1, side));
            x[0] = mid + side;
            x[1] = mid - side;
        }

        // 5) Limiter (vzdy prechadza delay line kvoli konstantnej latencii)
        if (limOn)
        {
            x[0] *= limG;
            x[1] *= limG;
        }
        limiter.process (x[0], x[1], limOn);
        minLim = std::min (minLim, limiter.getGain());

        // 6) Meranie
        meter.process (x[0], x[1]);
        peak = std::max ({ peak, std::abs (x[0]), std::abs (x[1]) });

        L[i] = x[0];
        R[i] = x[1];

        if (toAnalyzer)
            scratchOut[(size_t) i] = 0.5f * (x[0] + x[1]);
    }

    const int toPush = juce::jmin (numSamples, (int) scratchIn.size());
    analyzerIn.push (scratchIn.data(), toPush);
    analyzerOut.push (scratchOut.data(), toPush);

    grLow.store (minGrLow);
    grMid.store (minGrMid);
    grHigh.store (minGrHigh);
    grLimiter.store (mc::gainToDb (minLim));
    lufsMomentary.store (meter.getMomentary());
    lufsShort.store (meter.getShortTerm());
    lufsIntegrated.store (meter.getIntegrated());
    if (peak > outPeak.load())
        outPeak.store (peak);
}

//==============================================================================
void MasterChainAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MasterChainAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MasterChainAudioProcessor::createEditor()
{
    return new MasterChainAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MasterChainAudioProcessor();
}
