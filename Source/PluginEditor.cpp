#include "PluginEditor.h"

namespace
{
    const juce::Colour bgColour      { 0xff16181d };
    const juce::Colour panelColour   { 0xff20232a };
    const juce::Colour outlineColour { 0xff2e323b };
    const juce::Colour textColour    { 0xffd8dce4 };
    const juce::Colour dimText       { 0xff8a90a0 };
    const juce::Colour accent        { 0xff4fc3f7 };
    const juce::Colour warnColour    { 0xffffb74d };

    constexpr int cellW = 68, cellH = 98, pad = 8, gap = 10, titleH = 26, headerH = 44, meterW = 230, analyzerH = 220;

    juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String fmtLufs (float v) { return v <= -99.0f ? juce::String ("--.-") : juce::String (v, 1); }
}

//==============================================================================
MasterLookAndFeel::MasterLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bgColour);
    setColour (juce::Slider::textBoxTextColourId, textColour);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
    setColour (juce::Label::textColourId, dimText);
    setColour (juce::TextButton::buttonColourId, outlineColour);
    setColour (juce::TextButton::textColourOffId, textColour);
    setColour (juce::ToggleButton::textColourId, dimText);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::ToggleButton::tickDisabledColourId, dimText);
}

void MasterLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                          float pos, float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float lineW = 3.0f, arcR = radius - lineW * 0.5f;
    const bool enabled = s.isEnabled();

    juce::Path bgArc;
    bgArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, start, end, true);
    g.setColour (outlineColour);
    g.strokePath (bgArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;

    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (enabled ? accent : dimText);
        g.strokePath (valArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float bodyR = radius * 0.68f;
    g.setColour (juce::Colour (0xff2a2e37));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (enabled ? textColour : dimText);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

//==============================================================================
MasterChainAudioProcessorEditor::MasterChainAudioProcessorEditor (MasterChainAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    addSection ("EQ", "eqOn", 4, 3,
                { "hpFreq", "lowFreq", "midFreq", "highFreq",
                  "",       "lowGain", "midGain", "highGain",
                  "",       "",        "midQ",    "" });

    addSection ("MULTIBAND", "mbOn", 5, 3,
                { "lowThresh", "midThresh", "highThresh", "xLow",  "attack",
                  "lowRatio",  "midRatio",  "highRatio",  "xHigh", "release",
                  "lowMakeup", "midMakeup", "highMakeup", "",      "" });

    addSection ("SAT", "satOn", 1, 3, { "drive", "satMix", "" });
    addSection ("STEREO", "widthOn", 1, 3, { "width", "monoFreq", "" });

    addSection ("GAIN / LIMIT", "limOn", 2, 3,
                { "inGain",  "limGain",
                  "ceiling", "limRelease",
                  "targetLufs", "" });

    resetButton.onClick = [this] { proc.requestMeterReset(); statusLabel.setText ({}, juce::dontSendNotification); };
    matchButton.onClick = [this] { matchTarget(); };
    addAndMakeVisible (resetButton);
    addAndMakeVisible (matchButton);

    statusLabel.setFont (font (11.0f));
    statusLabel.setJustificationType (juce::Justification::centred);
    statusLabel.setColour (juce::Label::textColourId, warnColour);
    addAndMakeVisible (statusLabel);
    addAndMakeVisible (analyzer);

    int width = gap;
    for (auto& s : sections)
        width += s.cols * cellW + 2 * pad + gap;
    width += meterW + gap;

    setSize (width, headerH + titleH + 3 * cellH + 2 * pad + gap + analyzerH + gap);
    startTimerHz (30);
}

MasterChainAudioProcessorEditor::~MasterChainAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MasterChainAudioProcessorEditor::addSection (const juce::String& title, const juce::String& toggleId,
                                                  int cols, int rows, std::vector<juce::String> ids)
{
    Section s;
    s.title = title;
    s.cols = cols;
    s.rows = rows;
    s.ids = std::move (ids);

    s.toggle = std::make_unique<juce::ToggleButton>();
    s.toggle->setTooltip ("Section on/off");
    addAndMakeVisible (*s.toggle);
    s.toggleAttachment = std::make_unique<ButtonAttachment> (proc.getAPVTS(), toggleId, *s.toggle);

    for (auto& id : s.ids)
    {
        if (id.isEmpty())
            continue;

        auto k = std::make_unique<Knob>();
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, cellW, 16);
        k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        k->slider.setColour (juce::Slider::textBoxTextColourId, textColour);
        k->slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);

        if (auto* param = proc.getAPVTS().getParameter (id))
            k->label.setText (param->getName (24), juce::dontSendNotification);

        k->label.setFont (font (11.5f));
        k->label.setJustificationType (juce::Justification::centred);

        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
        k->attachment = std::make_unique<SliderAttachment> (proc.getAPVTS(), id, k->slider);

        knobs[id] = std::move (k);
    }

    sections.push_back (std::move (s));
}

//==============================================================================
void MasterChainAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (gap, 0);
    area.removeFromTop (headerH);
    area.removeFromBottom (gap);
    analyzer.setBounds (area.removeFromBottom (analyzerH));
    area.removeFromBottom (gap);

    for (auto& s : sections)
    {
        s.bounds = area.removeFromLeft (s.cols * cellW + 2 * pad);
        area.removeFromLeft (gap);

        auto header = s.bounds.withHeight (titleH);
        s.toggle->setBounds (header.removeFromRight (30).reduced (2, 2));

        auto grid = s.bounds.withTrimmedTop (titleH).reduced (pad, pad);
        for (size_t idx = 0; idx < s.ids.size(); ++idx)
        {
            const auto& id = s.ids[idx];
            if (id.isEmpty())
                continue;

            const int col = (int) idx % s.cols, row = (int) idx / s.cols;
            auto cell = juce::Rectangle<int> (grid.getX() + col * cellW, grid.getY() + row * cellH, cellW, cellH);
            auto& k = *knobs[id];
            k.label.setBounds (cell.removeFromTop (14));
            k.slider.setBounds (cell.reduced (2, 0).withTrimmedBottom (6));
        }
    }

    // GR metre v multiband sekcii (posledny riadok, 2 volne bunky)
    {
        const auto& mb = sections[1];
        auto grid = mb.bounds.withTrimmedTop (titleH).reduced (pad, pad);
        grArea = juce::Rectangle<int> (grid.getX() + 3 * cellW, grid.getY() + 2 * cellH, 2 * cellW, cellH).reduced (4, 6);
    }

    meterArea = area.withWidth (meterW);
    auto buttons = meterArea.reduced (pad).removeFromBottom (58);
    statusLabel.setBounds (buttons.removeFromBottom (24));
    resetButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2));
    matchButton.setBounds (buttons.reduced (2));
}

void MasterChainAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);

    // Hlavicka
    g.setColour (textColour);
    g.setFont (font (20.0f, true));
    g.drawText ("MASTERCHAIN", getLocalBounds().removeFromTop (headerH).reduced (gap + 2, 0), juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (font (12.0f));
    g.drawText ("EQ  >  Multiband  >  Saturation  >  Stereo  >  Limiter",
                getLocalBounds().removeFromTop (headerH).reduced (gap + 2, 0), juce::Justification::centredRight);

    // Panely
    for (auto& s : sections)
    {
        g.setColour (panelColour);
        g.fillRoundedRectangle (s.bounds.toFloat(), 6.0f);
        g.setColour (outlineColour);
        g.drawRoundedRectangle (s.bounds.toFloat().reduced (0.5f), 6.0f, 1.0f);

        const bool on = s.toggle->getToggleState();
        g.setColour (on ? accent : dimText);
        g.setFont (font (13.0f, true));
        g.drawText (s.title, s.bounds.withHeight (titleH).reduced (pad, 0), juce::Justification::centredLeft);
    }

    // Gain reduction multiband
    {
        auto r = grArea.toFloat();
        const float h = r.getHeight() / 3.0f;
        drawGrBar (g, r.removeFromTop (h).reduced (0, 3), "L", grDisp[0], 12.0f);
        drawGrBar (g, r.removeFromTop (h).reduced (0, 3), "M", grDisp[1], 12.0f);
        drawGrBar (g, r.removeFromTop (h).reduced (0, 3), "H", grDisp[2], 12.0f);
    }

    // Meter panel
    g.setColour (panelColour);
    g.fillRoundedRectangle (meterArea.toFloat(), 6.0f);
    g.setColour (outlineColour);
    g.drawRoundedRectangle (meterArea.toFloat().reduced (0.5f), 6.0f, 1.0f);

    auto m = meterArea.reduced (pad);
    g.setColour (accent);
    g.setFont (font (13.0f, true));
    g.drawText ("LOUDNESS", m.removeFromTop (titleH - pad), juce::Justification::centredLeft);

    const float target = proc.getAPVTS().getRawParameterValue ("targetLufs")->load();

    auto row = [&] (const juce::String& name, const juce::String& value, juce::Colour c, float size)
    {
        auto r = m.removeFromTop ((int) size + 8);
        g.setColour (dimText);
        g.setFont (font (11.5f));
        g.drawText (name, r, juce::Justification::centredLeft);
        g.setColour (c);
        g.setFont (font (size, true));
        g.drawText (value, r, juce::Justification::centredRight);
    };

    const bool iValid = lufsI > -99.0f;
    const auto iColour = ! iValid ? dimText : (std::abs (lufsI - target) <= 1.0f ? juce::Colour (0xff81c784) : warnColour);

    row ("Integrated", fmtLufs (lufsI) + " LUFS", iColour, 22.0f);
    row ("Short-term", fmtLufs (lufsS) + " LUFS", textColour, 14.0f);
    row ("Momentary",  fmtLufs (lufsM) + " LUFS", textColour, 14.0f);
    row ("Peak", (peakDb <= -99.0f ? juce::String ("--.-") : juce::String (peakDb, 1)) + " dBFS",
         peakDb > -0.1f ? juce::Colours::red : textColour, 14.0f);
    row ("Target", juce::String (target, 1) + " LUFS", dimText, 12.0f);

    m.removeFromTop (6);
    drawGrBar (g, m.removeFromTop (20).toFloat(), "Lim", grDisp[3], 12.0f);
}

void MasterChainAudioProcessorEditor::drawGrBar (juce::Graphics& g, juce::Rectangle<float> r,
                                                 const juce::String& name, float grDb, float rangeDb)
{
    g.setColour (dimText);
    g.setFont (font (11.0f));
    g.drawText (name, r.removeFromLeft (26.0f), juce::Justification::centredLeft);

    auto valueArea = r.removeFromRight (40.0f);
    g.drawText (juce::String (grDb, 1), valueArea, juce::Justification::centredRight);

    g.setColour (outlineColour);
    g.fillRoundedRectangle (r, 2.0f);

    const float frac = juce::jlimit (0.0f, 1.0f, -grDb / rangeDb);
    g.setColour (warnColour);
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * frac), 2.0f);
}

//==============================================================================
void MasterChainAudioProcessorEditor::timerCallback()
{
    const float gr[4] { proc.grLow.load(), proc.grMid.load(), proc.grHigh.load(), proc.grLimiter.load() };
    for (int i = 0; i < 4; ++i)
        grDisp[i] = gr[i] < grDisp[i] ? gr[i] : grDisp[i] + (gr[i] - grDisp[i]) * 0.25f; // rychly utok, pomaly navrat

    lufsM = proc.lufsMomentary.load();
    lufsS = proc.lufsShort.load();
    lufsI = proc.lufsIntegrated.load();

    const float pk = mc::gainToDb (proc.outPeak.exchange (0.0f));
    peakDb = pk > peakDb ? pk : juce::jmax (-100.0f, peakDb - 0.5f);

    repaint (meterArea);
    repaint (grArea);
    analyzer.update();
}

void MasterChainAudioProcessorEditor::matchTarget()
{
    const float integrated = proc.lufsIntegrated.load();
    if (integrated <= -99.0f)
    {
        statusLabel.setText ("Play the song first (whole or chorus)", juce::dontSendNotification);
        return;
    }

    auto& apvts = proc.getAPVTS();
    const float target = apvts.getRawParameterValue ("targetLufs")->load();
    const float current = apvts.getRawParameterValue ("limGain")->load();
    const float diff = target - integrated;

    if (auto* param = apvts.getParameter ("limGain"))
    {
        const float newValue = juce::jlimit (-12.0f, 24.0f, current + diff);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (newValue));
        param->endChangeGesture();

        statusLabel.setText ("Gain " + juce::String (diff >= 0 ? "+" : "") + juce::String (diff, 1)
                                 + " dB  -  replay & press again",
                             juce::dontSendNotification);
    }

    proc.requestMeterReset();
}
