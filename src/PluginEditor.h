#pragma once

#include "PluginProcessor.h"

class Vocal08Look final : public juce::LookAndFeel_V4
{
public:
    Vocal08Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};

/** The finished riser. Drag it into the DAW. */
class RiserView final : public juce::Component
{
public:
    explicit RiserView (Vocal08Processor& p) : processor (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    Vocal08Processor& processor;
    bool dragging = false;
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

    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void timerCallback() override;
    void load (const juce::File&);
    void browse();
    void applyPreset (int);
    void setParameter (const char* id, float normalised);

    Vocal08Processor& processor;
    Vocal08Look look;
    RiserView riserView { processor };
    SourceView sourceView { processor };
    juce::Slider length;
    juce::TextButton listen { "LISTEN" }, loop { "LOOP" }, capture { "CAPTURE" }, open { "OPEN" };
    juce::TextButton vox { "VOX" }, inst { "INST" };
    juce::TextButton phone { "PHONE" }, chorus { "CHORUS" }, drive { "DRIVE" }, tremolo { "TREMOLO" };
    juce::ComboBox presets;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lengthAttachment;
    std::unique_ptr<ButtonAttachment> instAttachment;
    juce::OwnedArray<ButtonAttachment> effectAttachments;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this };
    juce::String status;
    bool dropHover = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vocal08Editor)
};
