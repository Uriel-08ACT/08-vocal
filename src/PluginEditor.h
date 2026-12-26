#pragma once

#include "PluginProcessor.h"

/** Shared by every open editor and released with the last one, before the plugin unloads. */
struct Vocal08Fonts
{
    Vocal08Fonts();
    juce::Typeface::Ptr medium, bold;
};

class Vocal08Look final : public juce::LookAndFeel_V4
{
public:
    Vocal08Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

/** Anything the finished riser can be dragged out of, into the DAW. */
class RiserDragSource : public juce::Component
{
public:
    explicit RiserDragSource (Vocal08Processor& p) : processor (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

protected:
    Vocal08Processor& processor;

private:
    bool dragging = false;
};

/** The riser wrapped around the dial: silence at twelve o'clock, building clockwise to the vocal. */
class RingView final : public RiserDragSource
{
public:
    static constexpr float innerRadius = 122.0f, outerRadius = 208.0f;

    using RiserDragSource::RiserDragSource;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void riserChanged();
    /** Moves the animation on by one frame. Repaints only if something is moving. */
    void advance();

private:
    static constexpr int numBars = 168;
    std::array<float, numBars> target {}, shown {};
    float phase = 0.0f, glow = 0.0f;
    bool wasPreviewing = false;
};

class DragPill final : public RiserDragSource
{
public:
    using RiserDragSource::RiserDragSource;
    void paint (juce::Graphics&) override;
};

/** A button drawn as an icon, optionally with its name underneath. */
class IconButton final : public juce::Button
{
public:
    enum class Icon { play, loop, phone, chorus, drive, tremolo };
    IconButton (const juce::String& name, Icon i, bool showLabel) : juce::Button (name), icon (i), labelled (showLabel) {}
    void setShowsStop (bool s) { if (std::exchange (showsStop, s) != s) repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Icon icon;
    bool labelled, showsStop = false;
};

/** The source audio. Click to choose where the phrase starts, scroll to zoom. */
class SourceView final : public juce::Component
{
public:
    explicit SourceView (Vocal08Processor& p) : processor (p) { setMouseCursor (juce::MouseCursor::IBeamCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { mouseDown (e); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void resetZoom() { viewStart = 0.0; viewLength = 1.0; repaint(); }

private:
    Vocal08Processor& processor;
    double viewStart = 0.0, viewLength = 1.0; // fractions of the source
};

class Vocal08Editor final : public juce::AudioProcessorEditor,
                            public juce::FileDragAndDropTarget,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    explicit Vocal08Editor (Vocal08Processor&);
    ~Vocal08Editor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void load (const juce::File&);
    void browse();
    void applyPreset (int);
    void setParameter (const char* id, float normalised);

    Vocal08Processor& processor;
    juce::SharedResourcePointer<Vocal08Fonts> fonts;
    Vocal08Look look;
    RingView ring { processor };
    DragPill dragPill { processor };
    SourceView sourceView { processor };
    juce::Slider length;
    IconButton listen { "Listen", IconButton::Icon::play, false }, loop { "Loop", IconButton::Icon::loop, false };
    juce::TextButton capture { "CAPTURE" }, open { "OPEN" };
    juce::TextButton vox { "VOX" }, inst { "INST" };
    IconButton phone { "PHONE", IconButton::Icon::phone, true }, chorus { "CHORUS", IconButton::Icon::chorus, true };
    IconButton drive { "DRIVE", IconButton::Icon::drive, true }, tremolo { "TREMOLO", IconButton::Icon::tremolo, true };
    juce::ComboBox presets;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lengthAttachment;
    std::unique_ptr<ButtonAttachment> instAttachment;
    juce::OwnedArray<ButtonAttachment> effectAttachments;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this };
    juce::Image background;
    double shownBpm = 0.0;
    juce::String status;
    bool dropHover = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vocal08Editor)
};
