#include "PluginEditor.h"
#include <cmath>

namespace
{
const juce::Colour kBgDark      { 0xFF12161B };
const juce::Colour kPanelBg     { 0xFF171B22 };
const juce::Colour kPanelBorder { 0xFF28303B };
const juce::Colour kTealAccent  { 0xFF00D6C6 };
const juce::Colour kTealBoxBg   { 0xFF0C2227 };
const juce::Colour kMagentaArc  { 0xFFD946EF };
const juce::Colour kGoldAccent  { 0xFFF59E0B };
const juce::Colour kTextBright  { 0xFFE6EDF3 };
const juce::Colour kTextDim     { 0xFF8B949E };

juce::Font makeFont (float height, bool bold = false)
{
   #if JUCE_MAJOR_VERSION >= 8
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (height, bold ? juce::Font::bold : juce::Font::plain);
   #endif
}

void configureReadoutLabel (juce::Label& lbl)
{
    lbl.setFont (makeFont (11.0f, true));
    lbl.setColour (juce::Label::backgroundColourId, kTealBoxBg);
    lbl.setColour (juce::Label::textColourId, kTealAccent);
    lbl.setColour (juce::Label::outlineColourId, juce::Colour (0xFF18454C));
    lbl.setJustificationType (juce::Justification::centred);
}
} // namespace

//==============================================================================
DearStyleLookAndFeel::DearStyleLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, kTealBoxBg);
    setColour (juce::ComboBox::textColourId, kTealAccent);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xFF1D4D54));
    setColour (juce::ComboBox::arrowColourId, kTealAccent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xFF141B22));
    setColour (juce::PopupMenu::textColourId, kTealAccent);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xFF16434B));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void DearStyleLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float rotaryStartAngle,
                                             float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                static_cast<float> (width), static_cast<float> (height)).reduced (3.5f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const bool isMagenta = slider.getProperties().getWithDefault ("magentaArc", false);
    const bool isBipolar = slider.getProperties().getWithDefault ("bipolarArc", false);
    const auto activeCol = isMagenta ? kMagentaArc : (isBipolar ? kGoldAccent : kTealAccent);

    g.setColour (juce::Colour (0xFF101419));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    const float arcRadius = radius - 2.5f;
    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xFF2B323C));
    g.strokePath (trackArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (isBipolar)
    {
        const float midAngle = rotaryStartAngle + 0.5f * (rotaryEndAngle - rotaryStartAngle);
        if (std::abs (angle - midAngle) > 0.01f)
        {
            juce::Path valArc;
            valArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                  std::min (midAngle, angle), std::max (midAngle, angle), true);
            g.setColour (activeCol);
            g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    else if (sliderPos > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (activeCol);
        g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float capR = radius * 0.68f;
    g.setColour (juce::Colour (0xFF1D232B));
    g.fillEllipse (centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colour (0xFF343D49));
    g.drawEllipse (centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

    juce::Path ptr;
    ptr.startNewSubPath (centre.x, centre.y - capR * 0.3f);
    ptr.lineTo (centre.x, centre.y - capR * 0.88f);
    g.setColour (activeCol.brighter (0.3f));
    g.strokePath (ptr, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (angle, centre.x, centre.y));
}

void DearStyleLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float /*minPos*/, float /*maxPos*/,
                                             juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool isVertical = (style == juce::Slider::LinearVertical || style == juce::Slider::LinearBarVertical);
    const auto accent = slider.isEnabled() ? kTealAccent : kTextDim;

    if (isVertical)
    {
        const float cx = x + width * 0.5f;
        const float top = y + 6.0f;
        const float bot = y + height - 6.0f;
        const float clampedPos = juce::jlimit (top, bot, sliderPos);

        g.setColour (juce::Colour (0xFF0B0E12));
        g.fillRoundedRectangle (cx - 2.5f, top, 5.0f, bot - top, 2.5f);

        g.setColour (accent);
        g.fillRoundedRectangle (cx - 2.5f, clampedPos, 5.0f, bot - clampedPos, 2.5f);

        g.setColour (juce::Colours::white);
        g.fillEllipse (cx - 6.0f, clampedPos - 6.0f, 12.0f, 12.0f);
        g.setColour (accent);
        g.drawEllipse (cx - 6.0f, clampedPos - 6.0f, 12.0f, 12.0f, 1.5f);
    }
    else
    {
        const float cy = y + height * 0.5f;
        const float left = x + 6.0f;
        const float right = x + width - 6.0f;
        const float clampedPos = juce::jlimit (left, right, sliderPos);

        g.setColour (juce::Colour (0xFF0B0E12));
        g.fillRoundedRectangle (left, cy - 2.5f, right - left, 5.0f, 2.5f);

        g.setColour (accent);
        g.fillRoundedRectangle (left, cy - 2.5f, clampedPos - left, 5.0f, 2.5f);

        g.setColour (juce::Colours::white);
        g.fillEllipse (clampedPos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour (accent);
        g.drawEllipse (clampedPos - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.5f);
    }
}

void DearStyleLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                             bool /*highlighted*/, bool /*down*/)
{
    const auto b = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();
    const bool isBypass = button.getProperties().getWithDefault ("isBypass", false);

    const float pillW = 36.0f;
    const float pillH = 18.0f;
    const auto pillRect = juce::Rectangle<float> (b.getRight() - pillW - 2.0f, b.getCentreY() - pillH * 0.5f, pillW, pillH);

    g.setColour (on ? (isBypass ? kMagentaArc.withAlpha (0.35f) : kTealAccent.withAlpha (0.25f))
                    : juce::Colour (0xFF0D1015));
    g.fillRoundedRectangle (pillRect, pillH * 0.5f);
    g.setColour (on ? (isBypass ? kMagentaArc : kTealAccent) : kPanelBorder);
    g.drawRoundedRectangle (pillRect, pillH * 0.5f, 1.2f);

    const float thumbR = 6.5f;
    const float thumbX = on ? (pillRect.getRight() - thumbR - 3.5f) : (pillRect.getX() + thumbR + 3.5f);
    g.setColour (on ? juce::Colours::white : kTextDim);
    g.fillEllipse (thumbX - thumbR, pillRect.getCentreY() - thumbR, thumbR * 2.0f, thumbR * 2.0f);

    g.setFont (makeFont (11.5f, true));
    g.setColour (on ? kTextBright : kTextDim);
    g.drawText (button.getButtonText(),
                b.withRight (pillRect.getX() - 6.0f).toNearestInt(),
                juce::Justification::centredLeft, true);
}

void DearStyleLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                         int buttonX, int buttonY, int buttonW, int buttonH,
                                         juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

    const float cx = static_cast<float> (buttonX) + static_cast<float> (buttonW) * 0.5f;
    const float cy = static_cast<float> (buttonY) + static_cast<float> (buttonH) * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (kTealAccent);
    g.fillPath (arrow);
}

//==============================================================================
SpatialRadarPad::SpatialRadarPad (juce::AudioProcessorValueTreeState& state)
    : apvts (state)
{
    azimuthDeg.store (apvts.getRawParameterValue ("azimuth")->load());
    distanceM.store  (apvts.getRawParameterValue ("distance")->load());
    widthDeg.store   (apvts.getRawParameterValue ("stereoWidth")->load());
    formatIndex.store (static_cast<int> (std::round (apvts.getRawParameterValue ("outputFormat")->load())));

    apvts.addParameterListener ("azimuth", this);
    apvts.addParameterListener ("distance", this);
    apvts.addParameterListener ("stereoWidth", this);
    apvts.addParameterListener ("outputFormat", this);
}

SpatialRadarPad::~SpatialRadarPad()
{
    apvts.removeParameterListener ("azimuth", this);
    apvts.removeParameterListener ("distance", this);
    apvts.removeParameterListener ("stereoWidth", this);
    apvts.removeParameterListener ("outputFormat", this);
}

void SpatialRadarPad::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == "azimuth")           azimuthDeg.store (newValue);
    else if (parameterID == "distance")     distanceM.store (newValue);
    else if (parameterID == "stereoWidth")  widthDeg.store (newValue);
    else if (parameterID == "outputFormat") formatIndex.store (static_cast<int> (std::round (newValue)));

    juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<SpatialRadarPad> (this)]
    {
        if (safeThis != nullptr)
            safeThis->repaint();
    });
}

void SpatialRadarPad::updateFromMouse (const juce::MouseEvent& e)
{
    const auto b = getLocalBounds().toFloat().reduced (10.0f);
    const auto centre = b.getCentre();
    const float maxR = juce::jmin (b.getWidth(), b.getHeight()) * 0.46f;

    const float dx = e.position.x - centre.x;
    const float dy = e.position.y - centre.y;

    const float azRad = std::atan2 (dx, -dy);
    const float azDeg = azRad * 180.0f / juce::MathConstants<float>::pi;

    if (auto* azParam = apvts.getParameter ("azimuth"))
        azParam->setValueNotifyingHost (azParam->convertTo0to1 (azDeg));

    if (! e.mods.isShiftDown())
    {
        const float distNorm = juce::jlimit (0.0f, 1.0f, std::hypot (dx, dy) / maxR);
        const float newDistM = 0.5f + distNorm * 11.5f;
        if (auto* distParam = apvts.getParameter ("distance"))
            distParam->setValueNotifyingHost (distParam->convertTo0to1 (newDistM));
    }
}

void SpatialRadarPad::mouseDown (const juce::MouseEvent& e)
{
    isDragging = true;
    if (auto* p = apvts.getParameter ("azimuth")) p->beginChangeGesture();
    if (! e.mods.isShiftDown())
        if (auto* p = apvts.getParameter ("distance")) p->beginChangeGesture();

    updateFromMouse (e);
}

void SpatialRadarPad::mouseDrag (const juce::MouseEvent& e)
{
    if (isDragging)
        updateFromMouse (e);
}

void SpatialRadarPad::mouseUp (const juce::MouseEvent& e)
{
    if (! isDragging)
        return;

    isDragging = false;
    if (auto* p = apvts.getParameter ("azimuth")) p->endChangeGesture();
    if (! e.mods.isShiftDown())
        if (auto* p = apvts.getParameter ("distance")) p->endChangeGesture();
}

void SpatialRadarPad::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xFF0E1217));
    g.fillRoundedRectangle (full, 4.0f);

    const auto b = full.reduced (10.0f);
    const auto centre = b.getCentre();
    const float maxR = juce::jmin (b.getWidth(), b.getHeight()) * 0.46f;

    g.setColour (juce::Colour (0xFF1D242E));
    constexpr int gridSteps = 8;
    for (int i = 0; i <= gridSteps; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (gridSteps);
        const float gx = b.getX() + t * b.getWidth();
        const float gy = b.getY() + t * b.getHeight();
        g.drawVerticalLine (static_cast<int> (gx), b.getY(), b.getBottom());
        g.drawHorizontalLine (static_cast<int> (gy), b.getX(), b.getRight());
    }

    g.setColour (juce::Colour (0xFF283340));
    g.drawVerticalLine (static_cast<int> (centre.x), b.getY(), b.getBottom());
    g.drawHorizontalLine (static_cast<int> (centre.y), b.getX(), b.getRight());
    for (float frac : { 0.33f, 0.66f, 1.0f })
    {
        const float r = maxR * frac;
        g.drawEllipse (centre.x - r, centre.y - r, r * 2.0f, r * 2.0f, 1.0f);
    }

    g.setColour (kTealAccent.withAlpha (0.85f));
    const float headR = 13.0f;
    g.drawRoundedRectangle (centre.x - headR - 3.5f, centre.y - 4.0f, 4.0f, 8.0f, 2.0f, 1.3f);
    g.drawRoundedRectangle (centre.x + headR - 0.5f, centre.y - 4.0f, 4.0f, 8.0f, 2.0f, 1.3f);

    juce::Path nose;
    nose.addTriangle (centre.x - 4.0f, centre.y - headR + 1.0f,
                      centre.x + 4.0f, centre.y - headR + 1.0f,
                      centre.x,        centre.y - headR - 6.0f);
    g.strokePath (nose, juce::PathStrokeType (1.3f));

    g.setColour (juce::Colour (0xFF0E1217));
    g.fillEllipse (centre.x - headR, centre.y - headR, headR * 2.0f, headR * 2.0f);
    g.setColour (kTealAccent);
    g.drawEllipse (centre.x - headR, centre.y - headR, headR * 2.0f, headR * 2.0f, 1.5f);

    const float azDeg = azimuthDeg.load();
    const float dNorm = juce::jlimit (0.12f, 1.0f, (distanceM.load() - 0.5f) / 11.5f);
    const float orbitR = juce::jmax (26.0f, dNorm * maxR);
    const float halfW = widthDeg.load() * 0.5f;

    auto polarPoint = [&] (float deg, float r)
    {
        const float rad = deg * juce::MathConstants<float>::pi / 180.0f;
        return juce::Point<float> (centre.x + r * std::sin (rad),
                                    centre.y - r * std::cos (rad));
    };

    const auto pC = polarPoint (azDeg, orbitR);
    const auto pL = polarPoint (azDeg - halfW, orbitR);
    const auto pR = polarPoint (azDeg + halfW, orbitR);

    g.setColour (kTealAccent.withAlpha (0.28f));
    g.drawLine (centre.x, centre.y, pC.x, pC.y, 1.4f);

    if (halfW > 1.0f)
    {
        juce::Path wArc;
        const float startRad = (azDeg - halfW) * juce::MathConstants<float>::pi / 180.0f;
        const float endRad   = (azDeg + halfW) * juce::MathConstants<float>::pi / 180.0f;
        wArc.addCentredArc (centre.x, centre.y, orbitR, orbitR, 0.0f, startRad, endRad, true);
        g.setColour (kTealAccent.withAlpha (0.75f));
        g.strokePath (wArc, juce::PathStrokeType (1.8f));
    }

    g.setFont (makeFont (10.5f, true));
    g.setColour (kTealAccent);
    g.fillEllipse (pL.x - 4.0f, pL.y - 4.0f, 8.0f, 8.0f);
    g.fillEllipse (pR.x - 4.0f, pR.y - 4.0f, 8.0f, 8.0f);
    g.drawText ("L", juce::Rectangle<float> (pL.x - 14.0f, pL.y - 16.0f, 14.0f, 12.0f), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (pR.x + 2.0f,  pR.y - 16.0f, 14.0f, 12.0f), juce::Justification::centred);

    g.setColour (kMagentaArc.withAlpha (0.4f));
    g.fillEllipse (pC.x - 8.0f, pC.y - 8.0f, 16.0f, 16.0f);
    g.setColour (kTealAccent);
    g.fillEllipse (pC.x - 4.5f, pC.y - 4.5f, 9.0f, 9.0f);
    g.setColour (juce::Colours::white);
    g.drawEllipse (pC.x - 4.5f, pC.y - 4.5f, 9.0f, 9.0f, 1.2f);

    g.setColour (kTextDim);
    g.setFont (makeFont (10.5f));
    g.drawText ("12m  |  Drag to rotate Azimuth", b.removeFromBottom (16.0f), juce::Justification::centredRight);

    g.setColour (kPanelBorder);
    g.drawRoundedRectangle (full.reduced (0.5f), 4.0f, 1.0f);
}

//==============================================================================
Surround71GainAudioProcessorEditor::Surround71GainAudioProcessorEditor (Surround71GainAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      radarPad (p.getAPVTS())
{
    setLookAndFeel (&customLookAndFeel);
    auto& apvts = processor.getAPVTS();

    formatBox.addItemList ({ "Mono", "2.0 Stereo", "4.0", "5.1", "7.1", "7.1 SDDS" }, 1);
    addAndMakeVisible (formatBox);
    formatAttach = std::make_unique<ComboAttachment> (apvts, "outputFormat", formatBox);

    addAndMakeVisible (upliftToggle);
    upliftOnAttach = std::make_unique<ButtonAttachment> (apvts, "upliftOn", upliftToggle);

    bypassToggle.getProperties().set ("isBypass", true);
    addAndMakeVisible (bypassToggle);
    bypassAttach = std::make_unique<ButtonAttachment> (apvts, "bypass", bypassToggle);

    addAndMakeVisible (radarPad);

    auto setupLinear = [this] (juce::Slider& s, juce::Slider::SliderStyle style, juce::Label& lbl)
    {
        s.setSliderStyle (style);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (s);
        configureReadoutLabel (lbl);
        addAndMakeVisible (lbl);
    };

    auto setupRotary = [this] (juce::Slider& s, juce::Label& lbl, bool magenta = false, bool bipolar = false)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.getProperties().set ("magentaArc", magenta);
        s.getProperties().set ("bipolarArc", bipolar);
        addAndMakeVisible (s);
        configureReadoutLabel (lbl);
        addAndMakeVisible (lbl);
    };

    setupLinear (azimuthSlider,   juce::Slider::LinearHorizontal, azimuthValLabel);
    setupLinear (elevationSlider, juce::Slider::LinearVertical,   elevationValLabel);
    setupLinear (distanceSlider,  juce::Slider::LinearHorizontal, distanceValLabel);
    setupRotary (stereoWidthSlider, widthValLabel, false, false);
    setupRotary (upliftSlider,      upliftValLabel, false, false);
    setupRotary (masterGainSlider,  masterValLabel, true, false);

    azimuthAttach    = std::make_unique<SliderAttachment> (apvts, "azimuth", azimuthSlider);
    elevationAttach  = std::make_unique<SliderAttachment> (apvts, "elevation", elevationSlider);
    distanceAttach   = std::make_unique<SliderAttachment> (apvts, "distance", distanceSlider);
    widthAttach      = std::make_unique<SliderAttachment> (apvts, "stereoWidth", stereoWidthSlider);
    upliftAmtAttach  = std::make_unique<SliderAttachment> (apvts, "upliftAmount", upliftSlider);
    masterGainAttach = std::make_unique<SliderAttachment> (apvts, "masterGain", masterGainSlider);

    addAndMakeVisible (reverbToggle);
    reverbOnAttach = std::make_unique<ButtonAttachment> (apvts, "reverbOn", reverbToggle);

    reverbPresetBox.addItemList ({ "Open Air Studio", "Medium Recording Hall", "Concert Hall", "Scoring Stage", "Wide Ambient Space" }, 1);
    addAndMakeVisible (reverbPresetBox);
    reverbPresetAttach = std::make_unique<ComboAttachment> (apvts, "reverbPreset", reverbPresetBox);

    setupLinear (reverbSizeSlider, juce::Slider::LinearHorizontal, reverbSizeValLabel);
    setupRotary (reverbHpSlider,   reverbHpValLabel, false, false);
    setupRotary (reverbLpSlider,   reverbLpValLabel, false, false);
    setupRotary (reverbGainSlider, reverbGainValLabel, true, false);

    reverbSizeAttach = std::make_unique<SliderAttachment> (apvts, "reverbSize", reverbSizeSlider);
    reverbHpAttach   = std::make_unique<SliderAttachment> (apvts, "reverbHighPass", reverbHpSlider);
    reverbLpAttach   = std::make_unique<SliderAttachment> (apvts, "reverbLowPass", reverbLpSlider);
    reverbGainAttach = std::make_unique<SliderAttachment> (apvts, "reverbGain", reverbGainSlider);

    addAndMakeVisible (reflectionsToggle);
    reflectionsOnAttach = std::make_unique<ButtonAttachment> (apvts, "reflectionsOn", reflectionsToggle);
    setupRotary (reflectionsGainSlider, reflectionsValLabel, true, false);
    reflectionsGainAttach = std::make_unique<SliderAttachment> (apvts, "reflectionsGain", reflectionsGainSlider);

    addAndMakeVisible (eqToggle);
    eqOnAttach = std::make_unique<ButtonAttachment> (apvts, "eqOn", eqToggle);

    setupRotary (eqLowFreqSlider,  eqLowFreqLbl,  false, false);
    setupRotary (eqLowGainSlider,  eqLowGainLbl,  false, true);
    setupRotary (eqMidFreqSlider,  eqMidFreqLbl,  false, false);
    setupRotary (eqMidGainSlider,  eqMidGainLbl,  false, true);
    setupRotary (eqMidQSlider,     eqMidQLbl,     false, false);
    setupRotary (eqHighFreqSlider, eqHighFreqLbl, false, false);
    setupRotary (eqHighGainSlider, eqHighGainLbl, false, true);

    eqLowGainSlider.setDoubleClickReturnValue (true, 0.0);
    eqMidGainSlider.setDoubleClickReturnValue (true, 0.0);
    eqHighGainSlider.setDoubleClickReturnValue (true, 0.0);

    eqLowFreqAttach  = std::make_unique<SliderAttachment> (apvts, "eqLowFreq",  eqLowFreqSlider);
    eqLowGainAttach  = std::make_unique<SliderAttachment> (apvts, "eqLowGain",  eqLowGainSlider);
    eqMidFreqAttach  = std::make_unique<SliderAttachment> (apvts, "eqMidFreq",  eqMidFreqSlider);
    eqMidGainAttach  = std::make_unique<SliderAttachment> (apvts, "eqMidGain",  eqMidGainSlider);
    eqMidQAttach     = std::make_unique<SliderAttachment> (apvts, "eqMidQ",     eqMidQSlider);
    eqHighFreqAttach = std::make_unique<SliderAttachment> (apvts, "eqHighFreq", eqHighFreqSlider);
    eqHighGainAttach = std::make_unique<SliderAttachment> (apvts, "eqHighGain", eqHighGainSlider);

    static constexpr std::array<const char*, 8> kGainIds {{
        "gainL", "gainR", "gainC", "gainLFE", "gainLs", "gainRs", "gainLrs", "gainRrs"
    }};

    for (size_t i = 0; i < Surround71GainAudioProcessor::kNumOutputChannels; ++i)
    {
        auto& sl = channelSliders[i];
        sl.setSliderStyle (juce::Slider::LinearVertical);
        sl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (sl);

        channelAttaches[i] = std::make_unique<SliderAttachment> (apvts, kGainIds[i], sl);

        auto& nameLbl = channelNameLabels[i];
        nameLbl.setFont (makeFont (11.0f, true));
        nameLbl.setColour (juce::Label::textColourId, kTextBright);
        nameLbl.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (nameLbl);

        auto& dbLbl = channelDbLabels[i];
        configureReadoutLabel (dbLbl);
        dbLbl.setFont (makeFont (10.0f, true));
        addAndMakeVisible (dbLbl);
    }

    setSize (1080, 740);
    setResizable (true, true);
    setResizeLimits (960, 680, 1520, 1020);
    startTimerHz (30);
    timerCallback();
}

Surround71GainAudioProcessorEditor::~Surround71GainAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Surround71GainAudioProcessorEditor::updateChannelLabelsForFormat (int fmtIndex)
{
    if (fmtIndex == cachedFormatIndex)
        return;

    cachedFormatIndex = fmtIndex;

    static constexpr std::array<std::array<const char*, 8>, 6> kLabels {{
        {{ "MONO", "—", "—", "—", "—", "—", "—", "—" }},
        {{ "L", "R", "—", "—", "—", "—", "—", "—" }},
        {{ "L", "R", "Ls", "Rs", "—", "—", "—", "—" }},
        {{ "L", "R", "C", "LFE", "Ls", "Rs", "—", "—" }},
        {{ "L", "R", "C", "LFE", "Ls", "Rs", "Lrs", "Rrs" }},
        {{ "L", "R", "C", "LFE", "Ls", "Rs", "Lc", "Rc" }}
    }};

    const int safeFmt = juce::jlimit (0, 5, fmtIndex);
    for (size_t i = 0; i < 8; ++i)
    {
        const juce::String name = kLabels[static_cast<size_t> (safeFmt)][i];
        const bool active = (name != "—");
        channelNameLabels[i].setText ("Out " + juce::String (static_cast<int> (i + 1)) + "\n" + name, juce::dontSendNotification);
        channelNameLabels[i].setColour (juce::Label::textColourId, active ? kTextBright : kTextDim.withAlpha (0.4f));
        channelSliders[i].setEnabled (active);
        channelDbLabels[i].setAlpha (active ? 1.0f : 0.35f);
    }
}

void Surround71GainAudioProcessorEditor::timerCallback()
{
    auto& apvts = processor.getAPVTS();

    const int fmt = static_cast<int> (std::round (apvts.getRawParameterValue ("outputFormat")->load()));
    updateChannelLabelsForFormat (fmt);

    azimuthValLabel.setText (juce::String (apvts.getRawParameterValue ("azimuth")->load(), 1) + "°", juce::dontSendNotification);
    elevationValLabel.setText (juce::String (apvts.getRawParameterValue ("elevation")->load(), 0) + "°", juce::dontSendNotification);
    distanceValLabel.setText (juce::String (apvts.getRawParameterValue ("distance")->load(), 2) + " m", juce::dontSendNotification);
    widthValLabel.setText (juce::String (apvts.getRawParameterValue ("stereoWidth")->load(), 0), juce::dontSendNotification);
    upliftValLabel.setText (juce::String (apvts.getRawParameterValue ("upliftAmount")->load(), 0) + "%", juce::dontSendNotification);
    masterValLabel.setText (juce::String (apvts.getRawParameterValue ("masterGain")->load(), 1) + " dB", juce::dontSendNotification);

    reverbSizeValLabel.setText (juce::String (apvts.getRawParameterValue ("reverbSize")->load(), 0), juce::dontSendNotification);
    reverbHpValLabel.setText (juce::String (apvts.getRawParameterValue ("reverbHighPass")->load(), 0), juce::dontSendNotification);
    reverbLpValLabel.setText (juce::String (apvts.getRawParameterValue ("reverbLowPass")->load(), 0), juce::dontSendNotification);
    reverbGainValLabel.setText (juce::String (apvts.getRawParameterValue ("reverbGain")->load(), 1), juce::dontSendNotification);
    reflectionsValLabel.setText (juce::String (apvts.getRawParameterValue ("reflectionsGain")->load(), 1), juce::dontSendNotification);

    auto fmtHz = [] (float hz) -> juce::String
    {
        return (hz >= 1000.0f) ? (juce::String (hz / 1000.0f, 1) + " kHz")
                               : (juce::String (hz, 0) + " Hz");
    };
    auto fmtDb = [] (float db) -> juce::String
    {
        return (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
    };

    eqLowFreqLbl.setText  (fmtHz (apvts.getRawParameterValue ("eqLowFreq")->load()), juce::dontSendNotification);
    eqLowGainLbl.setText  (fmtDb (apvts.getRawParameterValue ("eqLowGain")->load()), juce::dontSendNotification);
    eqMidFreqLbl.setText  (fmtHz (apvts.getRawParameterValue ("eqMidFreq")->load()), juce::dontSendNotification);
    eqMidGainLbl.setText  (fmtDb (apvts.getRawParameterValue ("eqMidGain")->load()), juce::dontSendNotification);
    eqMidQLbl.setText     ("Q " + juce::String (apvts.getRawParameterValue ("eqMidQ")->load(), 2), juce::dontSendNotification);
    eqHighFreqLbl.setText (fmtHz (apvts.getRawParameterValue ("eqHighFreq")->load()), juce::dontSendNotification);
    eqHighGainLbl.setText (fmtDb (apvts.getRawParameterValue ("eqHighGain")->load()), juce::dontSendNotification);

    for (size_t i = 0; i < Surround71GainAudioProcessor::kNumOutputChannels; ++i)
    {
        const float peak = processor.getChannelPeak (static_cast<int> (i));
        smoothedMeters[i] = (peak > smoothedMeters[i]) ? peak : (smoothedMeters[i] * 0.85f);
        const float gainVal = static_cast<float> (channelSliders[i].getValue());
        channelDbLabels[i].setText ((gainVal <= -59.95f) ? "-inf" : juce::String (gainVal, 1), juce::dontSendNotification);
    }

    repaint();
}

void Surround71GainAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBgDark);

    const auto area = getLocalBounds().toFloat().reduced (10.0f);
    const float headerH = 44.0f;
    const float eqPanelH = 128.0f;

    const auto headerRect = area.withHeight (headerH);
    g.setColour (kPanelBg);
    g.fillRoundedRectangle (headerRect, 5.0f);
    g.setColour (kPanelBorder);
    g.drawRoundedRectangle (headerRect, 5.0f, 1.0f);

    g.setFont (makeFont (16.0f, true));
    g.setColour (kTextBright);
    g.drawText ("MY 7.1 SURROUND", headerRect.withLeft (headerRect.getX() + 14.0f).withWidth (165.0f), juce::Justification::centredLeft);

    g.setFont (makeFont (11.0f, true));
    g.setColour (kTealAccent);
    g.drawText ("SPATIAL PRO", headerRect.withLeft (headerRect.getX() + 178.0f).withWidth (95.0f), juce::Justification::centredLeft);

    g.setColour (kTextDim);
    g.drawText ("FORMAT", headerRect.withLeft (headerRect.getX() + 286.0f).withWidth (56.0f), juce::Justification::centredRight);

    auto body = area.withTop (headerRect.getBottom() + 10.0f).withBottom (area.getBottom() - eqPanelH - 10.0f);
    const float posW = body.getWidth() * 0.42f;
    const float midW = body.getWidth() * 0.27f;

    const auto posPanel = body.withWidth (posW - 5.0f);
    const auto midCol   = body.withLeft (posPanel.getRight() + 10.0f).withWidth (midW - 5.0f);
    const auto outPanel = body.withLeft (midCol.getRight() + 10.0f);

    auto drawPanel = [&] (juce::Rectangle<float> r, const juce::String& title)
    {
        g.setColour (kPanelBg);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (kPanelBorder);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);

        if (title.isNotEmpty())
        {
            g.setFont (makeFont (14.0f, true));
            g.setColour (kTextBright);
            g.drawText (title, r.reduced (12.0f, 8.0f).withHeight (22.0f), juce::Justification::centredLeft);
        }
    };

    drawPanel (posPanel, "POSITION");

    const float revH = midCol.getHeight() * 0.58f;
    const auto revPanel = midCol.withHeight (revH - 5.0f);
    const auto refPanel = midCol.withTop (revPanel.getBottom() + 10.0f);

    drawPanel (revPanel, "");
    drawPanel (refPanel, "");
    drawPanel (outPanel, "DISCRETE 8-OUT MIXER");

    const auto eqPanel = area.withTop (body.getBottom() + 10.0f);
    drawPanel (eqPanel, "");

    const float eqInnerLeft = eqPanel.getX() + 215.0f;
    const float bandW = (eqPanel.getRight() - eqInnerLeft - 14.0f) / 3.0f;
    g.setColour (kPanelBorder);
    g.drawVerticalLine (static_cast<int> (eqInnerLeft - 10.0f), eqPanel.getY() + 12.0f, eqPanel.getBottom() - 12.0f);
    g.drawVerticalLine (static_cast<int> (eqInnerLeft + bandW), eqPanel.getY() + 12.0f, eqPanel.getBottom() - 12.0f);
    g.drawVerticalLine (static_cast<int> (eqInnerLeft + bandW * 2.0f), eqPanel.getY() + 12.0f, eqPanel.getBottom() - 12.0f);

    g.setFont (makeFont (11.0f, true));
    g.setColour (kTealAccent);
    g.drawText ("LOW SHELF",  static_cast<int> (eqInnerLeft + 8),                 static_cast<int> (eqPanel.getY() + 8), 110, 16, juce::Justification::centredLeft);
    g.drawText ("MID BELL",   static_cast<int> (eqInnerLeft + bandW + 8),         static_cast<int> (eqPanel.getY() + 8), 110, 16, juce::Justification::centredLeft);
    g.drawText ("HIGH AIR",   static_cast<int> (eqInnerLeft + bandW * 2.0f + 8),  static_cast<int> (eqPanel.getY() + 8), 110, 16, juce::Justification::centredLeft);

    g.setFont (makeFont (10.0f, false));
    g.setColour (kTextDim);
    g.drawText ("64-Bit Linear-Smooth\nMastering Equalizer",
                static_cast<int> (eqPanel.getX() + 14), static_cast<int> (eqPanel.getY() + 48), 185, 36, juce::Justification::centredLeft);

    g.setFont (makeFont (10.0f, true));
    g.setColour (kTextDim);
    const float knobColX = posPanel.getRight() - 88.0f;
    g.drawText ("STEREO WIDTH",  static_cast<int> (knobColX), static_cast<int> (posPanel.getY() + 44), 80, 14, juce::Justification::centred);
    g.drawText ("UPLIFT ENGINE", static_cast<int> (knobColX), static_cast<int> (posPanel.getY() + 158), 80, 14, juce::Justification::centred);
    g.drawText ("MASTER GAIN",   static_cast<int> (knobColX), static_cast<int> (posPanel.getY() + 278), 80, 14, juce::Justification::centred);

    g.drawText ("AZIMUTH",  static_cast<int> (posPanel.getX() + 44), static_cast<int> (posPanel.getY() + 34), 60, 14, juce::Justification::centredLeft);
    g.drawText ("DISTANCE", static_cast<int> (posPanel.getX() + 44), static_cast<int> (posPanel.getBottom() - 46), 60, 14, juce::Justification::centredLeft);

    g.drawText ("VIRTUAL ACOUSTICS", static_cast<int> (revPanel.getX() + 14), static_cast<int> (revPanel.getY() + 42), 140, 14, juce::Justification::centredLeft);
    g.drawText ("SIZE",              static_cast<int> (revPanel.getX() + 14), static_cast<int> (revPanel.getY() + 94), 40, 14, juce::Justification::centredLeft);
    g.drawText ("HIGH PASS",         static_cast<int> (revPanel.getX() + 14), static_cast<int> (revPanel.getY() + 132), 70, 14, juce::Justification::centred);
    g.drawText ("LOW PASS",          static_cast<int> (revPanel.getX() + 92), static_cast<int> (revPanel.getY() + 132), 70, 14, juce::Justification::centred);
    g.drawText ("GAIN",              static_cast<int> (revPanel.getRight() - 94), static_cast<int> (revPanel.getY() + 132), 80, 14, juce::Justification::centred);

    g.drawText ("EARLY REFLECTIONS GAIN", static_cast<int> (refPanel.getX() + 14), static_cast<int> (refPanel.getY() + 48), 160, 14, juce::Justification::centredLeft);

    for (size_t i = 0; i < Surround71GainAudioProcessor::kNumOutputChannels; ++i)
    {
        const auto slBounds = channelSliders[i].getBounds().toFloat();
        const auto meterRect = juce::Rectangle<float> (slBounds.getRight() + 1.0f, slBounds.getY() + 6.0f,
                                                       4.0f, slBounds.getHeight() - 12.0f);
        g.setColour (juce::Colour (0xFF0A0D11));
        g.fillRect (meterRect);

        const float level = juce::jlimit (0.0f, 1.0f, smoothedMeters[i]);
        const float fillH = meterRect.getHeight() * level;
        g.setColour (level > 0.92f ? kMagentaArc : kTealAccent);
        g.fillRect (meterRect.withTop (meterRect.getBottom() - fillH));
    }
}

void Surround71GainAudioProcessorEditor::resized()
{
    const auto area = getLocalBounds().reduced (10);
    auto header = area.withHeight (44);
    const int eqPanelH = 128;

    formatBox.setBounds (header.getX() + 350, header.getY() + 9, 130, 26);
    upliftToggle.setBounds (header.getRight() - 290, header.getY() + 9, 145, 26);
    bypassToggle.setBounds (header.getRight() - 125, header.getY() + 9, 110, 26);

    auto body = area.withTop (header.getBottom() + 10).withBottom (area.getBottom() - eqPanelH - 10);
    const int posW = static_cast<int> (body.getWidth() * 0.42f) - 5;
    const int midW = static_cast<int> (body.getWidth() * 0.27f) - 5;

    auto posPanel = body.withWidth (posW);
    auto midCol   = body.withLeft (posPanel.getRight() + 10).withWidth (midW);
    auto outPanel = body.withLeft (midCol.getRight() + 10);

    const int rightColX = posPanel.getRight() - 88;
    stereoWidthSlider.setBounds (rightColX + 10, posPanel.getY() + 60,  60, 60);
    widthValLabel.setBounds     (rightColX + 12, posPanel.getY() + 122, 56, 20);

    upliftSlider.setBounds      (rightColX + 10, posPanel.getY() + 174, 60, 60);
    upliftValLabel.setBounds    (rightColX + 12, posPanel.getY() + 236, 56, 20);

    masterGainSlider.setBounds  (rightColX + 4,  posPanel.getY() + 296, 72, 72);
    masterValLabel.setBounds    (rightColX + 8,  posPanel.getY() + 372, 64, 22);

    const int leftPadX = posPanel.getX() + 44;
    const int padW = rightColX - leftPadX - 10;

    azimuthValLabel.setBounds (leftPadX + 62, posPanel.getY() + 31, 56, 20);
    azimuthSlider.setBounds   (leftPadX,      posPanel.getY() + 52, padW, 22);

    elevationSlider.setBounds   (posPanel.getX() + 10, posPanel.getY() + 80, 26, posPanel.getHeight() - 154);
    elevationValLabel.setBounds (posPanel.getX() + 4,  posPanel.getBottom() - 70, 38, 20);

    distanceValLabel.setBounds (leftPadX + 64, posPanel.getBottom() - 48, 56, 20);
    distanceSlider.setBounds   (leftPadX,      posPanel.getBottom() - 28, padW, 22);

    radarPad.setBounds (leftPadX, posPanel.getY() + 78, padW, posPanel.getHeight() - 134);

    const int revH = static_cast<int> (midCol.getHeight() * 0.58f) - 5;
    auto revPanel = midCol.withHeight (revH);
    auto refPanel = midCol.withTop (revPanel.getBottom() + 10);

    reverbToggle.setBounds       (revPanel.getX() + 14, revPanel.getY() + 10, revPanel.getWidth() - 28, 24);
    reverbPresetBox.setBounds    (revPanel.getX() + 14, revPanel.getY() + 60, revPanel.getWidth() - 28, 26);
    reverbSizeSlider.setBounds   (revPanel.getX() + 54, revPanel.getY() + 92, revPanel.getWidth() - 122, 22);
    reverbSizeValLabel.setBounds (revPanel.getRight() - 62, revPanel.getY() + 92, 48, 20);

    reverbHpSlider.setBounds   (revPanel.getX() + 21, revPanel.getY() + 150, 56, 56);
    reverbHpValLabel.setBounds (revPanel.getX() + 23, revPanel.getY() + 210, 52, 20);

    reverbLpSlider.setBounds   (revPanel.getX() + 99, revPanel.getY() + 150, 56, 56);
    reverbLpValLabel.setBounds (revPanel.getX() + 101, revPanel.getY() + 210, 52, 20);

    reverbGainSlider.setBounds   (revPanel.getRight() - 88, revPanel.getY() + 148, 72, 72);
    reverbGainValLabel.setBounds (revPanel.getRight() - 84, revPanel.getY() + 224, 64, 20);

    reflectionsToggle.setBounds     (refPanel.getX() + 14, refPanel.getY() + 10, refPanel.getWidth() - 28, 24);
    reflectionsGainSlider.setBounds (refPanel.getCentreX() - 36, refPanel.getY() + 66, 72, 72);
    reflectionsValLabel.setBounds   (refPanel.getCentreX() - 32, refPanel.getY() + 144, 64, 20);

    auto stripArea = outPanel.reduced (10, 36).withBottom (outPanel.getBottom() - 10);
    const int colW = stripArea.getWidth() / Surround71GainAudioProcessor::kNumOutputChannels;
    for (int i = 0; i < Surround71GainAudioProcessor::kNumOutputChannels; ++i)
    {
        auto col = stripArea.withX (stripArea.getX() + i * colW).withWidth (colW);
        channelNameLabels[static_cast<size_t> (i)].setBounds (col.removeFromTop (32));
        channelDbLabels[static_cast<size_t> (i)].setBounds   (col.removeFromBottom (22));
        channelSliders[static_cast<size_t> (i)].setBounds    (col.reduced (6, 4));
    }

    auto eqPanel = area.withTop (body.getBottom() + 10);
    eqToggle.setBounds (eqPanel.getX() + 14, eqPanel.getY() + 12, 185, 26);

    const int eqInnerLeft = eqPanel.getX() + 215;
    const int bandW = (eqPanel.getRight() - eqInnerLeft - 14) / 3;
    const int knobY = eqPanel.getY() + 28;
    const int lblY  = eqPanel.getY() + 94;

    const int b1X = eqInnerLeft + 18;
    eqLowFreqSlider.setBounds (b1X,       knobY, 62, 62);
    eqLowFreqLbl.setBounds    (b1X - 2,   lblY,  66, 20);
    eqLowGainSlider.setBounds (b1X + 95,  knobY, 62, 62);
    eqLowGainLbl.setBounds    (b1X + 93,  lblY,  66, 20);

    const int b2X = eqInnerLeft + bandW + 14;
    eqMidFreqSlider.setBounds (b2X,       knobY, 62, 62);
    eqMidFreqLbl.setBounds    (b2X - 2,   lblY,  66, 20);
    eqMidGainSlider.setBounds (b2X + 82,  knobY, 62, 62);
    eqMidGainLbl.setBounds    (b2X + 80,  lblY,  66, 20);
    eqMidQSlider.setBounds    (b2X + 164, knobY, 62, 62);
    eqMidQLbl.setBounds       (b2X + 162, lblY,  66, 20);

    const int b3X = eqInnerLeft + bandW * 2 + 18;
    eqHighFreqSlider.setBounds (b3X,      knobY, 62, 62);
    eqHighFreqLbl.setBounds    (b3X - 2,  lblY,  66, 20);
    eqHighGainSlider.setBounds (b3X + 95, knobY, 62, 62);
    eqHighGainLbl.setBounds    (b3X + 93, lblY,  66, 20);
}
