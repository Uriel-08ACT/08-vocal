#include "PluginEditor.h"

#include <BinaryData.h>

Vocal08Fonts::Vocal08Fonts()
    : medium (juce::Typeface::createSystemTypefaceFor (BinaryData::ChakraPetchMedium_ttf, BinaryData::ChakraPetchMedium_ttfSize)),
      bold (juce::Typeface::createSystemTypefaceFor (BinaryData::ChakraPetchBold_ttf, BinaryData::ChakraPetchBold_ttfSize))
{
}

namespace
{
const juce::Colour ink { 0xff05080c }, glass { 0xffbfe9ff }, chalk { 0xfff1f8fb }, muted { 0xff8fa5b2 };
const juce::Colour quiet { 0xff1f6f8b }, rising { 0xff4df0d0 }, impact { 0xffffb36b };

juce::Font font (float height, bool bold = false)
{
    const juce::SharedResourcePointer<Vocal08Fonts> fonts;
    return juce::Font (juce::FontOptions (bold ? fonts->bold : fonts->medium).withHeight (height));
}

/** Colour of the riser at a point in time: cold and dark first, hot at the vocal. */
juce::Colour heat (float progress)
{
    return progress < 0.6f ? quiet.interpolatedWith (rising, progress / 0.6f)
                           : rising.interpolatedWith (impact, (progress - 0.6f) / 0.4f);
}

void drawGlass (juce::Graphics& g, juce::Rectangle<float> area, float corner, float strength)
{
    g.setGradientFill ({ glass.withAlpha (0.10f * strength), area.getTopLeft(),
                         glass.withAlpha (0.03f * strength), area.getBottomLeft(), false });
    g.fillRoundedRectangle (area, corner);
    g.setGradientFill ({ glass.withAlpha (0.34f * strength), area.getTopLeft(),
                         glass.withAlpha (0.10f * strength), area.getBottomLeft(), false });
    g.drawRoundedRectangle (area.reduced (0.5f), corner, 1.0f);
}

void drawLit (juce::Graphics& g, juce::Rectangle<float> area, float corner)
{
    g.setColour (rising.withAlpha (0.16f));
    g.fillRoundedRectangle (area, corner);
    g.setColour (rising);
    g.drawRoundedRectangle (area.reduced (0.75f), corner, 1.5f);
}

struct Preset
{
    const char* name;
    bool instrument;
    std::array<float, effectIds.size()> amounts; // pitch, filter, phone, chorus, drive, tremolo
};

constexpr Preset presetList[] {
    { "Clean Pull",   false, { 0.0f,  0.0f, 0.0f, 0.0f, 0.0f, 0.0f } },
    { "Big Climb",    false, { 0.5f,  0.7f, 0.0f, 0.5f, 0.2f, 0.0f } },
    { "Wide Air",     true,  { 0.0f,  0.4f, 0.0f, 0.8f, 0.0f, 0.0f } },
    { "Old Radio",    false, { 0.0f,  0.0f, 1.0f, 0.0f, 0.4f, 0.0f } },
    { "Dirty Lift",   false, { 0.25f, 0.5f, 0.0f, 0.4f, 0.8f, 0.0f } },
    { "Pulse In",     true,  { 0.0f,  0.6f, 0.0f, 0.4f, 0.0f, 0.9f } },
    { "Soft Wash",    true,  { 0.0f,  0.8f, 0.0f, 0.2f, 0.0f, 0.0f } },
    { "Tape Startup", false, { 1.0f,  0.3f, 0.2f, 0.3f, 0.3f, 0.0f } } };

float peakBetween (const riser::Stereo& audio, double from, double to)
{
    const auto first = (size_t) from;
    const auto last = juce::jmin (audio.size(), (size_t) to + 1);
    const auto stride = juce::jmax ((size_t) 1, (last > first ? last - first : 0) / 256);
    float peak = 0.0f;
    for (auto n = first; n < last; n += stride)
        peak = juce::jmax (peak, std::abs (audio.left[n]), std::abs (audio.right[n]));
    return juce::jmin (1.0f, peak);
}

void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const riser::Stereo& audio,
               double from, double to, juce::Colour colour)
{
    const auto columns = (int) area.getWidth() / 3;
    const auto step = (to - from) / columns;
    g.setColour (colour);
    for (int i = 0; i < columns; ++i)
    {
        const auto h = juce::jmax (1.5f, peakBetween (audio, from + i * step, from + (i + 1) * step) * area.getHeight());
        g.fillRoundedRectangle (area.getX() + (float) i * 3.0f, area.getCentreY() - h * 0.5f, 2.0f, h, 1.0f);
    }
}
}

//==============================================================================
Vocal08Look::Vocal08Look()
{
    setColour (juce::ComboBox::textColourId, chalk);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0d151c));
    setColour (juce::PopupMenu::textColourId, chalk);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, rising);
    setColour (juce::PopupMenu::highlightedTextColourId, ink);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0d151c));
    setColour (juce::TooltipWindow::textColourId, chalk);
}

juce::Font Vocal08Look::getComboBoxFont (juce::ComboBox&) { return font (15.0f); }
juce::Font Vocal08Look::getPopupMenuFont() { return font (16.0f); }

void Vocal08Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    drawGlass (g, juce::Rectangle<int> (w, h).toFloat(), (float) h * 0.5f, 1.0f);
    juce::Path arrow;
    const auto x = (float) w - 19.0f, y = (float) h * 0.5f;
    arrow.startNewSubPath (x - 4.0f, y - 2.0f);
    arrow.lineTo (x, y + 2.0f);
    arrow.lineTo (x + 4.0f, y - 2.0f);
    g.setColour (muted);
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

void Vocal08Look::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (box.getLocalBounds().withTrimmedLeft (10).withTrimmedRight (30));
    label.setFont (getComboBoxFont (box));
}

void Vocal08Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const auto centre = area.getCentre();
    const auto radius = area.getWidth() * 0.5f;
    const auto angle = startAngle + pos * (endAngle - startAngle);
    const auto lit = heat (0.35f + 0.65f * pos);

    // A dark lens, lit from the side the dial points to.
    const auto body = area.reduced (13.0f);
    const auto rim = centre.getPointOnCircumference (body.getWidth() * 0.5f, angle);
    g.setGradientFill ({ lit.withAlpha (0.30f), rim, ink.withAlpha (0.0f), centre, true });
    g.fillEllipse (body);
    g.setGradientFill ({ glass.withAlpha (0.16f), body.getTopLeft(), glass.withAlpha (0.02f), body.getBottomRight(), false });
    g.fillEllipse (body);
    g.setGradientFill ({ glass.withAlpha (0.55f), body.getTopLeft(), glass.withAlpha (0.08f), body.getBottomRight(), false });
    g.drawEllipse (body, 1.2f);

    // One stop per length; the chosen one is lit.
    const auto stops = juce::jmax (1, juce::roundToInt (slider.getMaximum() - slider.getMinimum()));
    for (int i = 0; i <= stops; ++i)
    {
        const auto stopPos = (float) i / (float) stops;
        const auto stop = centre.getPointOnCircumference (radius - 5.0f, startAngle + stopPos * (endAngle - startAngle));
        const auto chosen = std::abs (stopPos - pos) < 0.01f;
        if (chosen)
        {
            g.setColour (lit.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (stop));
        }
        g.setColour (chosen ? lit : muted.withAlpha (0.6f));
        g.fillEllipse (juce::Rectangle<float> (chosen ? 6.0f : 3.0f, chosen ? 6.0f : 3.0f).withCentre (stop));
    }

    const auto text = slider.getTextFromValue (slider.getValue());
    const auto middle = body.toNearestInt();
    g.setColour (chalk);
    g.setFont (font (58.0f, true));
    g.drawText (text.upToFirstOccurrenceOf (" ", false, false), middle.translated (0, -10), juce::Justification::centred);
    g.setColour (muted);
    g.setFont (font (16.0f));
    g.drawText (text.fromFirstOccurrenceOf (" ", false, false), middle.translated (0, 30), juce::Justification::centred);
}

void Vocal08Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat();
    const auto corner = b.getProperties().contains ("pill") ? area.getHeight() * 0.5f : 10.0f;
    if (b.getToggleState())
        drawLit (g, area, corner);
    else
        drawGlass (g, area, corner, down ? 2.0f : over ? 1.5f : 1.0f);
}

void Vocal08Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour ((b.getToggleState() ? rising : chalk).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
    g.setFont (font (14.0f, true));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat();
    const auto on = getToggleState() || showsStop;
    if (on)
        drawLit (g, area, area.getHeight() * 0.5f);
    else
        drawGlass (g, area, area.getHeight() * 0.5f, down ? 2.0f : over ? 1.5f : 1.0f);

    g.setColour ((on ? rising : chalk).withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f));
    const auto c = area.getCentre();
    juce::Path p;
    if (icon == Icon::play)
    {
        if (showsStop)
            p.addRoundedRectangle (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 2.0f);
        else
            p.addTriangle (c.x - 7.0f, c.y - 11.0f, c.x - 7.0f, c.y + 11.0f, c.x + 12.0f, c.y);
        g.fillPath (p);
        return;
    }

    constexpr auto end = 5.7f;
    p.addCentredArc (c.x, c.y, 11.0f, 11.0f, 0.0f, 0.6f, end, true);
    const auto tip = c.getPointOnCircumference (11.0f, end);
    const auto back = end - juce::MathConstants<float>::halfPi;
    p.startNewSubPath (tip.getPointOnCircumference (7.0f, back - 0.75f));
    p.lineTo (tip);
    p.lineTo (tip.getPointOnCircumference (7.0f, back + 0.75f));
    g.strokePath (p, { 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
}

//==============================================================================
EffectTile::EffectTile (const juce::String& name, Icon i) : icon (i)
{
    setName (name);
    setTitle (name);
    setTooltip ("Click to switch on or off, drag up or down for the amount");
    setSliderStyle (juce::Slider::LinearBarVertical);
    setSliderSnapsToMousePosition (false);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setScrollWheelEnabled (true);
}

void EffectTile::mouseUp (const juce::MouseEvent& e)
{
    // Toggle before the base class ends the gesture, so hosts record it as one edit.
    if (! e.mouseWasDraggedSinceMouseDown())
    {
        if (getValue() > 0.0)
        {
            lastAmount = getValue();
            setValue (0.0, juce::sendNotificationSync);
        }
        else
            setValue (lastAmount, juce::sendNotificationSync);
    }
    juce::Slider::mouseUp (e);
}

void EffectTile::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const auto amount = (float) getValue();
    const auto on = amount > 0.0f;
    drawGlass (g, area, 14.0f, isMouseOverOrDragging() ? 1.5f : 1.0f);

    if (on)
    {
        // The tile fills like a glass with the amount.
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path outline;
        outline.addRoundedRectangle (area, 14.0f);
        g.reduceClipRegion (outline);
        const auto level = area.withTop (area.getBottom() - amount * area.getHeight());
        g.setGradientFill ({ heat (0.4f + 0.6f * amount).withAlpha (0.34f), level.getTopLeft(),
                             quiet.withAlpha (0.18f), area.getBottomLeft(), false });
        g.fillRect (level);
        g.setColour (heat (0.4f + 0.6f * amount).withAlpha (0.35f));
        g.fillRect (level.withHeight (1.5f));
    }
    if (on)
    {
        g.setColour (rising.withAlpha (0.8f));
        g.drawRoundedRectangle (area.reduced (0.75f), 14.0f, 1.5f);
    }

    const auto c = area.getCentre().translated (0.0f, -11.0f);
    juce::Path p;
    const auto plot = [&] (auto&& y)
    {
        for (int x = -16; x <= 16; ++x)
            x == -16 ? p.startNewSubPath (c.x - 16.0f, c.y + y (-16.0f)) : p.lineTo (c.x + (float) x, c.y + y ((float) x));
    };

    switch (icon)
    {
        case Icon::pitch: // a wave that speeds up
            plot ([] (float x) { const auto t = (x + 16.0f) / 32.0f; return -7.0f * std::sin (t * t * 19.0f); });
            break;
        case Icon::filter: // a resonant cutoff
            plot ([] (float x) { return x < 0.0f ? -1.0f : x < 6.0f ? -1.0f - x * 1.1f : juce::jmin (8.0f, -7.6f + (x - 6.0f) * 1.9f); });
            break;
        case Icon::phone: // a narrow band
            plot ([] (float x) { const auto a = std::abs (x); return a < 6.0f ? -7.0f : a > 11.0f ? 7.0f : -7.0f + 14.0f * (a - 6.0f) / 5.0f; });
            break;
        case Icon::chorus: // two drifting voices
            plot ([] (float x) { return 6.0f * std::sin (x * 0.28f); });
            plot ([] (float x) { return 6.0f * std::sin (x * 0.28f + 1.3f); });
            break;
        case Icon::drive: // a clipped wave
            plot ([] (float x) { return juce::jlimit (-7.0f, 7.0f, 15.0f * std::sin (x * 0.38f)); });
            break;
        case Icon::tremolo: // pulses
            for (int i = 0; i < 7; ++i)
            {
                const auto h = i % 2 == 0 ? 8.0f : 2.5f;
                p.startNewSubPath (c.x - 15.0f + (float) i * 5.0f, c.y - h);
                p.lineTo (c.x - 15.0f + (float) i * 5.0f, c.y + h);
            }
            break;
    }
    g.setColour (chalk);
    g.strokePath (p, { 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

    g.setFont (font (13.0f, true));
    g.drawText (isMouseButtonDown() ? juce::String (juce::roundToInt (amount * 100.0f)) + "%" : getName(),
                getLocalBounds().removeFromBottom (26), juce::Justification::centredTop);
}

//==============================================================================
void RiserDragSource::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6)
        return;

    dragging = true;
    const auto file = processor.writeRiserFile();
    if (file != juce::File())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (
            { file.getFullPathName() }, false, this,
            [safe = juce::Component::SafePointer<RiserDragSource> (this)] { if (safe != nullptr) safe->dragging = false; });

    // The project is about to hold its own copy, so stop playing it automatically as well.
    processor.parameters.getParameter ("auto")->setValueNotifyingHost (0.0f);
}

void DragPill::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const auto ready = processor.getRiser() != nullptr;
    if (ready)
    {
        g.setGradientFill ({ rising, area.getTopLeft(), impact, area.getTopRight(), false });
        g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
        if (isMouseOver())
        {
            g.setColour (juce::Colours::white.withAlpha (0.2f));
            g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
        }
    }
    else
        drawGlass (g, area, area.getHeight() * 0.5f, 0.8f);

    g.setColour (ready ? ink : muted);
    g.setFont (font (15.0f, true));
    g.drawText (ready ? "DRAG TO PROJECT" : processor.getSource().empty() ? "DROP A VOCAL" : "NOTHING AUDIBLE HERE",
                getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
bool RingView::hitTest (int x, int y)
{
    const auto distance = getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y });
    return distance > innerRadius - 10.0f && distance < outerRadius + 8.0f;
}

void RingView::riserChanged()
{
    const auto audio = processor.getRiser();
    for (int i = 0; i < numBars; ++i)
        target[(size_t) i] = audio == nullptr ? 0.0f
            : peakBetween (*audio, (double) audio->size() * i / numBars, (double) audio->size() * (i + 1) / numBars) / 0.7f;
}

void RingView::advance()
{
    const auto previewing = processor.isPreviewing(), empty = processor.getRiser() == nullptr;
    bool moving = previewing || previewing != wasPreviewing || empty;
    wasPreviewing = previewing;

    for (size_t i = 0; i < target.size(); ++i)
        if (const auto gap = target[i] - shown[i]; std::abs (gap) > 0.002f)
        {
            shown[i] += gap * 0.25f;
            moving = true;
        }

    const auto at = (size_t) juce::jlimit (0, numBars - 1, (int) (processor.getPreviewPosition() * numBars));
    const auto wantedGlow = previewing ? shown[at] : 0.0f;
    moving = moving || std::abs (wantedGlow - glow) > 0.01f;
    glow += (wantedGlow - glow) * 0.3f;
    phase += 0.04f;

    if (moving)
        repaint();
}

void RingView::paint (juce::Graphics& g)
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    const auto empty = processor.getRiser() == nullptr;
    const auto previewing = processor.isPreviewing();
    const auto position = (float) processor.getPreviewPosition();
    constexpr auto gap = 0.10f; // radians left open either side of twelve o'clock
    constexpr auto sweep = juce::MathConstants<float>::twoPi - 2.0f * gap;

    if (glow > 0.01f)
    {
        const auto r = outerRadius + 10.0f;
        g.setGradientFill ({ heat (position).withAlpha (0.35f * glow), centre, heat (position).withAlpha (0.0f), centre.translated (r, 0.0f), true });
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre));
    }

    const auto spoke = [&] (float angle, float from, float to, float width)
    {
        juce::Path p;
        p.startNewSubPath (centre.getPointOnCircumference (from, angle));
        p.lineTo (centre.getPointOnCircumference (to, angle));
        g.strokePath (p, { width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    };

    for (int i = 0; i < numBars; ++i)
    {
        const auto progress = (float) i / (float) (numBars - 1);
        const auto angle = gap + progress * sweep;
        const auto idle = empty ? 0.05f + 0.05f * (1.0f + std::sin (progress * 25.0f - phase)) * progress : 0.0f;
        const auto height = juce::jmax (idle, juce::jmin (1.0f, shown[(size_t) i])) * (outerRadius - innerRadius - 6.0f);
        const auto upcoming = previewing && progress > position;
        const auto colour = heat (progress).withMultipliedAlpha (empty ? 0.55f : upcoming ? 0.35f : 1.0f);

        if (! empty && ! upcoming)
        {
            g.setColour (colour.withMultipliedAlpha (0.16f));
            spoke (angle, innerRadius, innerRadius + height, 7.0f);
        }
        g.setColour (colour);
        spoke (angle, innerRadius, innerRadius + juce::jmax (0.5f, height), 2.2f);
    }

    if (previewing)
    {
        g.setColour (chalk);
        spoke (gap + position * sweep, innerRadius - 5.0f, outerRadius, 2.0f);
    }
}

//==============================================================================
void SourceView::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    drawGlass (g, area, 10.0f, 0.7f);

    const auto& source = processor.getSource();
    if (source.empty())
        return;

    const auto total = (double) source.size();
    drawWave (g, area.reduced (2.0f, 6.0f), source, viewStart * total, (viewStart + viewLength) * total, muted);

    const auto marker = (processor.getStartSeconds() * processor.getSourceRate() / total - viewStart) / viewLength;
    if (marker >= 0.0 && marker <= 1.0)
    {
        const auto x = (float) marker * (area.getWidth() - 2.0f);
        g.setGradientFill ({ impact.withAlpha (0.28f), x, 0.0f, impact.withAlpha (0.0f), x + 40.0f, 0.0f, false });
        g.fillRect (juce::Rectangle<float> (x, 0.0f, 40.0f, area.getHeight()).getIntersection (area));
        g.setColour (impact);
        g.fillRoundedRectangle (x, 0.0f, 2.0f, area.getHeight(), 1.0f);
    }
}

void SourceView::mouseDown (const juce::MouseEvent& e)
{
    const auto& source = processor.getSource();
    if (source.empty())
        return;
    const auto where = viewStart + viewLength * juce::jlimit (0.0, 1.0, (double) e.x / getWidth());
    processor.setStartSeconds (where * (double) source.size() / processor.getSourceRate());
    repaint();
}

void SourceView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto x = juce::jlimit (0.0, 1.0, (double) e.x / getWidth());
    const auto anchor = viewStart + viewLength * x;
    viewLength = juce::jlimit (0.002, 1.0, viewLength * std::pow (0.3, (double) wheel.deltaY));
    viewStart = juce::jlimit (0.0, 1.0 - viewLength, anchor - viewLength * x - 0.5 * wheel.deltaX * viewLength);
    repaint();
}

//==============================================================================
Vocal08Editor::Vocal08Editor (Vocal08Processor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&look);

    for (auto* c : std::initializer_list<juce::Component*> { &ring, &dragPill, &sourceView, &length, &listen, &loop, &capture, &open,
                                                             &vox, &inst, &autoPlace, &presets })
        addAndMakeVisible (c);

    length.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    length.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    length.setTitle ("Riser length");
    length.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    lengthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.parameters, "length", length);

    inst.setClickingTogglesState (true);
    inst.onStateChange = [this] { vox.setToggleState (! inst.getToggleState(), juce::dontSendNotification); };
    vox.onClick = [this] { inst.setToggleState (false, juce::sendNotification); };
    vox.setToggleState (true, juce::dontSendNotification);
    instAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "mode", inst);

    for (size_t i = 0; i < effects.size(); ++i)
    {
        addAndMakeVisible (effects[i]);
        effectAttachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (processor.parameters, effectIds[i], effects[i]));
    }

    autoPlace.getProperties().set ("pill", true);
    autoPlace.setClickingTogglesState (true);
    autoPlace.setTooltip ("Plays the riser by itself, right before the vocal you captured");
    autoAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "auto", autoPlace);
    autoPlace.setEnabled (processor.canAutoPlace());

    loop.setClickingTogglesState (true);
    loop.setToggleState (processor.loop, juce::dontSendNotification);
    loop.onClick = [this] { processor.loop = loop.getToggleState(); };
    listen.onClick = [this] { processor.setPreviewing (! processor.isPreviewing()); };
    open.onClick = [this] { browse(); };
    listen.setEnabled (processor.getRiser() != nullptr);
    listen.setTooltip ("Listen to the riser");
    loop.setTooltip ("Loop the preview");
    capture.setTooltip ("Records this track while your project plays, and stops when it stops");
    capture.onClick = [this]
    {
        status.clear();
        processor.isCapturing() ? processor.stopCapture() : processor.startCapture();
        repaint();
    };

    presets.setTextWhenNothingSelected ("Presets");
    presets.setTitle ("Presets");
    for (int i = 0; i < juce::numElementsInArray (presetList); ++i)
        presets.addItem (presetList[i].name, i + 1);
    presets.onChange = [this] { applyPreset (presets.getSelectedId() - 1); };

    processor.addChangeListener (this);
    ring.riserChanged();
    startTimerHz (30);
    setSize (560, 740);
}

Vocal08Editor::~Vocal08Editor()
{
    processor.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void Vocal08Editor::setParameter (const char* id, float normalised)
{
    auto* parameter = processor.parameters.getParameter (id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (normalised);
    parameter->endChangeGesture();
}

void Vocal08Editor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, juce::numElementsInArray (presetList)))
        return;
    setParameter ("mode", presetList[index].instrument ? 1.0f : 0.0f);
    for (size_t i = 0; i < effectIds.size(); ++i)
        setParameter (effectIds[i], presetList[index].amounts[i]);
}

void Vocal08Editor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    ring.riserChanged();
    repaint();
}

void Vocal08Editor::timerCallback()
{
    listen.setShowsStop (processor.isPreviewing());
    listen.setEnabled (processor.getRiser() != nullptr);
    capture.setToggleState (processor.isCapturing(), juce::dontSendNotification);
    capture.setButtonText (! processor.isCapturing() ? juce::String ("CAPTURE")
                           : processor.isWaitingForPlayback() ? juce::String ("PRESS PLAY")
                           : "STOP " + juce::String (processor.getCapturedSeconds(), 1));
    autoPlace.setEnabled (processor.canAutoPlace());

    if (std::exchange (wasCapturing, processor.isCapturing()) && ! processor.isCapturing())
    {
        if (processor.getCapturedSeconds() > 0.0 && ! processor.getSourceName().startsWith ("Capture"))
            status = "Nothing was heard on this track";
        sourceView.resetZoom();
        repaint();
    }
    ring.advance();

    if (! juce::approximatelyEqual (std::exchange (shownBpm, processor.getBpm()), processor.getBpm()))
        repaint (460, 70, 100, 60);
}

bool Vocal08Editor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"))
            return true;
    return false;
}

void Vocal08Editor::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (const auto& f : files)
        if (isInterestedInFileDrag ({ f }))
        {
            load (juce::File (f));
            break;
        }
    repaint();
}

void Vocal08Editor::load (const juce::File& file)
{
    status = processor.loadSource (file) ? juce::String() : "Could not read " + file.getFileName();
    sourceView.resetZoom();
    repaint();
}

void Vocal08Editor::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a vocal", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& c)
                          {
                              if (c.getResult() != juce::File())
                                  load (c.getResult());
                          });
}

//==============================================================================
void Vocal08Editor::paint (juce::Graphics& g)
{
    g.drawImage (background, getLocalBounds().toFloat());

    g.setFont (font (32.0f, true));
    g.setGradientFill ({ rising, 24.0f, 0.0f, impact, 64.0f, 0.0f, false });
    g.drawText ("08", 24, 14, 46, 38, juce::Justification::centredLeft);
    g.setColour (chalk);
    g.setFont (font (32.0f));
    g.drawText ("Vocal", 70, 14, 120, 38, juce::Justification::centredLeft);

    g.setColour (chalk);
    g.setFont (font (24.0f, true));
    g.drawText (juce::String (processor.getBpm(), 1), 460, 74, 76, 26, juce::Justification::centredRight);
    g.setColour (muted);
    g.setFont (font (13.0f));
    g.drawText ("BPM", 460, 100, 76, 16, juce::Justification::centredRight);

    const auto label = status.isNotEmpty() ? status : describeSource();
    g.setColour (status.isNotEmpty() ? impact : muted);
    g.setFont (font (14.0f));
    g.drawFittedText (label, 24, 562, getWidth() - 48, 18, juce::Justification::centredLeft, 1);
}

juce::String Vocal08Editor::describeSource() const
{
    if (processor.getSource().empty())
        return "Drop a file, open one, or capture this track";
    if (processor.canAutoPlace())
        return "Vocal comes in at bar " + juce::String (processor.getVocalBar()) + "  /  click to move the start, scroll to zoom";
    return processor.getSourceName() + "  /  click to set the start, scroll to zoom";
}

void Vocal08Editor::paintOverChildren (juce::Graphics& g)
{
    if (! dropHover)
        return;
    g.setColour (rising.withAlpha (0.12f));
    g.fillAll();
    g.setColour (rising);
    g.drawRect (getLocalBounds(), 3);
}

void Vocal08Editor::resized()
{
    // The backdrop never changes, so it is drawn once: a horizon glow and faint orbits.
    background = juce::Image (juce::Image::RGB, getWidth() * 2, getHeight() * 2, true);
    {
        juce::Graphics g (background);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.fillAll (ink);
        const juce::Point<float> centre (280.0f, 282.0f);
        g.setGradientFill ({ juce::Colour (0xff12384a), centre, ink.withAlpha (0.0f), centre.translated (330.0f, 0.0f), true });
        g.fillAll();
        g.setGradientFill ({ impact.withAlpha (0.13f), 280.0f, -60.0f, impact.withAlpha (0.0f), 280.0f, 190.0f, true });
        g.fillAll();
        for (int i = 0; i < 6; ++i)
        {
            const auto r = 226.0f + (float) (i * i) * 9.0f + (float) i * 14.0f;
            g.setColour (glass.withAlpha (0.085f - 0.012f * (float) i));
            g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre), 1.0f);
        }
    }

    presets.setBounds (376, 18, 160, 34);
    ring.setBounds (60, 62, 440, 440);
    length.setBounds (170, 172, 220, 220);
    vox.setBounds (24, 78, 64, 32);
    inst.setBounds (24, 116, 64, 32);
    listen.setBounds (24, 436, 64, 64);
    loop.setBounds (472, 436, 64, 64);
    dragPill.setBounds (96, 510, 180, 38);
    autoPlace.setBounds (284, 510, 180, 38);
    sourceView.setBounds (24, 584, 320, 48);
    open.setBounds (352, 584, 76, 48);
    capture.setBounds (436, 584, 100, 48);

    int x = 24;
    for (auto& effect : effects)
    {
        effect.setBounds (x, 648, 78, 70);
        x += 87;
    }
}
