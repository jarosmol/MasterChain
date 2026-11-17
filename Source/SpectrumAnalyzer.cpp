#include "SpectrumAnalyzer.h"

namespace
{
    const juce::Colour gridColour { 0xff2a2e37 };
    const juce::Colour labelColour { 0xff6b7180 };
    const juce::Colour inColour { 0xff8a90a0 };
    const juce::Colour outColour { 0xff4fc3f7 };
    const juce::Colour eqColour { 0xffffd54f };
    const juce::Colour xoverColour { 0xffffb74d };

    juce::Font font (float h) { return juce::Font (juce::FontOptions (h)); }

    juce::String freqLabel (float f)
    {
        return f >= 1000.0f ? juce::String (f / 1000.0f, 0) + "k" : juce::String ((int) f);
    }
}

SpectrumAnalyzer::SpectrumAnalyzer (MasterChainAudioProcessor& p) : proc (p)
{
    setOpaque (false);
    setInterceptsMouseClicks (false, false);
}

double SpectrumAnalyzer::sampleRate() const
{
    const double sr = proc.getSampleRate();
    return sr > 1000.0 ? sr : 48000.0;
}

void SpectrumAnalyzer::resized()
{
    plot = getLocalBounds().toFloat().reduced (8.0f, 6.0f).withTrimmedLeft (22.0f).withTrimmedRight (26.0f).withTrimmedBottom (14.0f);
}

float SpectrumAnalyzer::freqToX (float f, juce::Rectangle<float> a) const
{
    return a.getX() + a.getWidth() * std::log (f / minFreq) / std::log (maxFreq / minFreq);
}

float SpectrumAnalyzer::xToFreq (float x, juce::Rectangle<float> a) const
{
    return minFreq * std::pow (maxFreq / minFreq, (x - a.getX()) / a.getWidth());
}

float SpectrumAnalyzer::dbToY (float db, juce::Rectangle<float> a) const
{
    return juce::jmap (db, minDb, maxDb, a.getBottom(), a.getY());
}

//==============================================================================
void SpectrumAnalyzer::pullAndAnalyse (AnalyzerFifo& fifo, Channel& ch)
{
    // nacitaj vsetko nove z FIFO do kruhovej historie
    for (;;)
    {
        const int n = fifo.pull (pullBuffer.data(), fftSize);
        if (n <= 0)
            break;
        for (int i = 0; i < n; ++i)
        {
            ch.history[(size_t) ch.writePos] = pullBuffer[(size_t) i];
            ch.writePos = (ch.writePos + 1) % fftSize;
        }
    }

    // posledne fftSize vzoriek v spravnom poradi
    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = ch.history[(size_t) ((ch.writePos + i) % fftSize)];
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    // amplitudova korekcia pre Hann okno: sinus s amplitudou A -> 0 dB pri A = 1
    const float norm = 4.0f / (float) fftSize;
    const double binHz = sampleRate() / fftSize;

    for (int k = 1; k <= fftSize / 2; ++k)
    {
        const float f = (float) (k * binHz);
        const float tilt = tiltDbPerOct * std::log2 (juce::jmax (1.0f, f) / 1000.0f);
        const float db = juce::Decibels::gainToDecibels (fftData[(size_t) k] * norm, -140.0f) + tilt;

        auto& s = ch.smoothedDb[(size_t) k];
        s = db > s ? s + (db - s) * 0.6f   // rychly nabeh
                   : juce::jmax (db, s - 1.2f); // pomaly pokles (~36 dB/s)
    }
}

void SpectrumAnalyzer::update()
{
    pullAndAnalyse (proc.analyzerIn, inCh);
    pullAndAnalyse (proc.analyzerOut, outCh);
    repaint();
}

juce::Path SpectrumAnalyzer::buildPath (const Channel& ch, juce::Rectangle<float> a, bool closed) const
{
    juce::Path p;
    const double binHz = sampleRate() / fftSize;
    const int maxBin = fftSize / 2;
    bool started = false;

    for (float x = a.getX(); x <= a.getRight(); x += 1.0f)
    {
        const float f0 = xToFreq (x, a), f1 = xToFreq (x + 1.0f, a);
        const double b0 = f0 / binHz, b1 = f1 / binHz;
        float db;

        if (b1 - b0 < 1.0) // malo binov na pixel -> interpolacia
        {
            const int i = juce::jlimit (1, maxBin - 1, (int) b0);
            const float t = (float) juce::jlimit (0.0, 1.0, b0 - i);
            db = ch.smoothedDb[(size_t) i] + t * (ch.smoothedDb[(size_t) i + 1] - ch.smoothedDb[(size_t) i]);
        }
        else // vela binov na pixel -> maximum
        {
            db = -140.0f;
            for (int i = juce::jlimit (1, maxBin, (int) b0); i <= juce::jlimit (1, maxBin, (int) b1); ++i)
                db = juce::jmax (db, ch.smoothedDb[(size_t) i]);
        }

        const float y = juce::jlimit (a.getY(), a.getBottom(), dbToY (db, a));
        if (! started) { p.startNewSubPath (x, closed ? a.getBottom() : y); if (closed) p.lineTo (x, y); started = true; }
        else           p.lineTo (x, y);
    }

    if (closed && started)
    {
        p.lineTo (a.getRight(), a.getBottom());
        p.closeSubPath();
    }
    return p;
}

//==============================================================================
void SpectrumAnalyzer::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff20232a));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (juce::Colour (0xff2e323b));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    const auto a = plot;

    // mriezka – frekvencie
    g.setFont (font (10.0f));
    for (float f : { 30.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = freqToX (f, a);
        g.setColour (gridColour);
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (labelColour);
        g.drawText (freqLabel (f), juce::Rectangle<float> (x - 20.0f, a.getBottom() + 1.0f, 40.0f, 13.0f), juce::Justification::centred);
    }

    // mriezka – dB (vlavo spektrum, vpravo EQ)
    for (float db = maxDb; db >= minDb; db -= 12.0f)
    {
        const float y = dbToY (db, a);
        g.setColour (gridColour);
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (labelColour);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (a.getX() - 26.0f, y - 6.0f, 22.0f, 12.0f), juce::Justification::centredRight);
    }

    auto eqToY = [&] (float db) { return juce::jmap (db, -eqRangeDb, eqRangeDb, a.getBottom(), a.getY()); };
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        g.setColour (eqColour.withAlpha (0.55f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (a.getRight() + 3.0f, eqToY (db) - 6.0f, 24.0f, 12.0f),
                    juce::Justification::centredLeft);
    }

    auto& apvts = proc.getAPVTS();
    auto param = [&] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    // deliace frekvencie multibandu
    if (param ("mbOn") > 0.5f)
    {
        const float xl = param ("xLow");
        const float xh = juce::jmax (param ("xHigh"), xl * 1.5f);
        for (float f : { xl, xh })
        {
            const float x = freqToX (f, a);
            const float pattern[] { 4.0f, 4.0f };
            g.setColour (xoverColour.withAlpha (0.6f));
            g.drawDashedLine ({ x, a.getY(), x, a.getBottom() }, pattern, 2, 1.0f);
        }
    }

    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (a.toNearestInt());

        // spektrum vstupu (vypln) a vystupu (ciara + jemna vypln)
        g.setColour (inColour.withAlpha (0.22f));
        g.fillPath (buildPath (inCh, a, true));

        g.setColour (outColour.withAlpha (0.12f));
        g.fillPath (buildPath (outCh, a, true));
        g.setColour (outColour);
        g.strokePath (buildPath (outCh, a, false), juce::PathStrokeType (1.5f));

        // krivka EQ
        if (param ("eqOn") > 0.5f)
        {
            const double fs = sampleRate();
            const auto cHp   = mc::design::highPass  (fs, param ("hpFreq"), 0.7071);
            const auto cLow  = mc::design::lowShelf  (fs, param ("lowFreq"), 0.7071, param ("lowGain"));
            const auto cMid  = mc::design::peak      (fs, param ("midFreq"), param ("midQ"), param ("midGain"));
            const auto cHigh = mc::design::highShelf (fs, param ("highFreq"), 0.7071, param ("highGain"));

            juce::Path eq;
            for (float x = a.getX(); x <= a.getRight(); x += 2.0f)
            {
                const double f = juce::jmin ((double) xToFreq (x, a), fs * 0.49);
                const float db = (float) (mc::magnitudeDb (cHp, f, fs) + mc::magnitudeDb (cLow, f, fs)
                                        + mc::magnitudeDb (cMid, f, fs) + mc::magnitudeDb (cHigh, f, fs));
                const float y = juce::jlimit (a.getY() - 2.0f, a.getBottom() + 2.0f, eqToY (db));
                if (x == a.getX()) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
            }
            g.setColour (eqColour);
            g.strokePath (eq, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // legenda
    auto legend = juce::Rectangle<float> (a.getRight() - 250.0f, a.getY() + 4.0f, 244.0f, 14.0f);
    g.setFont (font (11.0f));
    auto item = [&] (const juce::String& text, juce::Colour c)
    {
        auto r = legend.removeFromLeft (text.length() * 6.5f + 22.0f);
        g.setColour (c);
        g.fillRoundedRectangle (r.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 3.0f), 1.5f);
        g.setColour (labelColour.brighter (0.3f));
        g.drawText (text, r.withTrimmedLeft (5.0f), juce::Justification::centredLeft);
    };
    item ("In", inColour);
    item ("Out", outColour);
    item ("EQ", eqColour);
    item ("X-Over", xoverColour);

    g.setColour (labelColour);
    g.drawText ("4.5 dB/oct", juce::Rectangle<float> (a.getX() + 6.0f, a.getY() + 4.0f, 80.0f, 14.0f), juce::Justification::centredLeft);
}
