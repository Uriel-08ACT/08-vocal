#include "PluginEditor.h"

namespace
{
const juce::Colour ink { 0xff101312 }, panel { 0xff1a1f1d }, line { 0xff323a37 };
const juce::Colour chalk { 0xffeef2ec }, muted { 0xff93a09a }, accent { 0xffff7a45 };

juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

struct Preset { const char* name; int flags; }; // bits: inst, phone, chorus, drive, tremolo
constexpr Preset presetList[] { { "Clean Pull", 0 }, { "Wide Air", 1 | 4 }, { "Old Radio", 2 | 8 },
                                { "Dirty Lift", 8 | 4 }, { "Pulse In", 16 | 4 }, { "Soft Wash", 1 } };

void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const riser::Stereo& audio,
               double from, double to, juce::Colour colour)
{
    const auto columns = (int) area.getWidth() / 3;
    const auto step = (to - from) / columns;
    g.setColour (colour);
    for (int i = 0; i < columns; ++i)
    {
        const auto first = (size_t) (from + i * step);
        const auto last = juce::jmin (audio.size(), (size_t) (from + (i + 1) * step) + 1);
        const auto stride = juce::jmax ((size_t) 1, (last > first ? last - first : 0) / 256);
        float peak = 0.0f;
        for (auto n = first; n < last; n += stride)
            peak = juce::jmax (peak, std::abs (audio.left[n]), std::abs (audio.right[n]));
        const auto h = juce::jmax (1.5f, juce::jmin (1.0f, peak) * area.getHeight());
        g.fillRoundedRectangle (area.getX() + (float) i * 3.0f, area.getCentreY() - h * 0.5f, 2.0f, h, 1.0f);
    }
}
}

//==============================================================================
Vocal08Look::Vocal08Look()
{
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::textColourId, chalk);
    setColour (juce::ComboBox::arrowColourId, muted);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, chalk);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, ink);
}

void Vocal08Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const auto size = juce::jmin (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();
    const auto radius = size * 0.5f - 4.0f;
    const auto angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    const juce::PathStrokeType stroke (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (line);
    g.strokePath (track, stroke);
    g.setColour (accent);
    g.strokePath (value, stroke);

    const auto body = juce::Rectangle<float> (radius * 1.68f, radius * 1.68f).withCentre (centre);
    g.setColour (panel.brighter (0.06f));
    g.fillEllipse (body);
    g.setColour (line);
    g.drawEllipse (body, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-2.5f, -radius * 0.74f, 5.0f, radius * 0.26f, 2.5f);
    g.setColour (chalk);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void Vocal08Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? accent : panel.brighter (down ? 0.18f : over ? 0.1f : 0.0f));
    g.fillRoundedRectangle (area, 5.0f);
    if (! b.getToggleState())
    {
        g.setColour (line);
        g.drawRoundedRectangle (area, 5.0f, 1.0f);
    }
}

void Vocal08Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? ink : chalk);
    g.setFont (font (13.0f, true));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

//==============================================================================
void RiserView::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 8.0f);

    const auto audio = processor.getRiser();
    if (audio == nullptr)
    {
        g.setColour (muted);
        g.setFont (font (15.0f));
        g.drawFittedText (processor.getSource().empty() ? "Drop a vocal here, or put 08 Vocal on the vocal track and hit CAPTURE"
                                                        : "Nothing audible after the start marker",
                          getLocalBounds().reduced (24), juce::Justification::centred, 2);
        return;
    }

    const auto wave = area.reduced (14.0f, 12.0f).withTrimmedBottom (18.0f);
    drawWave (g, wave, *audio, 0.0, (double) audio->size(), accent);

    if (processor.isPreviewing())
    {
        g.setColour (chalk);
        g.fillRect (wave.getX() + wave.getWidth() * (float) processor.getPreviewPosition(), wave.getY(), 1.5f, wave.getHeight());
    }

    g.setColour (muted);
    g.setFont (font (13.0f));
    g.drawText ("Drag this into your project, ending where the vocal starts",
                getLocalBounds().removeFromBottom (24), juce::Justification::centred);
}

void RiserView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6)
        return;

    dragging = true;
    const auto file = processor.writeRiserFile();
    if (file != juce::File())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (
            { file.getFullPathName() }, false, this,
            [safe = juce::Component::SafePointer<RiserView> (this)] { if (safe != nullptr) safe->dragging = false; });
}

//==============================================================================
void SourceView::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& source = processor.getSource();
    if (source.empty())
        return;

    const auto total = (double) source.size();
    drawWave (g, area.reduced (0.0f, 5.0f), source, viewStart * total, (viewStart + viewLength) * total, muted);

    const auto marker = (processor.getStartSeconds() * processor.getSourceRate() / total - viewStart) / viewLength;
    if (marker >= 0.0 && marker <= 1.0)
    {
        g.setColour (accent);
        g.fillRect ((float) marker * (area.getWidth() - 2.0f), 0.0f, 2.0f, area.getHeight());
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

    for (auto* c : std::initializer_list<juce::Component*> { &riserView, &sourceView, &length, &listen, &loop, &capture, &open,
                                                             &vox, &inst, &phone, &chorus, &drive, &tremolo, &presets })
        addAndMakeVisible (c);

    length.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    length.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    length.setTitle ("Riser length");
    length.onValueChange = [this] { repaint(); };
    lengthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.parameters, "length", length);

    inst.setClickingTogglesState (true);
    inst.onStateChange = [this] { vox.setToggleState (! inst.getToggleState(), juce::dontSendNotification); };
    vox.onClick = [this] { inst.setToggleState (false, juce::sendNotification); };
    vox.setToggleState (true, juce::dontSendNotification);
    instAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "mode", inst);

    const std::pair<juce::TextButton*, const char*> effects[] { { &phone, "phone" }, { &chorus, "chorus" },
                                                                { &drive, "drive" }, { &tremolo, "tremolo" } };
    for (const auto& [button, id] : effects)
    {
        button->setClickingTogglesState (true);
        effectAttachments.add (new ButtonAttachment (processor.parameters, id, *button));
    }

    loop.setClickingTogglesState (true);
    loop.setToggleState (processor.loop, juce::dontSendNotification);
    loop.onClick = [this] { processor.loop = loop.getToggleState(); };
    listen.onClick = [this] { processor.setPreviewing (! processor.isPreviewing()); };
    open.onClick = [this] { browse(); };
    capture.setTooltip ("Records this track while your project plays. Click again to stop.");
    capture.onClick = [this]
    {
        if (processor.isCapturing())
        {
            processor.stopCapture();
            status = processor.getSource().empty() ? "Nothing was heard on this track" : juce::String();
            sourceView.resetZoom();
        }
        else
        {
            status.clear();
            processor.startCapture();
        }
        repaint();
    };

    presets.setTextWhenNothingSelected ("Presets");
    presets.setTitle ("Presets");
    for (int i = 0; i < juce::numElementsInArray (presetList); ++i)
        presets.addItem (presetList[i].name, i + 1);
    presets.onChange = [this] { applyPreset (presets.getSelectedId() - 1); };

    processor.addChangeListener (this);
    startTimerHz (30);
    setSize (480, 620);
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
    int bit = 1;
    for (const auto* id : { "mode", "phone", "chorus", "drive", "tremolo" })
    {
        setParameter (id, (presetList[index].flags & bit) != 0 ? 1.0f : 0.0f);
        bit <<= 1;
    }
}

void Vocal08Editor::timerCallback()
{
    listen.setButtonText (processor.isPreviewing() ? "STOP" : "LISTEN");
    listen.setEnabled (processor.getRiser() != nullptr);
    capture.setToggleState (processor.isCapturing(), juce::dontSendNotification);
    capture.setButtonText (processor.isCapturing() ? "STOP " + juce::String (processor.getCapturedSeconds(), 1) + "s" : "CAPTURE");
    if (processor.isPreviewing())
        riserView.repaint();
    repaint (0, 0, getWidth(), 56);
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
    g.fillAll (ink);

    g.setFont (font (30.0f, true));
    g.setColour (accent);
    g.drawText ("08", 20, 12, 42, 34, juce::Justification::centredLeft);
    g.setColour (chalk);
    g.drawText ("Vocal", 62, 12, 100, 34, juce::Justification::centredLeft);

    g.setColour (muted);
    g.setFont (font (13.0f));
    g.drawText (juce::String (processor.getBpm(), 1) + " BPM", 210, 12, 90, 34, juce::Justification::centredRight);

    const auto label = status.isNotEmpty() ? status
                     : processor.getSource().empty() ? juce::String ("No vocal loaded")
                     : processor.getSourceName() + "  (click to set the start, scroll to zoom)";
    g.setColour (status.isNotEmpty() ? accent : muted);
    g.drawFittedText (label, 20, 238, getWidth() - 40, 18, juce::Justification::centredLeft, 1);

    g.setColour (chalk);
    g.setFont (font (20.0f, true));
    g.drawText (length.getTextFromValue (length.getValue()), 0, 520, getWidth(), 24, juce::Justification::centred);
}

void Vocal08Editor::paintOverChildren (juce::Graphics& g)
{
    if (! dropHover)
        return;
    g.setColour (accent.withAlpha (0.14f));
    g.fillAll();
    g.setColour (accent);
    g.drawRect (getLocalBounds(), 3);
}

void Vocal08Editor::resized()
{
    presets.setBounds (316, 14, 144, 30);
    riserView.setBounds (20, 60, 440, 170);
    sourceView.setBounds (20, 260, 440, 44);

    const auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<juce::Component*> items)
    {
        const auto width = (row.getWidth() - 8 * ((int) items.size() - 1)) / (int) items.size();
        for (auto* item : items)
        {
            item->setBounds (row.removeFromLeft (width));
            row.removeFromLeft (8);
        }
    };
    layoutRow ({ 20, 314, 440, 32 }, { &open, &capture, &listen, &loop });
    length.setBounds (150, 354, 180, 164);
    vox.setBounds (36, 418, 72, 32);
    inst.setBounds (372, 418, 72, 32);
    layoutRow ({ 20, 564, 440, 36 }, { &phone, &chorus, &drive, &tremolo });
}
