#include "PluginEditor.h"

//==============================================================================
CleanLookAndFeel::CleanLookAndFeel()
{
    setColour (juce::Label::textColourId, theme::muted);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, theme::accent.withAlpha (0.35f));
    setColour (juce::ToggleButton::tickColourId, theme::accent);
    setColour (juce::ComboBox::backgroundColourId, theme::panel);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::outlineColourId, theme::track);
    setColour (juce::ComboBox::arrowColourId, theme::muted);
    setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
    setColour (juce::TooltipWindow::backgroundColourId, theme::panel);
    setColour (juce::TooltipWindow::textColourId, theme::text);
    setColour (juce::TooltipWindow::outlineColourId, theme::track);
}

void CleanLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;
    const float thickness = radius > 36.0f ? 4.0f : 3.0f;
    const juce::PathStrokeType stroke (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path trackPath;
    trackPath.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (theme::track);
    g.strokePath (trackPath, stroke);

    // value arc: from the left end, or from the centre for bipolar controls
    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float from = bipolar ? startAngle + 0.5f * (endAngle - startAngle) : startAngle;
    juce::Path valuePath;
    valuePath.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (slider.isEnabled() ? theme::accent : theme::muted);
    g.strokePath (valuePath, stroke);

    const float bodyR = arcR - thickness - 4.0f;
    g.setColour (theme::panel.brighter (0.08f));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.25f, -bodyR + 3.0f, 2.5f, bodyR * 0.42f, 1.25f);
    g.setColour (theme::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void CleanLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto area = b.getLocalBounds().toFloat();
    const float pillW = 34.0f, pillH = 18.0f;
    const juce::Rectangle<float> pill (area.getX(), area.getCentreY() - pillH * 0.5f, pillW, pillH);
    const bool on = b.getToggleState();

    g.setColour (on ? b.findColour (juce::ToggleButton::tickColourId) : theme::track);
    g.fillRoundedRectangle (pill, pillH * 0.5f);
    g.setColour (on ? theme::background : theme::muted);
    g.fillEllipse (on ? pill.getRight() - pillH + 3.0f : pill.getX() + 3.0f, pill.getY() + 3.0f, pillH - 6.0f, pillH - 6.0f);

    g.setColour (on || highlighted ? theme::text : theme::muted);
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawText (b.getButtonText(), area.withTrimmedLeft (pillW + 8.0f), juce::Justification::centredLeft);
}

void CleanLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (box.hasKeyboardFocus (true) ? theme::accent : theme::track);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) w - 18.0f, cy = (float) h * 0.5f;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.0f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (theme::muted);
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

juce::Font CleanLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (14.0f));
}

//==============================================================================
ClubMasterAudioProcessorEditor::ClubMasterAudioProcessorEditor (ClubMasterAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);
    setSize (760, 440);

    setupKnob (loudness, "LOUDNESS", "loudness", " %", 0, "How hard the limiter is pushed. Raise until it sounds loud enough - watch the LUFS number.");
    setupKnob (punch,    "PUNCH",    "punch",    " %", 0, "3-band glue compression. Tightens lows and keeps the kick hitting. More = denser.");
    setupKnob (warmth,   "WARMTH",   "warmth",   " %", 0, "Soft saturation: adds harmonics and rounds peaks for a fuller sound.");
    setupKnob (width,    "WIDTH",    "width",    " %", 0, "Stereo width. 100% = unchanged, 0% = mono, above 100% = wider.");

    setupKnob (bass,    "Bass",    "bass",    " dB", 1, "Low shelf at 100 Hz. Add weight or trim a boomy low end.");
    setupKnob (air,     "Air",     "air",     " dB", 1, "High shelf at 9 kHz. Adds sparkle and openness, or tames harshness.");
    setupKnob (lowcut,  "Low Cut", "lowcut",  " Hz", 0, "Removes inaudible sub-rumble that wastes headroom. 0 = off.");
    setupKnob (release, "Release", "release", " ms", 0, "Limiter recovery time. Shorter = louder and punchier; longer = smoother.");
    setupKnob (ceiling, "Ceiling", "ceiling", " dB", 1, "Maximum output level (true-peak). -1.0 dB is a safe choice for streaming.");
    setupKnob (output,  "Output",  "output",  " dB", 1, "Final output trim (applied after the limiter).");

    for (size_t i = 0; i < cm::presets().size(); ++i)
        presetBox.addItem (cm::presets()[i].name, (int) i + 1);
    presetBox.setTextWhenNothingSelected ("Choose a style...");
    presetBox.setTooltip ("Starting points for different genres. Pick one, then fine-tune.");
    presetBox.onChange = [this] { processor.applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    bypassButton.setColour (juce::ToggleButton::tickColourId, theme::warn);
    bypassButton.setTooltip ("Compare with the unmastered signal (level is not matched - trust your ears carefully).");
    bassMonoButton.setTooltip ("Keeps everything below 120 Hz in mono. Tighter club-system bass.");
    addAndMakeVisible (bypassButton);
    addAndMakeVisible (bassMonoButton);
    bypassAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "bypass", bypassButton);
    bassMonoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "bassmono", bassMonoButton);

    startTimerHz (30);
}

ClubMasterAudioProcessorEditor::~ClubMasterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ClubMasterAudioProcessorEditor::setupKnob (Knob& k, const juce::String& name, const char* paramId,
                                                const juce::String& suffix, int decimals, const juce::String& tooltip)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    k.slider.setTextValueSuffix (suffix);
    k.slider.setNumDecimalPlacesToDisplay (decimals);
    k.slider.setTooltip (tooltip);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::Font (juce::FontOptions (12.0f)));
    k.label.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k.slider);
    if (auto* prm = processor.apvts.getParameter (paramId))
        k.slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
}

void ClubMasterAudioProcessorEditor::resized()
{
    const int W = getWidth();
    presetBox.setBounds (210, 12, 290, 32);
    bassMonoButton.setBounds (W - 24 - 90 - 20 - 100, 14, 100, 28);
    bypassButton.setBounds (W - 24 - 90, 14, 90, 28);

    mainArea  = { 24, 68, 566, 190 };
    fineArea  = { 24, 270, 566, 150 };
    meterArea = { 606, 68, W - 24 - 606, 352 };

    auto row = [] (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs)
    {
        const int w = area.getWidth() / (int) knobs.size();
        for (auto* k : knobs)
        {
            auto r = area.removeFromLeft (w);
            k->label.setBounds (r.removeFromTop (22).withTrimmedTop (6));
            k->slider.setBounds (r);
        }
    };
    row (mainArea.reduced (8, 8),  { &loudness, &punch, &warmth, &width });
    row (fineArea.reduced (8, 8).withTrimmedTop (14), { &bass, &air, &lowcut, &release, &ceiling, &output });
}

void ClubMasterAudioProcessorEditor::drawBar (juce::Graphics& g, juce::Rectangle<float> r, float v, juce::Colour c, bool fromTop) const
{
    g.setColour (theme::track);
    g.fillRoundedRectangle (r, 3.0f);
    v = juce::jlimit (0.0f, 1.0f, v);
    if (v <= 0.002f) return;
    auto fill = r.withHeight (r.getHeight() * v);
    if (! fromTop) fill.setY (r.getBottom() - fill.getHeight());
    g.setColour (c);
    g.fillRoundedRectangle (fill, 3.0f);
}

void ClubMasterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    g.setColour (theme::text);
    g.setFont (juce::Font (juce::FontOptions (17.0f, juce::Font::bold)));
    g.drawText ("CLUBMASTER", 24, 0, 180, 56, juce::Justification::centredLeft);

    g.setColour (theme::panel);
    g.fillRoundedRectangle (mainArea.toFloat(), 12.0f);
    g.fillRoundedRectangle (fineArea.toFloat(), 12.0f);
    g.fillRoundedRectangle (meterArea.toFloat(), 12.0f);

    // meter panel
    auto m = meterArea.reduced (14, 14);
    g.setColour (theme::text);
    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)));
    g.drawText (dispLufs <= -69.9f ? juce::String (juce::CharPointer_UTF8 ("-\xe2\x88\x9e")) : juce::String (dispLufs, 1),
                m.removeFromTop (38), juce::Justification::centred);
    g.setColour (theme::muted);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("LUFS  (3 s)", m.removeFromTop (16), juce::Justification::centred);
    m.removeFromTop (14);

    auto labels = m.removeFromBottom (18);
    const int colW = m.getWidth() / 3;
    const char* names[3] = { "OUT", "LIMIT", "PUNCH" };
    for (int i = 0; i < 3; ++i)
    {
        auto col = juce::Rectangle<int> (m.getX() + i * colW, m.getY(), colW, m.getHeight());
        const auto barRect = col.withSizeKeepingCentre (14, m.getHeight()).toFloat();
        if (i == 0)      drawBar (g, barRect, (dispOut + 48.0f) / 48.0f, dispOut > -0.5f ? theme::warn : theme::accent, false);
        else if (i == 1) drawBar (g, barRect, dispLimGr / 12.0f, theme::accent, true);
        else             drawBar (g, barRect, dispCompGr / 10.0f, theme::accent, true);
        g.setColour (theme::muted);
        g.drawText (names[i], juce::Rectangle<int> (col.getX() - 4, labels.getY(), colW + 8, labels.getHeight()), juce::Justification::centred);
    }

    g.setColour (theme::muted.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("FINE TUNE", fineArea.getX() + 16, fineArea.getY() + 2, 100, 18, juce::Justification::centredLeft);
}

void ClubMasterAudioProcessorEditor::timerCallback()
{
    const float o = processor.meterOut.load(), lg = processor.meterLimiterGr.load(),
                cg = processor.meterCompGr.load(), lu = processor.meterLufs.load();

    dispOut    = juce::jmax (-60.0f, o > dispOut ? o : dispOut - 1.5f);
    dispLimGr  = lg > dispLimGr ? lg : dispLimGr * 0.85f;
    dispCompGr = cg > dispCompGr ? cg : dispCompGr * 0.85f;
    dispLufs  += (lu - dispLufs) * 0.3f;
    repaint (meterArea);
}
