#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "RiserEngine.h"

/** Passes audio through untouched, can capture it, and previews the rendered riser on top.
    All loading and rendering happens on the message thread. */
class Vocal08Processor final : public juce::AudioProcessor,
                               public juce::ChangeBroadcaster,
                               private juce::Timer
{
public:
    Vocal08Processor();
    ~Vocal08Processor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message thread only.
    bool loadSource (const juce::File&, double startSeconds = 0.0);
    void setStartSeconds (double);
    double getStartSeconds() const { return startSeconds; }
    const riser::Stereo& getSource() const { return source; }
    double getSourceRate() const { return sourceRate; }
    juce::String getSourceName() const { return sourceFile.getFileNameWithoutExtension(); }
    std::shared_ptr<const riser::Stereo> getRiser() const { return riserAudio; }
    juce::File writeRiserFile();

    void startCapture();
    void stopCapture();
    bool isCapturing() const { return capturing.load(); }
    double getCapturedSeconds() const { return captureLength.load() / rate.load(); }

    void setPreviewing (bool);
    bool isPreviewing() const { return previewing.load(); }
    double getPreviewPosition() const { return previewPosition.load(); }
    double getBpm() const { return bpm.load(); }

    static juce::File getFolder (const juce::String& name);

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<bool> loop { false };

private:
    struct RenderKey
    {
        double rate = 0, bpm = 0, beats = 0, start = 0;
        int flags = -1, source = -1;
        bool operator== (const RenderKey& o) const
        {
            return std::tie (rate, bpm, beats, start, flags, source)
                == std::tie (o.rate, o.bpm, o.beats, o.start, o.flags, o.source);
        }
    };

    void timerCallback() override;
    void renderRiser (const RenderKey&);
    void publishRiser (std::shared_ptr<const riser::Stereo>);
    RenderKey currentKey() const;
    bool isOn (const char* id) const { return parameters.getRawParameterValue (id)->load() > 0.5f; }

    riser::Stereo source;
    double sourceRate = 44100.0, startSeconds = 0.0;
    int sourceVersion = 0;
    RenderKey rendered;

    juce::CriticalSection sourceLock; // guards sourceFile and pending*, which state calls may touch
    juce::File sourceFile, pendingFile;
    double pendingStart = 0.0, savedStart = 0.0;
    bool hasPending = false;

    juce::SpinLock riserLock;
    std::shared_ptr<const riser::Stereo> riserAudio;

    juce::SpinLock captureLock;
    juce::AudioBuffer<float> captureBuffer;

    std::atomic<double> rate { 44100.0 }, bpm { 120.0 }, beatsPerBar { 4.0 }, previewPosition { 0.0 };
    std::atomic<int> captureLength { 0 };
    std::atomic<bool> capturing { false }, previewing { false }, rewind { false };
    int playIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vocal08Processor)
};
