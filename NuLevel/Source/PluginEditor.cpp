#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

namespace
{
    // Rendered artwork layers (Assets/generate_assets.py -> BinaryData),
    // the NuReel rebuild approach: finish/depth lives in the art, live
    // elements (waveform, curve, fader position, pointers, meters) stay
    // code-drawn from the real engine state.
    juce::Image assetImage (const char* data, int size)
    {
        return juce::ImageCache::getFromMemory (data, size);
    }
    const juce::Image& faceBg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::face_bg_png, BinaryData::face_bg_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::face_bg_grey_png, BinaryData::face_bg_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& knobImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::knob_png, BinaryData::knob_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::knob_grey_png, BinaryData::knob_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& knobSmallImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::knob_small_png, BinaryData::knob_small_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::knob_small_grey_png, BinaryData::knob_small_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& panelTexImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::panel_tex_png, BinaryData::panel_tex_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::panel_tex_grey_png, BinaryData::panel_tex_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& screwImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::screw_png, BinaryData::screw_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::screw_grey_png, BinaryData::screw_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& faderPlateImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::fader_plate_png, BinaryData::fader_plate_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::fader_plate_grey_png, BinaryData::fader_plate_grey_pngSize);
        return grey ? greyImg : live;
    }
    const juce::Image& faderThumbImg (bool grey)
    {
        static juce::Image live = assetImage (BinaryData::fader_thumb_png, BinaryData::fader_thumb_pngSize);
        static juce::Image greyImg = assetImage (BinaryData::fader_thumb_grey_png, BinaryData::fader_thumb_grey_pngSize);
        return grey ? greyImg : live;
    }

    const juce::Colour gold      { 0xffc9a227 };
    const juce::Colour goldLight { 0xffe8c96a };
    const juce::Colour goldDark  { 0xff7a5c14 };
    const juce::Colour panel     { 0xff17181c };
    const juce::Colour panelEdge { 0xff3a3d45 };
    const juce::Colour ink       { 0xfff2ead2 };
    const juce::Colour greyMid   { 0xff83848a };
    const juce::Colour silver    { 0xffc8ccd4 };

    //==========================================================================
    /** House black-and-gold look (same family as NuReel/NuVerb): 3D gold
        rotary knobs with a clean pointer line drawn in code, gradient
        pills. Disabled (= bypassed) draws everything in dark grey. */
    struct NuLevelLookAndFeel : public juce::LookAndFeel_V4
    {
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
        {
            return juce::Font (juce::jmin (13.0f, buttonHeight * 0.52f), juce::Font::bold);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                   const juce::Colour&, bool highlighted, bool down) override
        {
            auto bounds = b.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
            const bool on = b.getToggleState();
            const bool enabled = b.isEnabled();
            const bool isBypass = b.getComponentID() == "bypass";
            juce::Colour top, bottom, border;

            if (isBypass)
            {
                // House rule: BYPASS pill stays lit gold in BOTH states;
                // in bypass it is the only lit thing on the face.
                top = goldLight; bottom = gold; border = goldLight;
            }
            else if (! enabled)
            {
                top = juce::Colour (0xff35353b); bottom = juce::Colour (0xff222227);
                border = juce::Colour (0xff55565c);
            }
            else if (on)
            {
                top = goldLight; bottom = gold; border = goldLight;
            }
            else
            {
                top = juce::Colour (0xff26272c); bottom = juce::Colour (0xff141518);
                border = panelEdge;
            }
            if (down && enabled) { top = top.darker (0.15f); bottom = bottom.darker (0.15f); }
            if (highlighted && enabled) { top = top.brighter (0.1f); bottom = bottom.brighter (0.06f); }

            if ((isBypass || on) && enabled)
            {
                g.setColour (gold.withAlpha (0.35f));
                g.fillRoundedRectangle (bounds.expanded (3.0f), 9.0f);
            }
            g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                     bottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.fillRoundedRectangle (bounds, 7.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawLine (bounds.getX() + 7.0f, bounds.getY() + 1.0f,
                        bounds.getRight() - 7.0f, bounds.getY() + 1.0f, 1.0f);
            g.setColour (border);
            g.drawRoundedRectangle (bounds, 7.0f, 1.2f);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider& slider) override
        {
            const bool enabled = slider.isEnabled();
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
            const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 8.0f;
            if (diameter <= 8.0f) return;
            auto knob = juce::Rectangle<float> (bounds.getCentreX() - diameter * 0.5f,
                                                bounds.getCentreY() - diameter * 0.5f,
                                                diameter, diameter);
            const float cx = knob.getCentreX(), cy = knob.getCentreY();
            const float r = diameter * 0.5f;
            const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

            // Tick marks around the knob, clean in code.
            g.setColour (enabled ? gold.withAlpha (0.75f) : greyMid.withAlpha (0.5f));
            for (int t = 0; t <= 10; ++t)
            {
                const float a = rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * (float) t / 10.0f;
                const float r1 = r + 4.0f, r2 = r + (t % 5 == 0 ? 9.0f : 7.0f);
                g.drawLine (cx + std::sin (a) * r1, cy - std::cos (a) * r1,
                            cx + std::sin (a) * r2, cy - std::cos (a) * r2, 1.2f);
            }

            // Cast shadow, then the knob art EXTRACTED FROM THE APPROVED
            // FACE (circular crop of the real machined knob: radial
            // brushing, knurled rim, dome highlight/shadow modelling).
            // The crop rotates with the value — its brushing is radially
            // symmetric — and the pointer line is drawn clean in code.
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillEllipse (knob.translated (0.0f, 3.5f).expanded (1.0f));
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillEllipse (knob.translated (0.0f, 7.0f).expanded (3.0f));
            g.setOpacity (1.0f);
            {
                const auto& img = width <= 48 ? knobSmallImg (! enabled) : knobImg (! enabled);
                const float iw = (float) img.getWidth(), ih = (float) img.getHeight();
                auto t = juce::AffineTransform::translation (-iw * 0.5f, -ih * 0.5f)
                             .followedBy (juce::AffineTransform::rotation (angle))
                             .followedBy (juce::AffineTransform::scale (knob.getWidth() / iw,
                                                                        knob.getHeight() / ih))
                             .followedBy (juce::AffineTransform::translation (cx, cy));
                g.drawImageTransformed (img, t);
            }

            // Pointer line — drawn clean in code per the spec's build note.
            const float px = cx + std::sin (angle) * r * 0.78f;
            const float py = cy - std::cos (angle) * r * 0.78f;
            g.setColour (juce::Colour (0xff1c1402));
            g.drawLine (cx + std::sin (angle) * r * 0.24f, cy - std::cos (angle) * r * 0.24f,
                        px, py, diameter > 40.0f ? 3.2f : 2.2f);
        }
    };

    NuLevelLookAndFeel& nulevelLnf()
    {
        static NuLevelLookAndFeel lnf;
        return lnf;
    }

    void styleKnob (juce::Slider& s, bool mini = false)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setLookAndFeel (&nulevelLnf());
        juce::ignoreUnused (mini);
    }
    void styleLabel (juce::Label& l, float size = 10.5f)
    {
        l.setColour (juce::Label::textColourId, gold);
        l.setFont (juce::Font (size, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void styleChip (juce::Label& l)
    {
        l.setColour (juce::Label::textColourId, ink);
        l.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0b0b0d));
        l.setColour (juce::Label::outlineColourId, gold.withAlpha (0.8f));
        l.setFont (juce::Font (12.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
}

//==============================================================================
NuLevelEditor::NuLevelEditor (NuLevelProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setSize (1024, 640);

    bypassButton.setComponentID ("bypass");
    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonColourId, gold);
    bypassButton.setColour (juce::TextButton::buttonOnColourId, gold);
    bypassButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff241a04));
    bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff241a04));
    bypassButton.setLookAndFeel (&nulevelLnf());
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypassButton);

    rideOnButton.setComponentID ("rideOn");
    rideOnButton.setClickingTogglesState (true);
    rideOnButton.setColour (juce::TextButton::buttonColourId, panel);
    rideOnButton.setColour (juce::TextButton::buttonOnColourId, gold);
    rideOnButton.setColour (juce::TextButton::textColourOffId, ink);
    rideOnButton.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    rideOnButton.setLookAndFeel (&nulevelLnf());
    addAndMakeVisible (rideOnButton);
    rideOnAtt = std::make_unique<ButtonAttachment> (processor.parameters, "rideOn", rideOnButton);

    styleKnob (targetSlider); styleKnob (rangeSlider);
    styleKnob (minSlider, true); styleKnob (maxSlider, true);
    styleKnob (speedSlider); styleKnob (outputSlider);
    speedSlider.setRange (0.0, 2.0, 1.0); // attachment re-ranges from the choice param
    targetAtt = std::make_unique<SliderAttachment> (processor.parameters, "target", targetSlider);
    rangeAtt  = std::make_unique<SliderAttachment> (processor.parameters, "range", rangeSlider);
    minAtt    = std::make_unique<SliderAttachment> (processor.parameters, "rangeMin", minSlider);
    maxAtt    = std::make_unique<SliderAttachment> (processor.parameters, "rangeMax", maxSlider);
    speedAtt  = std::make_unique<SliderAttachment> (processor.parameters, "speed", speedSlider);
    outputAtt = std::make_unique<SliderAttachment> (processor.parameters, "output", outputSlider);
    for (auto* s : { &targetSlider, &rangeSlider, &minSlider, &maxSlider, &speedSlider, &outputSlider })
        addAndMakeVisible (*s);

    for (auto* c : { &targetChip, &rangeChip, &speedChip, &outputChip })
    {
        styleChip (*c);
        addAndMakeVisible (*c);
    }
    for (auto* l : { &targetLabel, &rangeLabel, &speedLabel, &outputLabel })
    {
        styleLabel (*l);
        addAndMakeVisible (*l);
    }
    styleLabel (minLabel, 9.5f); styleLabel (maxLabel, 9.5f);
    addAndMakeVisible (minLabel); addAndMakeVisible (maxLabel);

    styleChip (rideReadout);
    rideReadout.setFont (juce::Font (12.5f, juce::Font::bold));
    addAndMakeVisible (rideReadout);

    outPeakLabel.setColour (juce::Label::textColourId, ink);
    outPeakLabel.setFont (juce::Font (10.5f, juce::Font::bold));
    outPeakLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (outPeakLabel);

    startTimerHz (30);
    timerCallback();
}

void NuLevelEditor::timerCallback()
{
    ++timerCallCount;
    lastRideDb = processor.getCurrentRideDb();

    const bool bypass = processor.isBypassed();
    if (bypass != lastBypassSeen)
    {
        lastBypassSeen = bypass;
        for (auto* s : { &targetSlider, &rangeSlider, &minSlider, &maxSlider, &speedSlider, &outputSlider })
            s->setEnabled (! bypass);
        rideOnButton.setEnabled (! bypass);
        // Bypassed face: chips and labels go grey too — only BYPASS stays lit.
        const auto chipText = bypass ? greyMid : ink;
        const auto chipEdge = bypass ? panelEdge : gold.withAlpha (0.8f);
        for (auto* c : { &targetChip, &rangeChip, &speedChip, &outputChip, &rideReadout })
        {
            c->setColour (juce::Label::textColourId, chipText);
            c->setColour (juce::Label::outlineColourId, chipEdge);
        }
        const auto labText = bypass ? greyMid : gold;
        for (auto* l : { &targetLabel, &rangeLabel, &minLabel, &maxLabel, &speedLabel, &outputLabel })
            l->setColour (juce::Label::textColourId, labText);
        outPeakLabel.setColour (juce::Label::textColourId, chipText);
    }

    // Chips carry the values (spec: values live on the chips above knobs).
    targetChip.setText (juce::String (*processor.targetParam, 1) + " dB", juce::dontSendNotification);
    rangeChip.setText ("+/- " + juce::String (*processor.rangeParam, 0) + " dB", juce::dontSendNotification);
    const int sp = (int) *processor.speedParam;
    speedChip.setText (sp == 0 ? "Slow" : (sp == 2 ? "Fast" : "Medium"), juce::dontSendNotification);
    outputChip.setText (juce::String (*processor.outputParam, 1) + " dB", juce::dontSendNotification);

    // Fader + RIDE readout track the LIVE EDGE gain exactly.
    rideReadout.setText ("RIDE " + juce::String (lastRideDb >= 0 ? "+" : "")
                             + juce::String (lastRideDb, 1) + " dB",
                         juce::dontSendNotification);
    outPeakLabel.setText ("peak " + juce::String (processor.getOutPeakHoldDb(), 1) + " dB",
                          juce::dontSendNotification);

    for (int ch = 0; ch < 2; ++ch)
    {
        meterDecayIn[ch] = juce::jmax (processor.getInPeak (ch), meterDecayIn[ch] * 0.88f);
        meterDecayOut[ch] = juce::jmax (processor.getOutPeak (ch), meterDecayOut[ch] * 0.88f);
    }
    repaint();
}

//==============================================================================
void NuLevelEditor::resized()
{
    bypassButton.setBounds (874, 14, 128, 34);
    // Nia fix: RIDE ON pill lives INSIDE the trace window, top-left,
    // over the black trace area (trace window is x40..862, y142..404).
    rideOnButton.setBounds (56, 158, 118, 32);
    rideReadout.setBounds (886, 110, 112, 28);

    // Bottom row (approved order): IN | TARGET | RANGE(+MIN/MAX) | SPEED | OUTPUT | OUT
    targetChip.setBounds (218, 436, 96, 22);
    targetLabel.setBounds (208, 460, 116, 14);
    targetSlider.setBounds (228, 476, 76, 76);

    rangeChip.setBounds (404, 436, 96, 22);
    rangeLabel.setBounds (394, 460, 116, 14);
    rangeSlider.setBounds (414, 476, 76, 76);
    minSlider.setBounds (404, 548, 40, 40);
    maxSlider.setBounds (460, 548, 40, 40);
    minLabel.setBounds (399, 588, 50, 12);
    maxLabel.setBounds (455, 588, 50, 12);

    speedChip.setBounds (590, 436, 96, 22);
    speedLabel.setBounds (580, 460, 116, 14);
    speedSlider.setBounds (600, 476, 76, 76);

    outputChip.setBounds (742, 436, 96, 22);
    outputLabel.setBounds (732, 460, 116, 14);
    outputSlider.setBounds (752, 476, 76, 76);

    // Nia fix: OUT peak readout lives INSIDE the OUT meter's header
    // (meter box is x872..1000, y458..586; "OUT" title at its top,
    // peak line directly under it, bars start below — see drawMeter).
    outPeakLabel.setBounds (880, 480, 112, 14);
}

//==============================================================================
void NuLevelEditor::drawScrew (juce::Graphics& g, float cx, float cy, bool lit)
{
    // Screw art EXTRACTED FROM THE APPROVED FACE: the small, domed,
    // inset Phillips screw that sits quietly in the frame corner
    // (52 px at the still's 1920 width -> 26 px here), over a soft shadow.
    const float d = 26.0f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (cx - d * 0.5f, cy - d * 0.5f + 1.8f, d, d);
    const auto& img = screwImg (! lit);
    g.setOpacity (1.0f);
    g.drawImage (img, cx - d * 0.5f, cy - d * 0.5f, d, d,
                 0, 0, img.getWidth(), img.getHeight());
}

void NuLevelEditor::drawMeter (juce::Graphics& g, juce::Rectangle<float> area,
                               bool isIn, float pkL, float pkR)
{
    const bool bypass = processor.isBypassed();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (area.translated (0.0f, 2.5f).expanded (0.5f), 6.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff131418), area.getX(), area.getY(),
                                             juce::Colour (0xff08080a), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (area, 5.0f, 1.1f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (area.getX() + 5.0f, area.getY() + 0.75f, area.getRight() - 5.0f, area.getY() + 0.75f, 1.0f);

    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (isIn ? "IN" : "OUT", area.getX(), area.getY() + 4.0f, area.getWidth(), 14.0f,
                juce::Justification::centred);

    const float pks[2] = { pkL, pkR };
    auto inner = area.reduced (10.0f, 0.0f);
    // OUT meter header carries the peak readout inside the box, so its
    // bars start lower; IN keeps the compact header.
    inner.removeFromTop (isIn ? 24.0f : 42.0f);
    inner.removeFromBottom (18.0f);
    const float barW = 20.0f, gap = 12.0f;
    const float totalW = barW * 2.0f + gap;
    const float x0 = area.getCentreX() - totalW * 0.5f;

    // Clean scale numbers (OUT meter build note: draw them clean in code).
    if (! isIn)
    {
        g.setColour (greyMid);
        g.setFont (juce::Font (8.0f));
        for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
        {
            const float frac = (db + 54.0f) / 54.0f;
            const float y = inner.getBottom() - frac * inner.getHeight();
            g.drawText (juce::String ((int) db), area.getRight() - 16.0f, y - 4.0f, 14.0f, 8.0f,
                        juce::Justification::centredRight);
        }
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (x0 + ch * (barW + gap), inner.getY(), barW, inner.getHeight());
        g.setColour (juce::Colour (0xff16171a));
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = juce::Decibels::gainToDecibels (juce::jmax (pks[ch], 1.0e-5f), -54.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
        if (! bypass && frac > 0.01f)
        {
            // Segmented LED stack: green low, yellow mid, red top.
            const int segs = 18;
            const int lit = (int) std::round (frac * (float) segs);
            const float segH = bar.getHeight() / (float) segs;
            for (int sgm = 0; sgm < lit; ++sgm)
            {
                const float f = (float) sgm / (float) segs;
                g.setColour (f > 0.88f ? juce::Colour (0xffe23b2e)
                             : (f > 0.68f ? juce::Colour (0xfff2c230)
                                          : juce::Colour (0xff4fc94f)));
                auto seg = juce::Rectangle<float> (bar.getX() + 2.0f,
                                                   bar.getBottom() - (sgm + 1) * segH + 1.0f,
                                                   bar.getWidth() - 4.0f, segH - 2.0f);
                g.fillRoundedRectangle (seg, 1.5f);
            }
        }
        g.setColour (bypass ? greyMid : gold);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.drawText (ch == 0 ? "L" : "R", bar.getX(), area.getBottom() - 16.0f, bar.getWidth(), 12.0f,
                    juce::Justification::centred);
    }
}

void NuLevelEditor::drawFader (juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool bypass = processor.isBypassed();
    // Rendered brushed-gold track plate (cylindrical sheen, deep centre
    // slot baked in) with a soft drop shadow onto the panel.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (area.translated (2.0f, 3.0f), 6.0f);
    const auto& plate = faderPlateImg (bypass);
    g.setOpacity (1.0f);
    g.drawImage (plate, area.getX(), area.getY(), area.getWidth(), area.getHeight(),
                 0, 0, plate.getWidth(), plate.getHeight());

    // Thumb follows the live ride gain, mapped over +/-12 dB. The thumb
    // art is EXTRACTED FROM THE APPROVED FACE — the real two-piece
    // knurled thumb (105x105 native crop); its centre line is the marker.
    const float frac = juce::jlimit (0.0f, 1.0f, (lastRideDb + 12.0f) / 24.0f);
    const float ty = area.getBottom() - 26.0f - frac * (area.getHeight() - 52.0f);
    auto thumb = juce::Rectangle<float> (area.getX() - 4.0f, ty - 26.0f,
                                         area.getWidth() + 8.0f, 52.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (thumb.translated (0.0f, 3.0f), 4.0f);
    const auto& th = faderThumbImg (bypass);
    g.setOpacity (1.0f);
    g.drawImage (th, thumb.getX(), thumb.getY(), thumb.getWidth(), thumb.getHeight(),
                 0, 0, th.getWidth(), th.getHeight());
}

void NuLevelEditor::drawTraceWindow (juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool bypass = processor.isBypassed();
    const bool rideOn = processor.isRideOn() && ! bypass;

    // Deep glass-black window with a vertical light falloff.
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0a0b0d), area.getX(), area.getY(),
                                             juce::Colour (0xff050506), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle (area, 6.0f);

    // Grid.
    g.setColour (juce::Colours::white.withAlpha (0.055f));
    for (int gx = 1; gx < 16; ++gx)
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) gx / 16.0f),
                            area.getY(), area.getBottom());
    for (int gy = 1; gy < 8; ++gy)
        g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) gy / 8.0f),
                              area.getX(), area.getRight());

    std::array<float, NuLevelProcessor::kTraceLen> wave, gain;
    processor.snapshotTrace (wave, gain);

    const float midY = area.getCentreY();
    // Approved hero style (display scaling only — the values are the
    // engine's real per-hop input peaks, unaltered): HAIR-THIN, SEPARATED
    // translucent silver peak lines in syllabic bursts with black gaps,
    // contained in the MIDDLE BAND of the window with clear black space
    // above and below. Half-height 30% of the window, so even a full-scale
    // peak never leaves the middle band.
    const float waveAmp = area.getHeight() * 0.30f;
    const float gainScale = area.getHeight() * 0.30f / 12.0f; // px per dB

    const int n = NuLevelProcessor::kTraceLen;
    g.setColour (silver.withAlpha (bypass ? 0.30f : 0.62f));
    for (int i = 0; i < n; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
        const float h = juce::jmax (0.75f, wave[(size_t) i] * waveAmp);
        // 1 px hair line; hop spacing is ~1.6 px, so lines stay separated
        // with black gaps between them — never a merged filled silhouette.
        g.drawVerticalLine ((int) std::lround (x), midY - h, midY + h);
    }

    // Dashed gold TARGET line (its height follows the TARGET LEVEL knob:
    // drawn at the vertical position of the target relative to 0 dBFS at
    // the window top third — visually it sits at the ride curve's zero).
    const float targetY = midY; // the ride curve crosses zero-gain here
    if (! bypass)
    {
        g.setColour (gold.withAlpha (0.9f));
        const float dash = 9.0f, gapd = 6.0f;
        for (float x = area.getX() + 4.0f; x < area.getRight() - 60.0f; x += dash + gapd)
            g.drawLine (x, targetY, juce::jmin (x + dash, area.getRight() - 60.0f), targetY, 1.6f);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.setColour (gold);
        g.drawText ("TARGET", area.getRight() - 62.0f, targetY + 4.0f, 56.0f, 12.0f,
                    juce::Justification::centredRight);
    }

    // Thick glowing gold ride curve — the live gain history; its right
    // edge is exactly getCurrentRideDb(), the value the fader shows.
    if (processor.getTraceCount() > 2)
    {
        juce::Path curve;
        for (int i = 0; i < n; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
            const float y = targetY - gain[(size_t) i] * gainScale;
            if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
        if (rideOn)
        {
            // THICK and GLOWING as approved: wide soft halo, gold body,
            // bright core, hot centre line.
            g.setColour (gold.withAlpha (0.16f));
            g.strokePath (curve, juce::PathStrokeType (13.0f, juce::PathStrokeType::curved));
            g.setColour (gold.withAlpha (0.38f));
            g.strokePath (curve, juce::PathStrokeType (7.5f, juce::PathStrokeType::curved));
            g.setColour (goldLight);
            g.strokePath (curve, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved));
            g.setColour (juce::Colour (0xfffff3cf).withAlpha (0.85f));
            g.strokePath (curve, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
        }
        else
        {
            g.setColour (silver.withAlpha (0.55f));
            g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
        }
    }
    juce::ignoreUnused (targetY);

    // Glass finish over the window (drawn last, clipped to the window):
    // inset shadow at the top edge + a diagonal glass sheen like the
    // approved face.
    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (area, 6.0f);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f),
                                             area.getX(), area.getY(),
                                             juce::Colours::black.withAlpha (0.0f),
                                             area.getX(), area.getY() + 26.0f, false));
    g.fillRect (area.getX(), area.getY(), area.getWidth(), 26.0f);
    if (! bypass)
    {
        juce::Path sheen;
        sheen.startNewSubPath (area.getX() + area.getWidth() * 0.52f, area.getY());
        sheen.lineTo (area.getX() + area.getWidth() * 0.97f, area.getY());
        sheen.lineTo (area.getX() + area.getWidth() * 0.60f, area.getBottom());
        sheen.lineTo (area.getX() + area.getWidth() * 0.28f, area.getBottom());
        sheen.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f),
                                                 area.getX() + area.getWidth() * 0.55f, area.getY(),
                                                 juce::Colours::white.withAlpha (0.02f),
                                                 area.getX() + area.getWidth() * 0.85f, area.getBottom(), false));
        g.fillPath (sheen);
    }
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawLine (area.getX() + 6.0f, area.getY() + 0.75f,
                area.getRight() - 6.0f, area.getY() + 0.75f, 1.0f);
}

void NuLevelEditor::paint (juce::Graphics& g)
{
    const bool bypass = processor.isBypassed();
    auto bounds = getLocalBounds().toFloat();

    // Brushed black metal face — rendered artwork (horizontal grain,
    // streaks, sheen, vignette baked in; grey variant when bypassed).
    {
        const auto& bg = faceBg (bypass);
        g.setOpacity (1.0f);
        g.drawImage (bg, 0.0f, 0.0f, bounds.getWidth(), bounds.getHeight(),
                     0, 0, bg.getWidth(), bg.getHeight());
    }

    // Outer machined frame: gold rim + dark inner groove + top highlight.
    auto frame = bounds.reduced (10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (frame.translated (0.0f, 1.5f), 12.0f, 2.0f);
    g.setColour (bypass ? greyMid.withAlpha (0.6f) : gold.withAlpha (0.85f));
    g.drawRoundedRectangle (frame, 12.0f, 1.4f);
    g.setColour (juce::Colours::white.withAlpha (bypass ? 0.05f : 0.13f));
    g.drawLine (frame.getX() + 12.0f, frame.getY() + 0.75f,
                frame.getRight() - 12.0f, frame.getY() + 0.75f, 1.0f);

    // Header (soft engraved shadow under the title).
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.setFont (juce::Font (juce::FontOptions ("DejaVu Serif", 38.0f, juce::Font::plain)));
    g.drawText ("NuLevel", 0, 6, getWidth(), 42, juce::Justification::centred);
    g.setColour (bypass ? juce::Colour (0xff9a9ba1) : gold);
    g.drawText ("NuLevel", 0, 4, getWidth(), 42, juce::Justification::centred);
    g.setFont (juce::Font (13.0f));
    g.setColour (bypass ? greyMid : gold.withAlpha (0.9f));
    g.drawText ("by Nu Legacy", 0, 46, getWidth(), 16, juce::Justification::centred);

    // GAIN TRACE panel: THICK bevelled black inset as approved — the
    // panel fill is the approved panel's own black bevel surface
    // (panel_tex, extracted from the still), framed by a deep shadowed
    // bevel band, not thin flat lines.
    auto tracePanel = juce::Rectangle<float> (26.0f, 80.0f, (float) getWidth() - 52.0f, 340.0f);
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillRoundedRectangle (tracePanel.translated (0.0f, 4.0f).expanded (2.0f), 12.0f);
    {
        const auto& ptex = panelTexImg (bypass);
        g.setOpacity (1.0f);
        g.drawImage (ptex, tracePanel.getX(), tracePanel.getY(),
                     tracePanel.getWidth(), tracePanel.getHeight(),
                     0, 0, ptex.getWidth(), ptex.getHeight());
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xcc191a1e), 0.0f, tracePanel.getY(),
                                             juce::Colour (0xe608080a), 0.0f, tracePanel.getBottom(), false));
    g.fillRoundedRectangle (tracePanel, 10.0f);
    // Bevel band: stacked strokes building a thick, shadowed inset edge.
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (tracePanel.reduced (3.0f), 9.0f, 6.0f);
    g.setColour (juce::Colour (0xff232529).withAlpha (0.9f));
    g.drawRoundedRectangle (tracePanel.reduced (6.5f), 8.0f, 2.5f);
    g.setColour (bypass ? panelEdge : gold.withAlpha (0.55f));
    g.drawRoundedRectangle (tracePanel, 10.0f, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (bypass ? 0.05f : 0.20f));
    g.drawLine (tracePanel.getX() + 12.0f, tracePanel.getY() + 4.0f,
                tracePanel.getRight() - 12.0f, tracePanel.getY() + 4.0f, 1.4f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawLine (tracePanel.getX() + 12.0f, tracePanel.getBottom() - 4.0f,
                tracePanel.getRight() - 12.0f, tracePanel.getBottom() - 4.0f, 2.0f);
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("GAIN TRACE", tracePanel.getX() + 30.0f, tracePanel.getY() + 8.0f, 140.0f, 16.0f,
                juce::Justification::centredLeft);

    auto traceArea = juce::Rectangle<float> (tracePanel.getX() + 14.0f, tracePanel.getY() + 62.0f,
                                             tracePanel.getWidth() - 150.0f, tracePanel.getHeight() - 78.0f);
    // Window bevel: thick black inset frame with a shadowed inner edge,
    // matching the approved window set into the panel.
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (traceArea.expanded (4.0f), 8.0f, 7.0f);
    g.setColour (juce::Colour (0xff2a2c31).withAlpha (0.9f));
    g.drawRoundedRectangle (traceArea.expanded (1.5f), 7.0f, 2.0f);
    drawTraceWindow (g, traceArea);

    // Fader column at the window's right edge.
    drawFader (g, juce::Rectangle<float> (916.0f, 146.0f, 52.0f, 252.0f));

    // Bottom meters.
    drawMeter (g, juce::Rectangle<float> (56.0f, 436.0f, 108.0f, 150.0f), true,
               meterDecayIn[0], meterDecayIn[1]);
    drawMeter (g, juce::Rectangle<float> (872.0f, 458.0f, 128.0f, 128.0f), false,
               meterDecayOut[0], meterDecayOut[1]);

    // Footer (house style).
    const juce::String bullet = " " + juce::String::charToString ((juce::juce_wchar) 0x2022) + " ";
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const int sr = (int) processor.getSampleRate();
    g.drawText ("SAMPLE RATE " + juce::String (sr / 1000) + "kHz" + bullet + "STEREO",
                38, getHeight() - 26, 340, 14, juce::Justification::centredLeft);
    g.drawText ("NuLevel v1.0" + bullet + "by Nu Legacy",
                getWidth() - 378, getHeight() - 26, 340, 14, juce::Justification::centredRight);

    // Corner screws, drawn last so nothing covers them. Positions are
    // the approved still's screw centres scaled to the editor
    // (62,178) / (1858,178) / (62,1192) / (1858,1192) at 1920x1280 —
    // sitting quietly INSIDE the frame corners, never straddling them.
    drawScrew (g, 33.0f, 89.0f, ! bypass);
    drawScrew (g, (float) getWidth() - 33.0f, 89.0f, ! bypass);
    drawScrew (g, 33.0f, (float) getHeight() - 44.0f, ! bypass);
    drawScrew (g, (float) getWidth() - 33.0f, (float) getHeight() - 44.0f, ! bypass);
}
